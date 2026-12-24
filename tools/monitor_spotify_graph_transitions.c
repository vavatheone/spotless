/* Read-only transition monitor. Logs structure and URI categories only. */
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
#include <unistd.h>
#include "backend.h"
#include "state_graph_filter.h"

static int read_target(pid_t pid, uint64_t address, void *out, size_t size) {
  return mdbg_copyout(pid, (intptr_t)address, out, size) == 0 ? 0 : -1;
}
static int kind_at(unsigned char *copy, uint64_t remote, unsigned int i,
                   unsigned int tracks) {
  unsigned char *slot = sg_state(copy, i);
  unsigned int t = sg_u32(slot + SG_TRACK_INDEX);
  if (t >= tracks || sg_u64(slot + SG_TRACK_PTR) !=
      remote + SG_TRACKS + (uint64_t)t * SG_TRACK_SIZE) return 0;
  unsigned char *uri = copy + SG_TRACKS + t * SG_TRACK_SIZE;
  if (sg_prefix(uri, "spotify:ad:")) return 2;
  if (sg_prefix(uri, "spotify:track:")) return 1;
  return 0;
}
int main(void) {
  FILE *out = fopen("/data/spotless-adskip-graph/transitions.log", "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  uint32_t handle = 0, listeners = 0;
  uint64_t outer = 0, table = 0, entries = 0, callback = 0, state = 0;
  unsigned char *copy = malloc(SG_REF_INDEX + 8);
  if (!copy || pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle) ||
      (uint64_t)kernel_dynlib_mapbase_addr(pid, handle) != UINT64_C(0x400000) ||
      read_target(pid, UINT64_C(0x5b5140), &outer, sizeof(outer)) || !outer ||
      read_target(pid, outer, &table, sizeof(table)) || !table ||
      read_target(pid, table, &entries, sizeof(entries)) || !entries ||
      read_target(pid, table + 8, &listeners, sizeof(listeners)) || listeners != 6 ||
      read_target(pid, entries + 5 * 0x28 + 0x20, &callback, sizeof(callback)) ||
      callback != UINT64_C(0x4907c0) ||
      read_target(pid, entries + 5 * 0x28 + 8, &state, sizeof(state)) || !state) {
    fputs("Pinned process unavailable. No changes made.\n", out);
    free(copy); fclose(out); return 1;
  }
  uint64_t remote = state + 0x9970;
  unsigned int last_count = ~0u;
  int last_selected = -2, last_kind = -1, last_next = -1, last_ref = -2;
  fputs("Read-only sampling started.\n", out); fflush(out);
  for (unsigned int sample = 0; sample < 120; ++sample) {
    uint64_t selected = 0;
    if (read_target(pid, state + 0x260, &selected, sizeof(selected)) ||
        read_target(pid, remote, copy, SG_REF_INDEX + 8)) break;
    unsigned int count = sg_u32(copy + SG_COUNT), tracks = sg_u32(copy + SG_TRACK_COUNT);
    if (count > SG_MAX_STATES || tracks > SG_MAX_TRACKS) break;
    int index = -1, kind = 0, next_kind = 0, ref = (int32_t)sg_u32(copy + SG_REF_INDEX);
    uint64_t first = remote + SG_STATES;
    if (selected >= first && (selected - first) % SG_STATE_SIZE == 0 &&
        (selected - first) / SG_STATE_SIZE < count) {
      index = (int)((selected - first) / SG_STATE_SIZE);
      kind = kind_at(copy, remote, (unsigned int)index, tracks);
      unsigned char *slot = sg_state(copy, (unsigned int)index);
      unsigned int n = sg_u32(slot + SG_ADVANCE);
      if (n < count && sg_u64(slot + SG_ADVANCE + 8) == first + (uint64_t)n * SG_STATE_SIZE)
        next_kind = kind_at(copy, remote, n, tracks);
    }
    if (count != last_count || index != last_selected || kind != last_kind ||
        next_kind != last_next || ref != last_ref) {
      fprintf(out, "sample=%u states=%u tracks=%u selected=%d kind=%d advance_kind=%d ref=%d\n",
              sample, count, tracks, index, kind, next_kind, ref);
      fflush(out);
      last_count = count; last_selected = index; last_kind = kind;
      last_next = next_kind; last_ref = ref;
    }
    sleep(1);
  }
  fputs("Sampling ended. No process writes or playback requests.\n", out);
  free(copy); fclose(out); return 0;
}