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
  FILE *out = fopen("/data/callsite-restore.log", "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  uint32_t handle = 0;
  if (pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle)) {
    fprintf(out, "process/module unavailable\n"); fclose(out); return 1;
  }
  intptr_t base = kernel_dynlib_mapbase_addr(pid, handle);
  fprintf(out, "pid=%d base=0x%lx\n", (int)pid, (unsigned long)base);
  int rw = KVME_PROT_READ | KVME_PROT_WRITE;
  int rx = KVME_PROT_READ | KVME_PROT_EXEC;
  /* Restore callsite 0x49a29c. */
  int ok1 = 0;
  if (kernel_set_vmem_protection(pid, 0x49a000, 4096, rw) == 0) {
    unsigned char cs1[5] = {0xe8, 0x7f, 0xf0, 0xff, 0xff};
    ok1 = (kernel_proc_copyin(pid, cs1, 0x49a29c, 5) == 0);
    kernel_set_vmem_protection(pid, 0x49a000, 4096, rx);
  }
  /* Zero cave page at 0x59f000. */
  int ok2 = 0;
  if (kernel_set_vmem_protection(pid, 0x59f000, 4096, rw) == 0) {
    unsigned char zero[4096];
    memset(zero, 0, sizeof(zero));
    ok2 = (kernel_proc_copyin(pid, zero, 0x59f000, 4096) == 0);
    kernel_set_vmem_protection(pid, 0x59f000, 4096, rx);
  }
  fprintf(out, "callsite 0x49a29c restore: %s\n", ok1 ? "OK" : "FAIL");
  fprintf(out, "cave 0x59f000 zero: %s\n", ok2 ? "OK" : "FAIL");
  /* Verify. */
  unsigned char check1[5], checkpage[16];
  mdbg_copyout(pid, 0x49a29c, check1, 5);
  mdbg_copyout(pid, 0x59f000, checkpage, 16);
  fprintf(out, "verify 0x49a29c: %02x %02x %02x %02x %02x\n", check1[0],check1[1],check1[2],check1[3],check1[4]);
  int pagezero = 1;
  for (int i = 0; i < 16; ++i) if (checkpage[i]) pagezero = 0;
  fprintf(out, "verify cave first 16 bytes zero: %s\n", pagezero ? "YES" : "NO");
  fclose(out);
  return (ok1 && ok2) ? 0 : 1;
}
