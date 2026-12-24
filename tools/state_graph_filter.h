#ifndef SPOTLESS_STATE_GRAPH_FILTER_H
#define SPOTLESS_STATE_GRAPH_FILTER_H

/* Build-pinned native state-machine layout, relative to the argument of
 * eboot2.bin+0x96f70. This transforms a fully resolved in-memory graph.
 * No network, playback, entitlement, or account operations are performed.
 * Unknown layouts and ambiguous paths are left untouched. */
#define SG_TRACKS 0x34u
#define SG_TRACK_SIZE 0x500u
#define SG_TRACK_COUNT 0x3c34u
#define SG_STATES 0x3c38u
#define SG_STATE_SIZE 0x208u
#define SG_COUNT 0x8760u
#define SG_REF_INDEX 0x8d00u
#define SG_MAX_TRACKS 12u
#define SG_MAX_STATES 37u
#define SG_TRACK_INDEX 0x24u
#define SG_TRACK_PTR 0x28u
#define SG_NEXT 0x30u
#define SG_ADVANCE 0x70u

static inline unsigned int sg_u32(const unsigned char *p) {
  return *(const unsigned int *)(const void *)p;
}
static inline unsigned long sg_u64(const unsigned char *p) {
  return *(const unsigned long *)(const void *)p;
}
static inline void sg_set_u32(unsigned char *p, unsigned int v) {
  *(unsigned int *)(void *)p = v;
}
static inline void sg_set_u64(unsigned char *p, unsigned long v) {
  *(unsigned long *)(void *)p = v;
}
static inline unsigned char *sg_state(unsigned char *m, unsigned int i) {
  return m + SG_STATES + (unsigned long)i * SG_STATE_SIZE;
}
static inline int sg_prefix(const unsigned char *s, const char *prefix) {
  for (unsigned int i = 0; prefix[i]; ++i)
    if (s[i] != (unsigned char)prefix[i]) return 0;
  return 1;
}
/* 1 = track, 2 = ad, 0 = unknown. The URI is the first track field. */
static inline int sg_kind(unsigned char *m, unsigned int i) {
  unsigned char *s = sg_state(m, i);
  unsigned int t = sg_u32(s + SG_TRACK_INDEX);
  unsigned int tracks = sg_u32(m + SG_TRACK_COUNT);
  if (tracks > SG_MAX_TRACKS || t >= tracks) return 0;
  unsigned char *track = m + SG_TRACKS + (unsigned long)t * SG_TRACK_SIZE;
  if (sg_u64(s + SG_TRACK_PTR) != (unsigned long)track) return 0;
  if (sg_prefix(track, "spotify:ad:")) return 2;
  if (sg_prefix(track, "spotify:track:")) return 1;
  return 0;
}
static inline int sg_edge(unsigned char *m, unsigned int count, unsigned int from,
                   unsigned int offset, unsigned int *to) {
  unsigned char *e = sg_state(m, from) + offset;
  unsigned int n = sg_u32(e);
  if (n >= count || sg_u64(e + 8) != (unsigned long)sg_state(m, n)) return 0;
  *to = n;
  return 1;
}
static inline int sg_after_ads(unsigned char *m, unsigned int count, unsigned int start,
                        unsigned int source, unsigned int *result) {
  unsigned long seen = 0;
  unsigned int n = start;
  for (unsigned int step = 0; step < count; ++step) {
    if (n == source || (seen & (1ul << n))) return 0;
    seen |= 1ul << n;
    int kind = sg_kind(m, n);
    if (kind == 1) { *result = n; return 1; }
    if (kind != 2 || !sg_edge(m, count, n, SG_ADVANCE, &n)) return 0;
  }
  return 0;
}
/* Called after the original resolver, before its caller uses the graph.
 * Only redirect forward edges that actually lead through identified ads.
 * Return the number of rewritten edges. No state IDs are synthesized. */
static inline unsigned int sg_filter(unsigned char *m) {
  if (!m) return 0;
  unsigned int count = sg_u32(m + SG_COUNT);
  if (!count || count > SG_MAX_STATES) return 0;
  struct sg_change { unsigned int source, offset, target; } changes[SG_MAX_STATES * 2];
  unsigned int used = 0;
  for (unsigned int i = 0; i < count; ++i) {
    if (sg_kind(m, i) != 1) continue;
    for (unsigned int branch = 0; branch < 2; ++branch) {
      unsigned int offset = branch ? SG_ADVANCE : SG_NEXT;
      unsigned int to = 0, after = 0;
      if (sg_edge(m, count, i, offset, &to) && sg_kind(m, to) == 2 &&
          sg_after_ads(m, count, to, i, &after)) {
        changes[used++] = (struct sg_change){i, offset, after};
      }
    }
  }
  for (unsigned int i = 0; i < used; ++i) {
    unsigned char *edge = sg_state(m, changes[i].source) + changes[i].offset;
    sg_set_u32(edge, changes[i].target);
    sg_set_u64(edge + 8, (unsigned long)sg_state(m, changes[i].target));
  }
  return used;
}

/* The native selector reads the incoming reference index after resolving the
 * graph. Redirect only an explicitly identified ad with a validated advance
 * path. The server may reject the resulting state reference. */
static inline int sg_redirect_ref(unsigned char *m) {
  if (!m) return 0;
  unsigned int count = sg_u32(m + SG_COUNT);
  unsigned int ref = sg_u32(m + SG_REF_INDEX), target = 0;
  if (!count || count > SG_MAX_STATES || ref >= count || sg_kind(m, ref) != 2)
    return 0;
  if (!sg_after_ads(m, count, ref, count, &target)) return 0;
  sg_set_u32(m + SG_REF_INDEX, target);
  return 1;
}
#endif


