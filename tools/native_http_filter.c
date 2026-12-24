/* Build-pinned native HTTP request filter for Spotify PS5 01.016.000. */
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <sys/param.h>
#include <sys/proc.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/user.h>
#include <unistd.h>
#include <ps5/kernel.h>
#include <ps5/mdbg.h>
#include "backend.h"
#include "digest.h"
#include "http_filter_stub.h"

#if defined(SPOTLESS_HTTP_APPDATA)
#define OUTDIR "/data/spotless-adskip-v22"
#elif defined(SPOTLESS_HTTP_SANDBOX)
#define OUTDIR "/data/spotless-adskip-v20"
#elif defined(SPOTLESS_HTTP_TRACE)
#define OUTDIR "/data/spotless-adskip-v19"
#else
#define OUTDIR "/data/spotless-adskip-v18"
#endif
#define LOG_PATH OUTDIR "/http-filter.log"
#define MODULE_BASE_EXPECTED UINT64_C(0x400000)
#define MODULE_TEXT_SIZE UINT64_C(0x114000)
#define SKIP_BLOCK_OFFSET UINT64_C(0x6a445)
#define HTTP_CALLSITE_OFFSET UINT64_C(0xa1811)
#define HTTP_FORMATTER_OFFSET UINT64_C(0xa0450)
#ifdef SPOTLESS_HTTP_APPDATA
#define HTTP_CAVE_OFFSET UINT64_C(0x19f000)
#define HTTP_GUARD1_OFFSET HTTP_CAVE_OFFSET
#elif defined(SPOTLESS_HTTP_SANDBOX)
#define HTTP_CAVE_OFFSET UINT64_C(0x19e000)
#define HTTP_GUARD1_OFFSET UINT64_C(0x19f000)
#else
#define HTTP_CAVE_OFFSET UINT64_C(0x19d000)
#define HTTP_GUARD1_OFFSET UINT64_C(0x19e000)
#define HTTP_GUARD2_OFFSET UINT64_C(0x19f000)
#endif
#define SP_PAGE_SIZE 4096u
#define READ_CHUNK (64u * 1024u)

static const char *const text_sha256 =
    "5737c66498d57fce9d372af3a43be903c7222ce8a0d0d4fbc9ee65651931fb35";

static const unsigned char original_skip_block[32] = {
    0x8b, 0x80, 0x9c, 0x00, 0x00, 0x00, 0xbb, 0xec,
    0x03, 0x00, 0x00, 0xa8, 0x08, 0x0f, 0x85, 0x18,
    0x01, 0x00, 0x00, 0xbb, 0xf6, 0x03, 0x00, 0x00,
    0x85, 0xc0, 0x0f, 0x85, 0x0b, 0x01, 0x00, 0x00};
static const unsigned char patched_skip_block[32] = {
    0x8b, 0x80, 0x9c, 0x00, 0x00, 0x00, 0x25, 0xf7,
    0xff, 0xff, 0xff, 0xbb, 0xf6, 0x03, 0x00, 0x00,
    0x85, 0xc0, 0x0f, 0x85, 0x13, 0x01, 0x00, 0x00,
    0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90};
static const unsigned char original_call[5] = {
    0xe8, 0x3a, 0xec, 0xff, 0xff};

static FILE *log_file;
static unsigned char expected_stub[SP_PAGE_SIZE];
static void report(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vfprintf(log_file ? log_file : stderr, fmt, ap);
  va_end(ap);
  if (log_file) fflush(log_file);
}

static int read_remote(pid_t pid, uint64_t addr, void *out, size_t len) {
  unsigned char *p = out;
  size_t off = 0;
  while (off < len) {
    size_t chunk = len - off;
    if (chunk > READ_CHUNK) chunk = READ_CHUNK;
    if (mdbg_copyout(pid, (intptr_t)(addr + off), p + off, chunk) != 0)
      return -1;
    off += chunk;
  }
  return 0;
}

static int write_remote(pid_t pid, uint64_t addr, const void *data, size_t len) {
  errno = 0;
  return kernel_proc_copyin(pid, data, (intptr_t)addr, len);
}

static int marker_matches(pid_t pid, uint64_t base, uint64_t offset,
                          const char *marker) {
  size_t len = strlen(marker) + 1;
  char got[96];
  return len <= sizeof(got) &&
         read_remote(pid, base + offset, got, len) == 0 &&
         memcmp(got, marker, len) == 0;
}

static int make_hook_call(uint64_t base, unsigned char out[5]) {
  int64_t delta = (int64_t)(base + HTTP_CAVE_OFFSET) -
                  (int64_t)(base + HTTP_CALLSITE_OFFSET + sizeof(original_call));
  if (delta < INT32_MIN || delta > INT32_MAX) return -1;
  int32_t rel = (int32_t)delta;
  out[0] = 0xe8;
  memcpy(out + 1, &rel, sizeof(rel));
  return 0;
}

/* Trace slots must resolve in this exact process; never install unresolved
 * function pointers or a partially substituted stub. */
static int prepare_stub(pid_t pid) {
  if (SPOTLESS_HTTP_STUB_SIZE > sizeof(expected_stub)) return 0;
  memcpy(expected_stub, spotless_http_stub, SPOTLESS_HTTP_STUB_SIZE);
#ifdef SPOTLESS_HTTP_TRACE
  uint32_t handle = 0;
  if (kernel_dynlib_handle(pid, "libkernel.sprx", &handle) != 0) {
    report("Cannot resolve the target's libkernel; no changes made.\n");
    return 0;
  }
  static const struct { uint64_t marker; const char *name; } slots[] = {
      {UINT64_C(0x4e45504f544f5053), "open"},
      {UINT64_C(0x45544952544f5053), "write"},
      {UINT64_C(0x45534f4c43544f50), "close"},
      {UINT64_C(0x4b454553544f5053), "lseek"},
      {UINT64_C(0x4f4e5252544f5053), "__error"}};
  for (size_t s = 0; s < sizeof(slots) / sizeof(slots[0]); ++s) {
    intptr_t address = kernel_dynlib_dlsym(pid, handle, slots[s].name);
    size_t matches = 0;
    for (size_t i = 0; i + sizeof(uint64_t) <= SPOTLESS_HTTP_STUB_SIZE; ++i) {
      uint64_t value;
      memcpy(&value, expected_stub + i, sizeof(value));
      if (value == slots[s].marker) {
        ++matches;
        if (address > 0) {
          uint64_t resolved = (uint64_t)address;
          memcpy(expected_stub + i, &resolved, sizeof(resolved));
        }
      }
    }
    if (address <= 0 || matches != 1) {
      report("Cannot resolve unique trace slot %s; no changes made.\n",
             slots[s].name);
      return 0;
    }
  }
#else
  (void)pid;
#endif
  return 1;
}

static int validate_markers(pid_t pid, uint64_t base) {
  static const char skip_method[] = "esdkSpPlaybackSkipToNext";
  static const char ad_reason[] = "ad_disallow";
  static const char http_marker[] = "httpio_format_request_header";
  if (!marker_matches(pid, base, UINT64_C(0x142823), skip_method) ||
      !marker_matches(pid, base, UINT64_C(0x14c513), ad_reason) ||
      !marker_matches(pid, base, UINT64_C(0x148199), http_marker)) {
    report("Pinned eSDK markers do not match; no changes made.\n");
    return 0;
  }
  return 1;
}

/* Accept only the original build, normalizing the known v16 SkipToNext patch
 * and this hook's own call instruction before comparing the text hash. */
static int validate_text(pid_t pid, uint64_t base,
                         const unsigned char hook_call[5]) {
  unsigned char *text = malloc((size_t)MODULE_TEXT_SIZE);
  if (!text) return 0;
  if (read_remote(pid, base, text, (size_t)MODULE_TEXT_SIZE) != 0) {
    free(text);
    return 0;
  }
  unsigned char *skip = text + SKIP_BLOCK_OFFSET;
  if (memcmp(skip, original_skip_block, sizeof(original_skip_block)) == 0) {
    /* No change needed. */
  } else if (memcmp(skip, patched_skip_block, sizeof(patched_skip_block)) == 0) {
    memcpy(skip, original_skip_block, sizeof(original_skip_block));
  } else {
    report("SkipToNext bytes are neither original nor the known v16 patch.\n");
    free(text);
    return 0;
  }

  unsigned char *call = text + HTTP_CALLSITE_OFFSET;
  if (memcmp(call, original_call, sizeof(original_call)) == 0) {
    /* Unpatched call site. */
  } else if (memcmp(call, hook_call, sizeof(original_call)) == 0) {
    memcpy(call, original_call, sizeof(original_call));
  } else {
    report("HTTP formatter call site does not match the pinned original/hook.\n");
    free(text);
    return 0;
  }
  int ok = sp_sha256_matches(text, (size_t)MODULE_TEXT_SIZE, text_sha256);
  free(text);
  if (!ok) report("Pinned eboot2 text hash mismatch; no changes made.\n");
  return ok;
}

static int target(pid_t *pid_out, uint64_t *base_out,
                  unsigned char hook_call[5]) {
  pid_t pid = (pid_t)backend_pid();
  if (pid <= 0) {
    report("CustomMusicCore not found or ambiguous; open Spotify and retry.\n");
    return -1;
  }
  uint32_t handle = 0;
  if (kernel_dynlib_handle(pid, "eboot2.bin", &handle) != 0) {
    report("Could not find eboot2.bin in CustomMusicCore.\n");
    return -1;
  }
  intptr_t mapbase = kernel_dynlib_mapbase_addr(pid, handle);
  uint64_t base = (uint64_t)mapbase;
  if (base != MODULE_BASE_EXPECTED) {
    report("Unexpected eboot2.bin base=0x%" PRIx64 "; no changes made.\n",
           base);
    return -1;
  }
  if (make_hook_call(base, hook_call) != 0 || !validate_markers(pid, base) ||
      !validate_text(pid, base, hook_call) || !prepare_stub(pid))
    return -1;
  intptr_t call_prot = kernel_get_vmem_protection(
      pid, (intptr_t)(base + HTTP_CALLSITE_OFFSET), sizeof(original_call));
  intptr_t code_prot = kernel_get_vmem_protection(
      pid, (intptr_t)(base + HTTP_CAVE_OFFSET), SP_PAGE_SIZE);
  report("pid=%d base=0x%" PRIx64 " call_prot=%" PRIdPTR
         " cave_mapping_prot=%" PRIdPTR "\n",
         (int)pid, base, (intptr_t)call_prot, (intptr_t)code_prot);
  *pid_out = pid;
  *base_out = base;
  return 0;
}

static int page_is_zero(const unsigned char page[SP_PAGE_SIZE], size_t start) {
  for (size_t i = start; i < SP_PAGE_SIZE; ++i)
    if (page[i] != 0) return 0;
  return 1;
}

static int code_page_matches(const unsigned char page[SP_PAGE_SIZE]) {
  return SPOTLESS_HTTP_STUB_SIZE <= SP_PAGE_SIZE &&
         memcmp(page, expected_stub, SPOTLESS_HTTP_STUB_SIZE) == 0 &&
         page_is_zero(page, SPOTLESS_HTTP_STUB_SIZE);
}

static int guard_pages_are_zero(pid_t pid, uint64_t base) {
#ifdef SPOTLESS_HTTP_APPDATA
  /* The adjacent pages contain earlier hooks or original data. The full
   * destination page is checked separately before installation. */
  (void)pid;
  (void)base;
  return 1;
#else
  unsigned char page[SP_PAGE_SIZE];
  if (read_remote(pid, base + HTTP_GUARD1_OFFSET, page, sizeof(page)) != 0 ||
      !page_is_zero(page, 0)) return 0;
#ifdef SPOTLESS_HTTP_SANDBOX
  return 1;
#else
  return
         read_remote(pid, base + HTTP_GUARD2_OFFSET, page, sizeof(page)) == 0 &&
         page_is_zero(page, 0);
#endif
#endif
}

static int cave_mapping_has_protection(pid_t pid, uint64_t base,
                                       intptr_t expected) {
  static const uint64_t offsets[] = {
      HTTP_CAVE_OFFSET,
#ifndef SPOTLESS_HTTP_APPDATA
      HTTP_GUARD1_OFFSET,
#if !defined(SPOTLESS_HTTP_SANDBOX)
      HTTP_GUARD2_OFFSET
#endif
#endif
  };
  for (size_t i = 0; i < sizeof(offsets) / sizeof(offsets[0]); ++i)
    if (kernel_get_vmem_protection(pid, (intptr_t)(base + offsets[i]),
                                   SP_PAGE_SIZE) != expected)
      return 0;
  return 1;
}

#if !defined(SPOTLESS_HTTP_TRACE) || !defined(SPOTLESS_HTTP_RESTORE)
static int cleanup_code_page(pid_t pid, uint64_t base) {
  unsigned char zero[SP_PAGE_SIZE] = {0};
  uint64_t code_addr = base + HTTP_CAVE_OFFSET;
#if defined(SPOTLESS_HTTP_SANDBOX) || defined(SPOTLESS_HTTP_APPDATA)
  /* The adjacent v19 page may still be executing. Keep the mapping RX. */
  const int protection = KVME_PROT_READ | KVME_PROT_EXEC;
#else
  const int protection = KVME_PROT_READ;
#endif
  if (kernel_set_vmem_protection(pid, (intptr_t)code_addr, SP_PAGE_SIZE,
                                 protection) != 0 ||
      !cave_mapping_has_protection(pid, base, protection))
    return 0;
  if (write_remote(pid, code_addr, zero, sizeof(zero)) != 0 ||
      kernel_set_vmem_protection(pid, (intptr_t)code_addr, SP_PAGE_SIZE,
                                 protection) != 0)
    return 0;
  unsigned char code_page[SP_PAGE_SIZE];
  return read_remote(pid, code_addr, code_page, sizeof(code_page)) == 0 &&
         page_is_zero(code_page, 0) && guard_pages_are_zero(pid, base) &&
         cave_mapping_has_protection(pid, base, protection);
}
#endif

#ifdef SPOTLESS_HTTP_RESTORE
static int restore_filter(pid_t pid, uint64_t base,
                          const unsigned char hook_call[5]) {
  uint64_t code_addr = base + HTTP_CAVE_OFFSET;
  unsigned char call[5], code_page[SP_PAGE_SIZE];
  if (read_remote(pid, base + HTTP_CALLSITE_OFFSET, call, sizeof(call)) ||
      read_remote(pid, code_addr, code_page, sizeof(code_page)) ||
      !guard_pages_are_zero(pid, base)) {
    report("Could not read the known hook state; no changes made.\n");
    return -1;
  }
  int call_is_original = memcmp(call, original_call, sizeof(call)) == 0;
  int call_is_hook = memcmp(call, hook_call, sizeof(call)) == 0;
  int code_is_zero = page_is_zero(code_page, 0);
  int code_is_hook = code_page_matches(code_page);
#ifdef SPOTLESS_HTTP_TRACE
  if (call_is_original && code_is_zero &&
      (cave_mapping_has_protection(pid, base, KVME_PROT_READ)
#if defined(SPOTLESS_HTTP_SANDBOX) || defined(SPOTLESS_HTTP_APPDATA)
       || cave_mapping_has_protection(pid, base,
                                      KVME_PROT_READ | KVME_PROT_EXEC)
#endif
      )) {
    report("HTTP ad filter is already restored.\n");
    return 0;
  }
  if ((!call_is_original && !call_is_hook) || !code_is_hook ||
      !cave_mapping_has_protection(pid, base,
                                   KVME_PROT_READ | KVME_PROT_EXEC)) {
    report("Current trace hook state is unknown; refusing restore.\n");
    return -1;
  }
  if (call_is_hook &&
      (write_remote(pid, base + HTTP_CALLSITE_OFFSET, original_call,
                    sizeof(original_call)) != 0 ||
       read_remote(pid, base + HTTP_CALLSITE_OFFSET, call, sizeof(call)) != 0 ||
       memcmp(call, original_call, sizeof(call)) != 0)) {
    report("Could not restore the original HTTP formatter call.\n");
    return -1;
  }
  /* A thread may still be inside the trace stub. Leave its RX code intact
   * until the Spotify process exits rather than clearing live instructions. */
  report("Original formatter restored; inert trace code remains until restart.\n");
  return 0;
#else
  if (call_is_original && code_is_zero &&
      cave_mapping_has_protection(pid, base, KVME_PROT_READ)) {
    report("HTTP ad filter is already restored.\n");
    return 0;
  }
  if ((!call_is_original && !call_is_hook) || (!code_is_zero && !code_is_hook) ||
      (!cave_mapping_has_protection(pid, base, KVME_PROT_READ) &&
       !cave_mapping_has_protection(pid, base,
                                    KVME_PROT_READ | KVME_PROT_EXEC))) {
    report("Current HTTP hook state is unknown; refusing restore.\n");
    return -1;
  }
  if (call_is_hook) {
    if (write_remote(pid, base + HTTP_CALLSITE_OFFSET, original_call,
                     sizeof(original_call)) != 0 ||
        read_remote(pid, base + HTTP_CALLSITE_OFFSET, call, sizeof(call)) != 0 ||
        memcmp(call, original_call, sizeof(call)) != 0) {
      report("Could not restore the original HTTP formatter call.\n");
      return -1;
    }
  }
  if (!cleanup_code_page(pid, base)) {
    report("Call site restored, but the reserved pages could not be fully reset.\n");
    return -1;
  }
  report("HTTP request filter removed; original formatter restored.\n");
  return 0;
#endif
}
#else
static int install_filter(pid_t pid, uint64_t base,
                          const unsigned char hook_call[5]) {
  uint64_t code_addr = base + HTTP_CAVE_OFFSET;
  unsigned char call[5], code_page[SP_PAGE_SIZE];
  if (SPOTLESS_HTTP_STUB_SIZE > SP_PAGE_SIZE) {
    report("HTTP filter stub exceeds its reserved page.\n");
    return -1;
  }
  if (read_remote(pid, base + HTTP_CALLSITE_OFFSET, call, sizeof(call)) ||
      read_remote(pid, code_addr, code_page, sizeof(code_page)) ||
      !guard_pages_are_zero(pid, base)) {
    report("Could not read the pinned call site and reserved pages.\n");
    return -1;
  }
  intptr_t code_prot = kernel_get_vmem_protection(pid, (intptr_t)code_addr,
                                                  SP_PAGE_SIZE);
  if (memcmp(call, hook_call, sizeof(call)) == 0) {
    if (code_page_matches(code_page) && code_prot ==
            (KVME_PROT_READ | KVME_PROT_EXEC) &&
        cave_mapping_has_protection(pid, base,
                                    KVME_PROT_READ | KVME_PROT_EXEC)) {
      report("HTTP ad request filter is already installed.\n");
      return 0;
    }
    report("Hook call is present but its code page or protection does not match.\n");
    return -1;
  }
  if (memcmp(call, original_call, sizeof(call)) != 0 ||
      !page_is_zero(code_page, 0) || !guard_pages_are_zero(pid, base) ||
      !(cave_mapping_has_protection(pid, base, KVME_PROT_READ)
#if defined(SPOTLESS_HTTP_SANDBOX) || defined(SPOTLESS_HTTP_APPDATA)
        || cave_mapping_has_protection(pid, base,
                                       KVME_PROT_READ | KVME_PROT_EXEC)
#endif
      )) {
    report("Call site or cave pages are not in the expected clean state.\n");
    return -1;
  }

  errno = 0;
  int code_set = kernel_set_vmem_protection(
      pid, (intptr_t)code_addr, SP_PAGE_SIZE, KVME_PROT_READ | KVME_PROT_EXEC);
  int code_errno = errno;
  if (code_set != 0 || !cave_mapping_has_protection(
                           pid, base, KVME_PROT_READ | KVME_PROT_EXEC)) {
    report("Could not make the verified empty cave mapping RX (rc=%d errno=%d).\n",
           code_set, code_errno);
    return -1;
  }

  memset(code_page, 0, sizeof(code_page));
  memcpy(code_page, expected_stub, SPOTLESS_HTTP_STUB_SIZE);
  if (write_remote(pid, code_addr, code_page, sizeof(code_page)) != 0 ||
      read_remote(pid, code_addr, code_page, sizeof(code_page)) != 0 ||
      !code_page_matches(code_page) || !guard_pages_are_zero(pid, base)) {
    report("Stub staging or verification failed; removing partial staging.\n");
    cleanup_code_page(pid, base);
    return -1;
  }

  /* kernel_proc_copyin temporarily leaves the destination page writable. */
  errno = 0;
  int code_final_set = kernel_set_vmem_protection(
      pid, (intptr_t)code_addr, SP_PAGE_SIZE, KVME_PROT_READ | KVME_PROT_EXEC);
  int code_final_errno = errno;
  intptr_t code_final_prot =
      kernel_get_vmem_protection(pid, (intptr_t)code_addr, SP_PAGE_SIZE);
  if (code_final_set != 0 ||
      code_final_prot != (KVME_PROT_READ | KVME_PROT_EXEC) ||
      !cave_mapping_has_protection(pid, base,
                                   KVME_PROT_READ | KVME_PROT_EXEC)) {
    report("Could not finalize code protection (set=%d errno=%d code=%" PRIdPTR
           ").\n",
           code_final_set, code_final_errno, code_final_prot);
    cleanup_code_page(pid, base);
    return -1;
  }

  if (write_remote(pid, base + HTTP_CALLSITE_OFFSET, hook_call,
                   sizeof(original_call)) != 0 ||
      read_remote(pid, base + HTTP_CALLSITE_OFFSET, call, sizeof(call)) != 0 ||
      memcmp(call, hook_call, sizeof(call)) != 0) {
#ifdef SPOTLESS_HTTP_TRACE
    report("Call-site patch failed; restoring the call and retaining RX code.\n");
    if (write_remote(pid, base + HTTP_CALLSITE_OFFSET, original_call,
                     sizeof(original_call)) != 0 ||
        read_remote(pid, base + HTTP_CALLSITE_OFFSET, call, sizeof(call)) != 0 ||
        memcmp(call, original_call, sizeof(call)) != 0)
      report("Could not verify the restored call site.\n");
#else
    report("Call-site patch failed; removing partial staging.\n");
    write_remote(pid, base + HTTP_CALLSITE_OFFSET, original_call,
                 sizeof(original_call));
    cleanup_code_page(pid, base);
#endif
    return -1;
  }
  report("Installed native HTTP ad filter at formatter call site 0x%" PRIx64
         ".\n",
         base + HTTP_CALLSITE_OFFSET);
  report("Blocks slash-delimited /ads and /ad-logic paths, Esperanto ad RPCs, "
         "and aet.spotify.com before the original formatter.\n");
  return 0;
}
#endif

int main(void) {
  if (mkdir(OUTDIR, 0777) && errno != EEXIST) return 1;
  log_file = fopen(LOG_PATH, "w");
  report("Spotless native HTTP filter (%s, stub=%zu bytes)\n",
#ifdef SPOTLESS_HTTP_RESTORE
         "restore",
#else
         "install",
#endif
         (size_t)SPOTLESS_HTTP_STUB_SIZE);
  pid_t pid = 0;
  uint64_t base = 0;
  unsigned char hook_call[5];
  int rc = -1;
  if (target(&pid, &base, hook_call) == 0) {
#ifdef SPOTLESS_HTTP_RESTORE
    rc = restore_filter(pid, base, hook_call);
#else
    rc = install_filter(pid, base, hook_call);
#endif
  }
  if (log_file) fclose(log_file);
  return rc == 0 ? 0 : 1;
}
