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
  FILE *out = fopen("/data/swap-restore.log", "w");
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
  /* Make cave writable and zero it. */
  int r1 = kernel_set_vmem_protection(pid, 0x19d000, 4096, rw);
  fprintf(out, "setprot(0x19d000, 4096, RW): rc=%d errno=%d\n", r1, errno);
  if (r1 == 0) {
    unsigned char zero[4096];
    memset(zero, 0, sizeof(zero));
    int r2 = kernel_proc_copyin(pid, zero, 0x19d000, 4096);
    fprintf(out, "copyin(0x19d000, 4096): rc=%d errno=%d\n", r2, errno);
    kernel_set_vmem_protection(pid, 0x19d000, 4096, rx);
  }
  /* Verify. */
  unsigned char page[16];
  mdbg_copyout(pid, 0x19d000, page, 16);
  fprintf(out, "verify cave first 16 bytes: ");
  for (int i = 0; i < 16; ++i) fprintf(out, "%02x ", page[i]);
  fprintf(out, "\n");
  int pagezero = 1;
  for (int i = 0; i < 16; ++i) if (page[i]) pagezero = 0;
  fprintf(out, "cave zeroed: %s\n", pagezero ? "YES" : "NO");
  fclose(out);
  return 0;
}
