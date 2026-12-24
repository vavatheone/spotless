/* Read-only snapshot taken while an advertisement is selected. Prints kinds,
 * counts and whether the ad's file key equals the key remembered by the
 * AdSwap stub. Never prints file keys or track identifiers. */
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
#include "state_graph_filter.h"
static int rd(pid_t pid, uint64_t a, void *o, size_t n) {
  return mdbg_copyout(pid, (intptr_t)a, o, n) == 0;
}
int main(void) {
  FILE *out = fopen("/data/spotless-adswap-state.log", "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  uint32_t handle = 0, listeners = 0;
  uint64_t outer = 0, table = 0, entries = 0, callback = 0, state = 0;
  if (pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle) ||
      (uint64_t)kernel_dynlib_mapbase_addr(pid, handle) != 0x400000 ||
      !rd(pid, 0x5b5140, &outer, 8) || !outer ||
      !rd(pid, outer, &table, 8) || !table ||
      !rd(pid, table, &entries, 8) || !entries ||
      !rd(pid, table + 8, &listeners, 4) || listeners != 6 ||
      !rd(pid, entries + 5 * 0x28 + 0x20, &callback, 8) || callback != 0x4907c0 ||
      !rd(pid, entries + 5 * 0x28 + 8, &state, 8) || !state) {
    fputs("state unavailable\n", out); fclose(out); return 1;
  }
  fprintf(out, "pid=%d state=0x%llx\n", (int)pid, (unsigned long long)state);
  unsigned char saved[20]; unsigned char have = 0;
  rd(pid, 0x59daf8, saved, 20);
  rd(pid, 0x59db10, &have, 1);
  fprintf(out, "stub saved_key_present=%u\n", have);
  unsigned int tracks = 0;
  if (!rd(pid, state + 0xd5a4, &tracks, 4) || tracks > 12) {
    fprintf(out, "invalid track count read\n"); fclose(out); return 1;
  }
  unsigned int count = 0;
  rd(pid, state + 0x120d0, &count, 4);
  unsigned int ref = 0;
  rd(pid, state + 0x12670, &ref, 4);
  unsigned long selected = 0;
  rd(pid, state + 0x260, &selected, 8);
  unsigned long states = (unsigned long)(state + 0xd5a8);
  int sel_ok = selected >= states && (selected - states) % SG_STATE_SIZE == 0;
  unsigned int sel_idx = sel_ok ? (unsigned int)((selected - states) / SG_STATE_SIZE) : 999;
  fprintf(out, "tracks=%u states=%u ref=%d selected_idx=%u\n", tracks, count, (int)ref, sel_idx);
  for (unsigned int i = 0; i < tracks; ++i) {
    unsigned char tr[0x500];
    if (!rd(pid, state + 0x99a4 + (uint64_t)i * 0x500, tr, sizeof(tr))) continue;
    const char *kind = sg_prefix(tr, "spotify:ad:") ? "ad" : sg_prefix(tr, "spotify:track:") ? "track" : "other";
    int match = 1;
    for (int j = 0; j < 20; ++j) if (tr[0x294 + j] != saved[j]) match = 0;
    unsigned int d0 = 0, d1 = 0;
    memcpy(&d0, tr + 0x2b0, 4); memcpy(&d1, tr + 0x2b4, 4);
    fprintf(out, "  track[%u] kind=%s key_equals_saved=%d ms0=%u ms1=%u\n", i, kind, match, d0, d1);
  }
  for (unsigned int i = 0; i < count && i < SG_MAX_STATES; ++i) {
    unsigned char st[SG_STATE_SIZE];
    if (!rd(pid, states + (uint64_t)i * SG_STATE_SIZE, st, sizeof(st))) continue;
    unsigned int ti = 0; unsigned long tp = 0;
    memcpy(&ti, st + SG_TRACK_INDEX, 4); memcpy(&tp, st + SG_TRACK_PTR, 8);
    unsigned int next = 0, adv = 0;
    memcpy(&next, st + SG_NEXT, 4); memcpy(&adv, st + SG_ADVANCE, 4);
    fprintf(out, "  state[%u]%s track_idx=%u next=%d adv=%d\n", i, (int)i == (int)sel_idx ? "*" : " ", ti, (int)next, (int)adv);
  }
  fclose(out);
  return 0;
}
