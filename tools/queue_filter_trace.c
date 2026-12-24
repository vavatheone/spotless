#include "state_graph_filter.h"
typedef unsigned long usize;
extern int (*spotless_trace_open)(const char *,int,...);
extern long (*spotless_trace_write)(int,const void *,usize);
extern int (*spotless_trace_close)(int);
extern long (*spotless_trace_seek)(int,long,int);
extern int *(*spotless_trace_errno)(void);

void spotless_queue_filter(const unsigned char *state) {
  if (!state) return;
  unsigned char *m = (unsigned char *)(void *)(state + 0x9970);
  unsigned int count = sg_u32(m + SG_COUNT), tracks = sg_u32(m + SG_TRACK_COUNT);
  if (!count || count > SG_MAX_STATES || !tracks || tracks > SG_MAX_TRACKS) return;
  unsigned int nonads = 0;
  for (unsigned int i = 0; i < count; ++i) if (sg_kind(m, i) != 2) ++nonads;
  if (nonads == 0 || nonads == count) return;
  /* Redirect edges that lead through ads to the first reachable non-ad.
   * If none is reachable, null the edge so the player stops at the end of
   * the current track instead of walking into an ad. */
  unsigned int removed = 0;
  for (unsigned int i = 0; i < count; ++i) {
    if (sg_kind(m, i) == 2) continue;
    for (unsigned int e = 0; e < 3; ++e) {
      unsigned int off = (e == 0) ? SG_NEXT : (e == 1) ? SG_ADVANCE : 0x40u;
      unsigned char *slot = sg_state(m, i);
      unsigned int to = sg_u32(slot + off);
      if (to >= count) continue;
      unsigned long ptr = sg_u64(slot + off + 8);
      if (ptr != (unsigned long)sg_state(m, to)) continue;
      if (sg_kind(m, to) != 2) continue;
      unsigned int found = 0; int ok = 0;
      unsigned int cur = to; unsigned long seen = 0;
      for (unsigned int step = 0; step < count; ++step) {
        if (cur >= count || (seen & (1ul << cur))) { ok = 0; break; }
        seen |= 1ul << cur;
        int k = sg_kind(m, cur);
        if (k == 1) { found = cur; ok = 1; break; }
        if (k != 2) { ok = -1; break; }
        unsigned int nxt = sg_u32(sg_state(m, cur) + off);
        unsigned long nptr = sg_u64(sg_state(m, cur) + off + 8);
        if (nxt >= count || nptr != (unsigned long)sg_state(m, nxt)) { ok = -1; break; }
        cur = nxt;
      }
      if (ok == 1) {
        sg_set_u32(slot + off, found);
        sg_set_u64(slot + off + 8, (unsigned long)sg_state(m, found));
        ++removed;
      } else {
        sg_set_u32(slot + off, 0xffffffffu);
        sg_set_u64(slot + off + 8, 0);
        if (off == SG_ADVANCE) slot[off + 4] = 0;
        ++removed;
      }
    }
  }
  /* If the replace handler selected an ad, move the selection to the first
   * non-ad state in the same page. */
  unsigned long selected = *(const volatile unsigned long *)(const void *)(state + 0x260);
  unsigned long first = (unsigned long)(m + SG_STATES);
  if (selected >= first && (selected - first) % SG_STATE_SIZE == 0) {
    unsigned int si = (unsigned int)((selected - first) / SG_STATE_SIZE);
    if (si < count && sg_kind(m, si) == 2) {
      for (unsigned int i = 0; i < count; ++i) {
        if (sg_kind(m, i) != 2) {
          *(unsigned long *)(void *)(state + 0x260) = (unsigned long)sg_state(m, i);
          break;
        }
      }
    }
  }
  if (!spotless_trace_open || !spotless_trace_write || !spotless_trace_close ||
      !spotless_trace_seek || !spotless_trace_errno) return;
  char line[8] = {'q', '=', '0', '0', ' ', 'n', '=', '0'};
  const char hexd[] = "0123456789abcdef";
  line[2] = hexd[(removed >> 4) & 15];
  line[3] = hexd[removed & 15];
  line[7] = hexd[nonads & 15];
  int *err = spotless_trace_errno(), saved = err ? *err : 0;
  int fd = spotless_trace_open("/music_core/spotless-queue-filter.log", 0x209, 0666);
  if (fd >= 0) {
    long pos = spotless_trace_seek(fd, 0, 2);
    if (pos >= 0 && pos < 2048) {
      (void)spotless_trace_write(fd, line, 8);
      (void)spotless_trace_write(fd, "\n", 1);
    }
    (void)spotless_trace_close(fd);
  }
  if (err) *err = saved;
}
