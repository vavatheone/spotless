/* Local-copy dry run of the selection candidate. Never writes to Spotify,
 * requests playback, or logs identifiers. */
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
#include "state_graph_filter.h"

static int read_target(pid_t pid, uint64_t address, void *out, size_t size) {
  return mdbg_copyout(pid, (intptr_t)address, out, size) == 0 ? 0 : -1;
}
int main(void) {
  FILE *out = fopen("/data/spotless-adskip-v22/graph-dryrun.log", "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  uint32_t handle = 0, listeners = 0;
  uint64_t outer = 0, table = 0, entries = 0, callback = 0, state = 0, selected = 0;
  size_t size = SG_REF_INDEX + 8;
  unsigned char *copy = malloc(size);
  if (!copy || pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle) ||
      (uint64_t)kernel_dynlib_mapbase_addr(pid, handle) != UINT64_C(0x400000) ||
      read_target(pid, UINT64_C(0x5b5140), &outer, sizeof(outer)) || !outer ||
      read_target(pid, outer, &table, sizeof(table)) || !table ||
      read_target(pid, table, &entries, sizeof(entries)) || !entries ||
      read_target(pid, table + 8, &listeners, sizeof(listeners)) || listeners != 6 ||
      read_target(pid, entries + 5 * 0x28 + 0x20, &callback, sizeof(callback)) ||
      callback != UINT64_C(0x4907c0) ||
      read_target(pid, entries + 5 * 0x28 + 8, &state, sizeof(state)) || !state ||
      read_target(pid, state + 0x260, &selected, sizeof(selected)) ||
      read_target(pid, state + 0x9970, copy, size)) {
    fputs("Pinned graph unavailable. No changes made.\n", out);
    free(copy);
    fclose(out);
    return 1;
  }
  uint64_t remote = state + 0x9970;
  unsigned int count = sg_u32(copy + SG_COUNT), tracks = sg_u32(copy + SG_TRACK_COUNT);
  if (count > SG_MAX_STATES || tracks > SG_MAX_TRACKS) {
    fputs("Graph bounds did not validate. No changes made.\n", out);
    free(copy);
    fclose(out);
    return 1;
  }
  int selected_index = -1;
  for (unsigned int i = 0; i < count; ++i) {
    unsigned char *slot = sg_state(copy, i);
    if (selected == remote + SG_STATES + (uint64_t)i * SG_STATE_SIZE)
      selected_index = (int)i;
    unsigned int t = sg_u32(slot + SG_TRACK_INDEX);
    uint64_t expected = remote + SG_TRACKS + (uint64_t)t * SG_TRACK_SIZE;
    if (t < tracks && sg_u64(slot + SG_TRACK_PTR) == expected)
      sg_set_u64(slot + SG_TRACK_PTR, (unsigned long)(copy + SG_TRACKS + t * SG_TRACK_SIZE));
    else sg_set_u64(slot + SG_TRACK_PTR, 0);
    for (unsigned int off = SG_NEXT; off <= SG_ADVANCE; off += 0x10) {
      unsigned int n = sg_u32(slot + off);
      if (n < count && sg_u64(slot + off + 8) == remote + SG_STATES + (uint64_t)n * SG_STATE_SIZE)
        sg_set_u64(slot + off + 8, (unsigned long)sg_state(copy, n));
      else sg_set_u64(slot + off + 8, 0);
    }
  }
  int ref = (int32_t)sg_u32(copy + SG_REF_INDEX);
  int selected_kind = selected_index >= 0 ? sg_kind(copy, (unsigned int)selected_index) : 0;
  int actual = sg_redirect_ref(copy);
  int replay = 0, replay_target = -1;
  if (selected_kind == 2) {
    sg_set_u32(copy + SG_REF_INDEX, (unsigned int)selected_index);
    replay = sg_redirect_ref(copy);
    if (replay) replay_target = (int)sg_u32(copy + SG_REF_INDEX);
  }
  fprintf(out, "states=%u tracks=%u incoming_ref=%d selected_index=%d "
          "selected_kind=%d actual_local_redirect=%d selected_replay=%d replay_target=%d\n",
          count, tracks, ref, selected_index, selected_kind, actual, replay, replay_target);
  fputs("Local copy only. No process writes or playback requests were made.\n", out);
  free(copy);
  fclose(out);
  return 0;
}