/* Experimental, build-pinned hook for the PS5 Spotify CustomMusicCore.
 * It bypasses only the local ad_disallow reason in SkipToNext. */
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/param.h>
#include <sys/proc.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <unistd.h>
#include <ps5/kernel.h>
#include <ps5/mdbg.h>
#include "backend.h"
#include "digest.h"

#define OUTDIR "/data/spotless-adskip-v16"
#define BACKUP_PATH OUTDIR "/native-skip-original.bin"
#define LOG_PATH OUTDIR "/native-skip.log"
#define MODULE_BASE_EXPECTED UINT64_C(0x400000)
#define MODULE_TEXT_SIZE UINT64_C(0x114000)
#define SKIP_NEXT_BLOCK_OFFSET UINT64_C(0x6a445)
#define NEXT_METHOD_OFFSET UINT64_C(0x142823)
#define AD_DISALLOW_OFFSET UINT64_C(0x14c513)
#define NEXT_REASON_OFFSET UINT64_C(0x1470ff)
#define PS5_MODULE_TYPE 9
#define READ_CHUNK (64u * 1024u)

static const char *const text_sha256 =
    "5737c66498d57fce9d372af3a43be903c7222ce8a0d0d4fbc9ee65651931fb35";
static const unsigned char original_block[32] = {
    0x8b, 0x80, 0x9c, 0x00, 0x00, 0x00, 0xbb, 0xec,
    0x03, 0x00, 0x00, 0xa8, 0x08, 0x0f, 0x85, 0x18,
    0x01, 0x00, 0x00, 0xbb, 0xf6, 0x03, 0x00, 0x00,
    0x85, 0xc0, 0x0f, 0x85, 0x0b, 0x01, 0x00, 0x00};
static const unsigned char patched_block[32] = {
    0x8b, 0x80, 0x9c, 0x00, 0x00, 0x00, 0x25, 0xf7,
    0xff, 0xff, 0xff, 0xbb, 0xf6, 0x03, 0x00, 0x00,
    0x85, 0xc0, 0x0f, 0x85, 0x13, 0x01, 0x00, 0x00,
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90};

static FILE *log_file;
static void report(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vfprintf(log_file ? log_file : stderr, fmt, ap);
  va_end(ap);
  if (log_file) fflush(log_file);
}

static int read_exact(int fd, void *buffer, size_t size) {
  unsigned char *p = buffer;
  size_t off = 0;
  while (off < size) {
    ssize_t n = read(fd, p + off, size - off);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) return -1;
    off += (size_t)n;
  }
  return 0;
}

static int write_exact(int fd, const void *buffer, size_t size) {
  const unsigned char *p = buffer;
  size_t off = 0;
  while (off < size) {
    ssize_t n = write(fd, p + off, size - off);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) return -1;
    off += (size_t)n;
  }
  return 0;
}

static int backup_read(unsigned char out[32]) {
  int fd = open(BACKUP_PATH, O_RDONLY | O_NOFOLLOW);
  if (fd < 0) return -1;
  struct stat st;
  int ok = !fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size == 32 &&
           read_exact(fd, out, 32) == 0;
  close(fd);
  return ok ? 0 : -1;
}

static int backup_create(void) {
  unsigned char existing[32];
  if (backup_read(existing) == 0)
    return memcmp(existing, original_block, 32) == 0 ? 0 : -1;
  if (errno != ENOENT) return -1;
  int fd = open(BACKUP_PATH, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
  if (fd < 0) {
    if (errno == EEXIST && backup_read(existing) == 0 &&
        memcmp(existing, original_block, 32) == 0)
      return 0;
    return -1;
  }
  int rc = write_exact(fd, original_block, 32);
  if (!rc) rc = fsync(fd);
  close(fd);
  if (rc) unlink(BACKUP_PATH);
  return rc;
}

static int module_base(pid_t pid, uint64_t *base) {
  uint32_t handle = 0;
  if (kernel_dynlib_handle(pid, "eboot2.bin", &handle) != 0) return -1;
  intptr_t value = kernel_dynlib_mapbase_addr(pid, handle);
  if (value <= 0) return -1;
  *base = (uint64_t)value;
  return 0;
}

static int executable_range(pid_t pid, uint64_t addr, size_t len) {
  int mib[] = {CTL_KERN, KERN_PROC, KERN_PROC_VMMAP, (int)pid};
  size_t bytes = 0;
  if (sysctl(mib, 4, NULL, &bytes, NULL, 0) || bytes > 16u * 1024u * 1024u)
    return 0;
  unsigned char *map = malloc(bytes);
  if (!map) return 0;
  if (sysctl(mib, 4, map, &bytes, NULL, 0)) { free(map); return 0; }
  int found = 0;
  size_t off = 0;
  while (off + sizeof(struct kinfo_vmentry) <= bytes) {
    struct kinfo_vmentry *e = (struct kinfo_vmentry *)(map + off);
    size_t record_size = (size_t)e->kve_structsize;
    if (record_size < offsetof(struct kinfo_vmentry, kve_path) ||
        record_size > bytes - off)
      break;
    off += record_size;
    if (e->kve_type == PS5_MODULE_TYPE &&
        (e->kve_protection & KVME_PROT_EXEC) &&
        e->kve_start <= addr && e->kve_end >= addr + len) {
      found = 1;
      break;
    }
  }
  free(map);
  return found;
}

static int read_remote(pid_t pid, uint64_t addr, void *out, size_t len) {
  unsigned char *p = out;
  size_t off = 0;
  while (off < len) {
    size_t chunk = len - off;
    if (chunk > READ_CHUNK) chunk = READ_CHUNK;
    errno = 0;
    int rc = mdbg_copyout(pid, (intptr_t)(addr + off), p + off, chunk);
    if (rc != 0) return -1;
    off += chunk;
  }
  return 0;
}

static int write_remote(pid_t pid, uint64_t addr, const unsigned char data[32]) {
  errno = 0;
  return kernel_proc_copyin(pid, data, (intptr_t)addr, 32);
}

static int validate_markers(pid_t pid, uint64_t base) {
  static const char method[] = "esdkSpPlaybackSkipToNext";
  static const char reason[] = "ad_disallow";
  static const char field[] = "disallow_skipping_next";
  char got[sizeof(method)];
  if (read_remote(pid, base + NEXT_METHOD_OFFSET, got, sizeof(method)) ||
      memcmp(got, method, sizeof(method))) return 0;
  if (read_remote(pid, base + AD_DISALLOW_OFFSET, got, sizeof(reason)) ||
      memcmp(got, reason, sizeof(reason))) return 0;
  if (read_remote(pid, base + NEXT_REASON_OFFSET, got, sizeof(field)) ||
      memcmp(got, field, sizeof(field))) return 0;
  return 1;
}

static int validate_text_hash(pid_t pid, uint64_t base) {
  unsigned char *text = malloc((size_t)MODULE_TEXT_SIZE);
  if (!text) return 0;
  int ok = read_remote(pid, base, text, (size_t)MODULE_TEXT_SIZE) == 0 &&
           sp_sha256_matches(text, (size_t)MODULE_TEXT_SIZE, text_sha256);
  free(text);
  return ok;
}

static int target(pid_t *pid_out, uint64_t *base_out, uint64_t *patch_addr) {
  int pid = backend_pid();
  if (pid <= 0) {
    report("CustomMusicCore not found; open Spotify and retry.\n");
    return -1;
  }
  uint64_t base = 0;
  if (module_base((pid_t)pid, &base) || base != MODULE_BASE_EXPECTED) {
    report("Unexpected eboot2.bin base (pid=%d base=0x%" PRIx64 ").\n", pid, base);
    return -1;
  }
  uint64_t addr = base + SKIP_NEXT_BLOCK_OFFSET;
  if (!executable_range((pid_t)pid, addr, sizeof(original_block))) {
    report("SkipToNext patch site is not in an executable PS5 module range.\n");
    return -1;
  }
  if (!validate_markers((pid_t)pid, base)) {
    report("Spotify eSDK markers do not match this pinned build.\n");
    return -1;
  }
  *pid_out = (pid_t)pid;
  *base_out = base;
  *patch_addr = addr;
  return 0;
}

int main(void) {
  if (mkdir(OUTDIR, 0777) && errno != EEXIST) return 1;
  log_file = fopen(LOG_PATH, "a");
  report("\nSpotless native SkipToNext hook (%s)\n",
#ifdef SPOTLESS_NATIVE_RESTORE
         "restore"
#else
         "install"
#endif
  );
  pid_t pid = 0;
  uint64_t base = 0, addr = 0;
  if (target(&pid, &base, &addr)) goto fail;
  report("pid=%d eboot2_base=0x%" PRIx64 " patch_site=0x%" PRIx64 "\n",
         pid, base, addr);

  unsigned char current[32];
  if (read_remote(pid, addr, current, sizeof(current))) {
    report("Could not read SkipToNext code (errno=%d).\n", errno);
    goto fail;
  }
#ifdef SPOTLESS_NATIVE_RESTORE
  if (memcmp(current, original_block, 32) == 0) {
    report("SkipToNext guard is already original.\n");
    if (log_file) fclose(log_file);
    return 0;
  }
  unsigned char saved[32];
  if (memcmp(current, patched_block, 32) != 0 || backup_read(saved) ||
      memcmp(saved, original_block, 32) != 0) {
    report("Current code or backup does not match the hook; refusing restore.\n");
    goto fail;
  }
  int restore_rc = write_remote(pid, addr, original_block);
  int restore_errno = errno;
  int restore_read_rc = read_remote(pid, addr, current, sizeof(current));
  int restore_mismatch = restore_read_rc || memcmp(current, original_block, 32) != 0;
  if (restore_rc != 0 || restore_mismatch) {
    report("Restore failed: write_rc=%d write_errno=%d read_rc=%d mismatch=%d.\n",
           restore_rc, restore_errno, restore_read_rc, restore_mismatch);
    goto fail;
  }
  report("Original SkipToNext guard restored in memory.\n");
#else
  if (memcmp(current, patched_block, 32) == 0) {
    if (backup_create()) {
      report("Hook is present but its restore backup is missing or invalid.\n");
      goto fail;
    }
    report("Native SkipToNext hook is already active.\n");
    if (log_file) fclose(log_file);
    return 0;
  }
  if (memcmp(current, original_block, 32) != 0) {
    report("SkipToNext bytes differ from the pinned original; refusing patch.\n");
    goto fail;
  }
  if (!validate_text_hash(pid, base)) {
    report("eboot2.bin text hash does not match Spotify 01.016.000 build.\n");
    goto fail;
  }
  if (backup_create()) {
    report("Could not create or validate original-code backup (errno=%d).\n", errno);
    goto fail;
  }
  int patch_rc = write_remote(pid, addr, patched_block);
  int patch_errno = errno;
  int patch_read_rc = read_remote(pid, addr, current, sizeof(current));
  int patch_mismatch = patch_read_rc || memcmp(current, patched_block, 32) != 0;
  if (patch_rc != 0 || patch_mismatch) {
    int rollback_rc = write_remote(pid, addr, original_block);
    int rollback_errno = errno;
    int rollback_read_rc = read_remote(pid, addr, current, sizeof(current));
    int rollback_ok = rollback_read_rc == 0 && memcmp(current, original_block, 32) == 0;
    report("Patch failed: write_rc=%d write_errno=%d read_rc=%d mismatch=%d rollback_rc=%d rollback_errno=%d rollback_ok=%d.\n",
           patch_rc, patch_errno, patch_read_rc, patch_mismatch,
           rollback_rc, rollback_errno, rollback_ok);
    goto fail;
  }
  report("Patched only the ad_disallow bit in native SkipToNext. Other reason bits remain checked.\n");
#endif
  if (log_file) fclose(log_file);
  return 0;
fail:
  if (log_file) fclose(log_file);
  return 1;
}


