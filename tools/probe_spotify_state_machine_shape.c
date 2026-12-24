/* Read-only structural snapshot of the pinned native track state machine.
 * Does not read track identifiers, audio, or credentials. */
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
  FILE *out = fopen("/data/spotless-adskip-v22/state-machine-shape.log", "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  uint32_t handle = 0, listeners = 0, count = 0, tracks = 0;
  int32_t index = -1;
  uint64_t outer = 0, table = 0, entries = 0, callback = 0, state = 0, selected = 0;
  if (pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle) ||
      (uint64_t)kernel_dynlib_mapbase_addr(pid, handle) != UINT64_C(0x400000) ||
      read_target(pid, UINT64_C(0x5b5140), &outer, sizeof(outer)) || !outer ||
      read_target(pid, outer, &table, sizeof(table)) || !table ||
      read_target(pid, table, &entries, sizeof(entries)) || !entries ||
      read_target(pid, table + 8, &listeners, sizeof(listeners)) || listeners != 6 ||
      read_target(pid, entries + 5 * 0x28 + 0x20, &callback, sizeof(callback)) ||
      callback != UINT64_C(0x4907c0) ||
      read_target(pid, entries + 5 * 0x28 + 8, &state, sizeof(state)) || !state ||
      read_target(pid, state + 0x120d0, &count, sizeof(count)) ||
      read_target(pid, state + 0xd5a4, &tracks, sizeof(tracks)) ||
      read_target(pid, state + 0x12670, &index, sizeof(index)) ||
      read_target(pid, state + 0x260, &selected, sizeof(selected))) {
    fprintf(out, "Pinned track state unavailable. No changes made.\n");
    fclose(out);
    return 1;
  }
  if (count > 37 || index < -1 || (index >= 0 && (uint32_t)index >= count)) {
    fprintf(out, "Track state layout did not validate. No changes made.\n");
    fclose(out);
    return 1;
  }
  int selected_index = -1;
  int32_t current_index = -1;
  uint64_t global = 0;
  uint8_t ad_flag = 0;
  (void)read_target(pid, state + 0x12658, &current_index, sizeof(current_index));
  if (!read_target(pid, UINT64_C(0x5b1d98), &global, sizeof(global)) && global)
    (void)read_target(pid, global + 0xed2, &ad_flag, sizeof(ad_flag));
  for (uint32_t i = 0; i < count; ++i)
    if (selected == state + 0xd5a8 + (uint64_t)i * 0x208) selected_index = (int)i;
  int matches = index >= 0 && selected_index == index;
  fprintf(out, "state_count=%" PRIu32 " state_index=%" PRId32
          " track_count=%" PRIu32 " current_index=%" PRId32 " selected_index=%d ref_matches=%d ad_flag=%u\n", count, index, tracks, current_index, selected_index, matches, ad_flag);
  for (uint32_t i = 0; i < count; ++i) {
    uint64_t slot = state + 0xd5a8 + (uint64_t)i * 0x208;
    int32_t track = -1, edges[5] = {-1, -1, -1, -1, -1};
    uint64_t track_ptr = 0;
    unsigned char metadata[0x500];
    const char *kind = "unknown";
    int uri_offset = -1;
    if (read_target(pid, slot + 0x24, &track, sizeof(track)) ||
        read_target(pid, slot + 0x28, &track_ptr, sizeof(track_ptr))) continue;
    if (track >= 0 && track < 12 &&
        track_ptr == state + 0x99a4 + (uint64_t)track * 0x500 &&
        !read_target(pid, track_ptr, metadata, sizeof(metadata))) {
      int ad = 0, song = 0;
      for (size_t j = 0; j + 14 <= sizeof(metadata); ++j) {
        int is_ad = !memcmp(metadata + j, "spotify:ad:", 11);
        int is_song = !memcmp(metadata + j, "spotify:track:", 14);
        if ((is_ad || is_song) && uri_offset < 0) uri_offset = (int)j;
        ad |= is_ad;
        song |= is_song;
      }

      if (ad && !song) kind = "ad";
      if (song && !ad) kind = "track";
    }
    for (size_t j = 0; j < 5; ++j)
      if (read_target(pid, slot + 0x30 + j * 0x10, &edges[j], sizeof(edges[j])))
        edges[j] = -1;
    fprintf(out, "slot=%" PRIu32 " kind=%s uri_offset=%d edges=%" PRId32 ",%" PRId32
            ",%" PRId32 ",%" PRId32 ",%" PRId32 "\n", i, kind, uri_offset,
            edges[0], edges[1], edges[2], edges[3], edges[4]);
  }
  fclose(out);
  return 0;
}




