#include <sys/param.h>
#include <sys/proc.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/user.h>
#include <stddef.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <ps5/kernel.h>
#include <ps5/mdbg.h>
#include "backend.h"
int main(void) {
  FILE *out = fopen("/data/spotless-http-boundary-probe.log", "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  uint32_t handle = 0;
  if (pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle)) {
    fprintf(out, "Spotify process or module unavailable.\n");
    fclose(out); return 1;
  }
  intptr_t base = kernel_dynlib_mapbase_addr(pid, handle);
  unsigned char call[5] = {0}, page[4096] = {0};
  const unsigned char expected[] = {0xe8,0x79,0x28,0x00,0x00};
  int ok = base == 0x400000 &&
    !mdbg_copyout(pid, base + 0x9eb52, call, sizeof(call)) &&
    !mdbg_copyout(pid, base + 0x19e000, page, sizeof(page));
  int zero = ok;
  for (size_t i = 0; i < sizeof(page); ++i) if (page[i]) zero = 0;
  intptr_t prot = kernel_get_vmem_protection(pid, base + 0x19e000, sizeof(page));
  fprintf(out, "pid=%d base=0x%" PRIxPTR " read_ok=%d original_call=%d cave_zero=%d cave_prot=%" PRIdPTR "\n",
          (int)pid, (uintptr_t)base, ok, ok && !memcmp(call, expected, sizeof(call)), zero, prot);
  fclose(out);
  return ok ? 0 : 1;
}
