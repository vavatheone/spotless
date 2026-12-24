/* Bounded read-only monitor. Captures one local-copy dry run when the
 * selected native state is an ad. No playback requests are made. */
#define main run_graph_snapshot
#include "probe_spotify_graph_dryrun.c"
#undef main
#include <unistd.h>

int main(void) {
  FILE *out = fopen("/data/spotless-adskip-v22/graph-monitor.log", "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  uint32_t handle = 0, listeners = 0;
  uint64_t outer = 0, table = 0, entries = 0, callback = 0, state = 0;
  if (pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle) ||
      (uint64_t)kernel_dynlib_mapbase_addr(pid, handle) != UINT64_C(0x400000) ||
      read_target(pid, UINT64_C(0x5b5140), &outer, sizeof(outer)) || !outer ||
      read_target(pid, outer, &table, sizeof(table)) || !table ||
      read_target(pid, table, &entries, sizeof(entries)) || !entries ||
      read_target(pid, table + 8, &listeners, sizeof(listeners)) || listeners != 6 ||
      read_target(pid, entries + 5 * 0x28 + 0x20, &callback, sizeof(callback)) ||
      callback != UINT64_C(0x4907c0) ||
      read_target(pid, entries + 5 * 0x28 + 8, &state, sizeof(state)) || !state) {
    fputs("Pinned process unavailable. No changes made.\n", out);
    fclose(out);
    return 1;
  }
  fputs("Sampling selected state for up to ten minutes. Read only.\n", out);
  fflush(out);
  for (unsigned int sample = 0; sample < 300; ++sample) {
    uint64_t selected = 0, track_ptr = 0;
    uint32_t count = 0, tracks = 0, track = 0;
    uint64_t remote = state + 0x9970;
    if (read_target(pid, state + 0x260, &selected, sizeof(selected)) ||
        read_target(pid, remote + SG_COUNT, &count, sizeof(count)) ||
        read_target(pid, remote + SG_TRACK_COUNT, &tracks, sizeof(tracks)) ||
        count > SG_MAX_STATES || tracks > SG_MAX_TRACKS) break;
    uint64_t first = remote + SG_STATES;
    if (selected >= first && (selected - first) % SG_STATE_SIZE == 0 &&
        (selected - first) / SG_STATE_SIZE < count &&
        !read_target(pid, selected + SG_TRACK_INDEX, &track, sizeof(track)) &&
        track < tracks && !read_target(pid, selected + SG_TRACK_PTR, &track_ptr, sizeof(track_ptr)) &&
        track_ptr == remote + SG_TRACKS + (uint64_t)track * SG_TRACK_SIZE) {
      unsigned char prefix[11];
      if (!read_target(pid, track_ptr, prefix, sizeof(prefix)) && !memcmp(prefix, "spotify:ad:", 11)) {
        int result = run_graph_snapshot();
        fprintf(out, "Selected ad observed at sample %u; local snapshot result=%d.\n", sample, result);
        fclose(out);
        return result;
      }
    }
    sleep(2);
  }
  fputs("Sampling ended without a captured selected ad. No changes made.\n", out);
  fclose(out);
  return 0;
}