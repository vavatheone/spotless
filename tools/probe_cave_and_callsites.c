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
#include <unistd.h>
#include <ps5/kernel.h>
#include <ps5/mdbg.h>
#include "backend.h"
int main(void) {
  FILE *out = fopen("/data/cave-probe.log", "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  uint32_t handle = 0;
  if (pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle)) {
    fprintf(out, "process/module unavailable\n"); fclose(out); return 1;
  }
  intptr_t base = kernel_dynlib_mapbase_addr(pid, handle);
  fprintf(out, "pid=%d base=0x%lx\n", (int)pid, (unsigned long)base);
  /* Read callsites at ABSOLUTE addresses. */
  unsigned char call0[5], call1[5];
  mdbg_copyout(pid, 0x49203e, call0, 5);
  mdbg_copyout(pid, 0x49a29c, call1, 5);
  fprintf(out, "callsite 0x49203e: %02x %02x %02x %02x %02x\n", call0[0],call0[1],call0[2],call0[3],call0[4]);
  fprintf(out, "callsite 0x49a29c: %02x %02x %02x %02x %02x\n", call1[0],call1[1],call1[2],call1[3],call1[4]);
  /* Read cave page at 0x59f000. */
  unsigned char page[4096];
  if (!mdbg_copyout(pid, 0x59f000, page, 4096)) {
    int zero = 1, nonzero = 0;
    for (int i = 0; i < 4096; ++i) if (page[i]) { zero = 0; ++nonzero; }
    fprintf(out, "cave 0x59f000: zero=%d nonzero=%d\n", zero, nonzero);
  } else {
    fprintf(out, "cave 0x59f000: read failed\n");
  }
  /* Read skip block at 0x6a445. */
  unsigned char skip[32];
  if (!mdbg_copyout(pid, 0x6a445, skip, 32)) {
    fprintf(out, "skip block: ");
    for (int i = 0; i < 32; ++i) fprintf(out, "%02x ", skip[i]);
    fprintf(out, "\n");
  }
  fclose(out);
  return 0;
}
