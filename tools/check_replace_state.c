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
  FILE *out = fopen("/data/replace-state.log", "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  uint32_t handle = 0;
  if (pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle)) {
    fprintf(out, "process/module unavailable\n"); fclose(out); return 1;
  }
  intptr_t base = kernel_dynlib_mapbase_addr(pid, handle);
  fprintf(out, "pid=%d base=0x%lx\n", (int)pid, (unsigned long)base);
  unsigned char call[5];
  mdbg_copyout(pid, 0x4a1811, call, 5);
  fprintf(out, "callsite 0x4a1811: %02x %02x %02x %02x %02x\n", call[0],call[1],call[2],call[3],call[4]);
  /* original call */
  fprintf(out, "original: e8 3a ec ff ff\n");
  /* Read first 16 bytes of cave page. */
  unsigned char page[16];
  mdbg_copyout(pid, 0x19d000, page, 16);
  fprintf(out, "cave 0x19d000: ");
  for (int i = 0; i < 16; ++i) fprintf(out, "%02x ", page[i]);
  fprintf(out, "\n");
  /* Check protection. */
  intptr_t prot = kernel_get_vmem_protection(pid, 0x19d000, 4096);
  fprintf(out, "cave prot: %ld\n", (long)prot);
  fclose(out);
  return 0;
}
