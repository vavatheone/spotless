/* Read-only inspection of the pinned native event listener table. */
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
#include <ps5/mdbg.h>
#include "backend.h"

static int read_target(pid_t pid, uint64_t address, void *out, size_t size) {
  return mdbg_copyout(pid, (intptr_t)address, out, size) == 0 ? 0 : -1;
}

int main(void) {
  FILE *out = fopen("/data/spotless-adskip-v22/event-listeners.log", "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  uint32_t handle = 0, count = 0;
  uint64_t outer = 0, state = 0, entries = 0;
  unsigned char code[7];
  static const unsigned char expected[] = {0x48, 0x8b, 0x05, 0xe8, 0xfa, 0x12, 0x00};
  if (pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle) ||
      (uint64_t)kernel_dynlib_mapbase_addr(pid, handle) != UINT64_C(0x400000) ||
      read_target(pid, UINT64_C(0x485651), code, sizeof(code)) ||
      memcmp(code, expected, sizeof(code)) ||
      read_target(pid, UINT64_C(0x5b5140), &outer, sizeof(outer)) || !outer ||
      read_target(pid, outer, &state, sizeof(state)) || !state ||
      read_target(pid, state, &entries, sizeof(entries)) || !entries ||
      read_target(pid, state + 8, &count, sizeof(count)) || count > 32) {
    fprintf(out, "Pinned listener table unavailable. No changes made.\n");
    fclose(out);
    return 1;
  }
  fprintf(out, "Listener count=%" PRIu32 "\n", count);
  for (uint32_t i = 0; i < count; ++i) {
    uint64_t callback = 0;
    if (read_target(pid, entries + (uint64_t)i * 0x28 + 0x20,
                    &callback, sizeof(callback))) {
      fprintf(out, "Listener %u unavailable\n", i);
    } else if (callback >= UINT64_C(0x400000) && callback < UINT64_C(0x514000)) {
      fprintf(out, "Listener %u eboot2_offset=0x%" PRIx64 "\n", i,
              callback - UINT64_C(0x400000));
    } else {
      fprintf(out, "Listener %u outside eboot2 text\n", i);
    }
  }
  fclose(out);
  return 0;
}
