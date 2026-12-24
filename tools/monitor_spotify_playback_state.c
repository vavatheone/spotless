/* Read-only, bounded sampling of the pinned playback state. No track identifiers
 * or account data are read. A count does not establish playability. */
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

static int read_target(pid_t pid, uint64_t address, void *out, size_t size) {
  return mdbg_copyout(pid, (intptr_t)address, out, size) == 0 ? 0 : -1;
}

int main(void) {
  FILE *out = fopen("/data/spotless-adskip-v22/playback-state-trace.log", "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  uint32_t handle = 0;
  unsigned char code[7];
  static const unsigned char expected[] = {0x48, 0x8b, 0x05, 0xc1, 0x6f, 0x14, 0x00};
  if (pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle) ||
      (uint64_t)kernel_dynlib_mapbase_addr(pid, handle) != UINT64_C(0x400000) ||
      read_target(pid, UINT64_C(0x46add0), code, sizeof(code)) ||
      memcmp(code, expected, sizeof(expected))) {
    fprintf(out, "Pinned playback state unavailable or changed.\n");
    fclose(out);
    return 1;
  }
  int was_available = -1;
  uint32_t last_count = 0, last_index = 0;
  unsigned char last_ad = 0;
  for (unsigned sample = 0; sample < 300 && backend_pid() == pid; ++sample) {
    uint64_t state = 0, module = 0, playback = 0;
    uint32_t count = 0, index = 0;
    unsigned char ad = 0;
    int available = !read_target(pid, UINT64_C(0x5b1d98), &state, sizeof(state)) && state &&
        !read_target(pid, state + 0xed2, &ad, sizeof(ad)) && ad <= 1 &&
        !read_target(pid, state + 0x260, &module, sizeof(module)) && module &&
        !read_target(pid, module + 0x28, &playback, sizeof(playback)) && playback &&
        !read_target(pid, playback + 0x360, &count, sizeof(count)) && count <= 3 &&
        !read_target(pid, playback + 0x4f4, &index, sizeof(index)) && index <= count;
    if (!available && was_available != 0) {
      fprintf(out, "sample=%u state=unavailable\n", sample);
      fflush(out);
    } else if (available && (was_available != 1 || count != last_count ||
                             index != last_index || ad != last_ad)) {
      fprintf(out, "sample=%u is_ad_playing=%u entries=%" PRIu32 " index=%" PRIu32 "\n",
              sample, (unsigned)ad, count, index);
      fflush(out);
    }
    was_available = available;
    last_count = count;
    last_index = index;
    last_ad = ad;
    sleep(2);
  }
  fprintf(out, "Sampling ended. No playback requests were made.\n");
  fclose(out);
  return 0;
}
