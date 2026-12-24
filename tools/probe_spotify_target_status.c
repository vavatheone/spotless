/* Read-only diagnostics for the pinned Spotify installer target. */
#include <errno.h>
#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/param.h>
#include <sys/proc.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/user.h>
#include <ps5/kernel.h>
#include <unistd.h>

int main(void) {
  FILE *out = fopen("/data/spotless-adskip-graph/target-status.log", "w");
  if (!out) return 1;
  struct stat app;
  errno = 0;
  int mounted = lstat("/mnt/sandbox/NPXS40201_000/app0/eboot2.bin", &app);
  fprintf(out, "sandbox_eboot_present=%d errno=%d\n",
          mounted == 0 && S_ISREG(app.st_mode), mounted ? errno : 0);
  int mib[] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
  size_t size = 0;
  if (sysctl(mib, 4, NULL, &size, NULL, 0) || size > 4 * 1024 * 1024) {
    fprintf(out, "Process query failed errno=%d\n", errno);
    fclose(out);
    return 1;
  }
  size += 64 * sizeof(struct kinfo_proc);
  unsigned char *buffer = calloc(1, size);
  if (!buffer || sysctl(mib, 4, buffer, &size, NULL, 0)) {
    fprintf(out, "Process list unavailable errno=%d\n", errno);
    free(buffer);
    fclose(out);
    return 1;
  }
  unsigned int matches = 0, active = 0;
  for (size_t off = 0; off + 4 <= size;) {
    int bytes = 0;
    memcpy(&bytes, buffer + off, sizeof(bytes));
    if (bytes < 467 || (size_t)bytes > size - off) break;
    struct kinfo_proc *p = (void *)(buffer + off);
    off += (size_t)bytes;
    if (strncmp(p->ki_comm, "CustomMusicCore", 19)) continue;
    ++matches;
    if (p->ki_stat != SSTOP) ++active;
    uint32_t handle = 0;
    errno = 0;
    int rc = kernel_dynlib_handle(p->ki_pid, "eboot2.bin", &handle);
    int err = errno;
    intptr_t base = rc ? 0 : kernel_dynlib_mapbase_addr(p->ki_pid, handle);
    fprintf(out, "CustomMusicCore pid=%d stopped=%d eboot_rc=%d errno=%d base=0x%" PRIxPTR "\n",
            p->ki_pid, p->ki_stat == SSTOP, rc, err, (uintptr_t)base);
  }
  fprintf(out, "matching_processes=%u active_matches=%u\n", matches, active);
  free(buffer);
  fclose(out);
  return 0;
}