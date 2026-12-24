/* Read-only snapshot of the pinned track playback state. No track identifiers
 * or account data are read. The fields describe structure, not playability. */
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
  FILE *out = fopen("/data/spotless-adskip-v22/queue-shape.log", "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  uint32_t handle = 0, count = 0, index = 0;
  uint64_t state = 0, module = 0, playback = 0;
  unsigned char code[7];
  static const unsigned char expected[] = {0x48, 0x8b, 0x05, 0xc1, 0x6f, 0x14, 0x00};
  if (pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle) ||
      (uint64_t)kernel_dynlib_mapbase_addr(pid, handle) != UINT64_C(0x400000) ||
      read_target(pid, UINT64_C(0x46add0), code, sizeof(code)) ||
      memcmp(code, expected, sizeof(code)) ||
      read_target(pid, UINT64_C(0x5b1d98), &state, sizeof(state)) || !state ||
      read_target(pid, state + 0x260, &module, sizeof(module)) || !module ||
      read_target(pid, module + 0x28, &playback, sizeof(playback)) || !playback ||
      read_target(pid, playback + 0x360, &count, sizeof(count)) || count > 3 ||
      read_target(pid, playback + 0x4f4, &index, sizeof(index)) || index > count) {
    fprintf(out, "Pinned playback state unavailable or changed.\n");
    fclose(out);
    return 1;
  }
  fprintf(out, "Playback entries=%" PRIu32 " current_index=%" PRIu32 "\n", count, index);
  for (uint32_t i = 0; i < count; ++i) {
    uint32_t field18 = 0, field20 = 0;
    uint64_t entry = playback + 0x2c4 + (uint64_t)i * 0x34;
    if (read_target(pid, entry + 0x18, &field18, sizeof(field18)) ||
        read_target(pid, entry + 0x20, &field20, sizeof(field20))) {
      fprintf(out, "Entry %u unavailable\n", i);
      continue;
    }
    fprintf(out, "Entry %u field18_is_2=%u field20_is_2=%u\n",
            i, field18 == 2, field20 == 2);
  }
  fclose(out);
  return 0;
}
