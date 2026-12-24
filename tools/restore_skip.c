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
  FILE *out = fopen("/data/skip-restore.log", "w");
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
  unsigned char original_skip[32] = {
    0x8b,0x80,0x9c,0x00,0x00,0x00,0xbb,0xec,0x03,0x00,0x00,0xa8,0x08,0x0f,0x85,0x18,
    0x01,0x00,0x00,0xbb,0xf6,0x03,0x00,0x00,0x85,0xc0,0x0f,0x85,0x0b,0x01,0x00,0x00};
  int ok = 0;
  if (kernel_set_vmem_protection(pid, 0x46a445, 32, rw) == 0) {
    ok = (kernel_proc_copyin(pid, original_skip, 0x46a445, 32) == 0);
    kernel_set_vmem_protection(pid, 0x46a445, 32, rx);
  }
  fprintf(out, "skip block restore: %s\n", ok ? "OK" : "FAIL");
  unsigned char check[32];
  mdbg_copyout(pid, 0x46a445, check, 32);
  fprintf(out, "verify: ");
  for (int i = 0; i < 32; ++i) fprintf(out, "%02x ", check[i]);
  fprintf(out, "\n");
  fclose(out);
  return ok ? 0 : 1;
}
