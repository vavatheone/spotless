/* Read-only sampler for the pinned Spotify telemetry flag. It never requests
 * playback or reads account, track, or credential data. */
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

#ifdef SPOTLESS_AD_STATE_DETAIL
#define LOG_PATH "/data/spotless-adskip-v22/ad-state-detail.log"
#else
#define LOG_PATH "/data/spotless-adskip-v22/ad-state.log"
#endif
#define BASE UINT64_C(0x400000)
#define AD_GETTER UINT64_C(0x46add0)
#define STATE_POINTER UINT64_C(0x5b1d98)

static int read_target(pid_t pid, uint64_t address, void *out, size_t size) {
  return mdbg_copyout(pid, (intptr_t)address, out, size) == 0 ? 0 : -1;
}

int main(void) {
  FILE *out = fopen(LOG_PATH, "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  uint32_t handle = 0;
  unsigned char getter[10];
  static const unsigned char expected[] =
      {0x48, 0x8b, 0x05, 0xc1, 0x6f, 0x14, 0x00, 0x48, 0x85, 0xc0};
  if (pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle) ||
      (uint64_t)kernel_dynlib_mapbase_addr(pid, handle) != BASE ||
      read_target(pid, AD_GETTER, getter, sizeof(getter)) ||
      memcmp(getter, expected, sizeof(expected))) {
    fprintf(out, "Pinned Spotify state getter unavailable; no sampling.\n");
    fclose(out);
    return 1;
  }
  fprintf(out, "Sampling Spotify telemetry flag only; pid=%d.\n", (int)pid);
  fflush(out);
#ifdef SPOTLESS_AD_STATE_DETAIL
  uint64_t state = 0, holder = 0, playback = 0;
  uint32_t flags = 0;
  unsigned char ready = 0, ad = 0;
  unsigned char skip_code[32];
  static const unsigned char original[] =
      {0x8b, 0x80, 0x9c, 0x00, 0x00, 0x00, 0xbb, 0xec};
  static const unsigned char patched[] =
      {0x8b, 0x80, 0x9c, 0x00, 0x00, 0x00, 0x25, 0xf7};
  if (!read_target(pid, UINT64_C(0x46a445), skip_code, sizeof(skip_code))) {
    fprintf(out, "skip_code=%s\n", !memcmp(skip_code, original, sizeof(original))
        ? "original" : !memcmp(skip_code, patched, sizeof(patched))
        ? "v16" : "unknown");
  }
  if (!read_target(pid, STATE_POINTER, &state, sizeof(state)) && state &&
      !read_target(pid, state + 0xed0, &ready, 1) &&
      !read_target(pid, state + 0xed2, &ad, 1)) {
    fprintf(out, "state_ready=%u is_ad_playing=%u\n", ready, ad);
    uint64_t slot = 0;
    uint32_t slot_flags = 0, slot_count = 0;
    if (!read_target(pid, state + 8, &slot, sizeof(slot)) && slot &&
        !read_target(pid, slot + 0x10, &slot_flags, sizeof(slot_flags)) &&
        !read_target(pid, slot + 0x1c, &slot_count, sizeof(slot_count))) {
      fprintf(out, "skip_slot_count=%" PRIu32 " skip_slot_bit8=%u\n",
              slot_count, (slot_flags >> 8) & 1u);
      if (!ready) fprintf(out, "snapshot_precheck=state_not_ready\n");
      else if (!slot_count) fprintf(out, "snapshot_precheck=empty_slot\n");
      else if (!(slot_flags & 0x100u)) fprintf(out, "snapshot_precheck=slot_bit8_clear\n");
      else fprintf(out, "snapshot_precheck=passed_slot_checks\n");
    } else {
      fprintf(out, "skip_slot=unavailable\n");
    }
    if (!read_target(pid, state + 0x260, &holder, sizeof(holder)) && holder &&
        !read_target(pid, holder, &playback, sizeof(playback)) && playback &&
        !read_target(pid, playback + 0x9c, &flags, sizeof(flags)))
      fprintf(out, "skip_flags=0x%08" PRIx32 " ad_disallow_bit=%u\n",
              flags, (flags >> 3) & 1u);
    else
      fprintf(out, "skip_flags=unavailable\n");
  } else {
    fprintf(out, "state=unavailable\n");
  }
  fclose(out);
  return 0;
#else
  int previous = -1;
  for (unsigned i = 0; i < 300 && backend_pid() == pid; ++i) {
    uint64_t state = 0;
    unsigned char flag = 0;
    if (read_target(pid, STATE_POINTER, &state, sizeof(state)) || !state ||
        read_target(pid, state + 0xed2, &flag, sizeof(flag)) || flag > 1) {
      if (previous != -2) {
        fprintf(out, "sample=%u unavailable\n", i);
        fflush(out);
      }
      previous = -2;
    } else if (previous != flag) {
      fprintf(out, "sample=%u is_ad_playing=%u\n", i, (unsigned)flag);
      fflush(out);
      previous = flag;
    }
    sleep(2);
  }
  fprintf(out, "Sampling ended. Flag is not proof of audible playback.\n");
  fclose(out);
  return 0;
#endif
}
