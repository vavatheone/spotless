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
  const unsigned char expected[] = {0xe8,0x3a,0xec,0xff,0xff};
  int ok = base == 0x400000 && !mdbg_copyout(pid, base + 0xa1811, call, sizeof(call));
  fprintf(out, "pid=%d base=0x%" PRIxPTR " read_ok=%d original_formatter=%d\n",
          (int)pid, (uintptr_t)base, ok, ok && !memcmp(call, expected, sizeof(call)));
  for (int n = 0; n < 3; ++n) {
    intptr_t address = base + 0x19d000 + n * 0x1000;
    int read_ok = ok && !mdbg_copyout(pid, address, page, sizeof(page));
    int zero = read_ok;
    for (size_t i = 0; i < sizeof(page); ++i) if (page[i]) zero = 0;
    intptr_t prot = kernel_get_vmem_protection(pid, address, sizeof(page));
    fprintf(out, "offset=0x%x read_ok=%d zero=%d prot=%" PRIdPTR "\n",
            0x19d000 + n * 0x1000, read_ok, zero, prot);
  }
  fclose(out);
  return ok ? 0 : 1;
}
