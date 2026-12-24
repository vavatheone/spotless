#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "state_graph_filter.h"

static unsigned char *machine(unsigned int count) {
  unsigned char *m = calloc(1, SG_REF_INDEX + 8);
  assert(m);
  assert(count <= SG_MAX_TRACKS);
  sg_set_u32(m + SG_COUNT, count);
  sg_set_u32(m + SG_TRACK_COUNT, count);
  for (unsigned int i = 0; i < count; ++i) {
    unsigned char *s = sg_state(m, i);
    sg_set_u32(s + SG_TRACK_INDEX, i);
    sg_set_u64(s + SG_TRACK_PTR, (unsigned long)(m + SG_TRACKS + i * SG_TRACK_SIZE));
    for (unsigned int off = SG_NEXT; off <= SG_ADVANCE; off += 0x10)
      sg_set_u32(s + off, ~0u);
    strcpy((char *)(m + SG_TRACKS + i * SG_TRACK_SIZE), "spotify:track:fixture");
  }
  return m;
}
static void kind(unsigned char *m, unsigned int i, const char *uri) {
  unsigned char *t = m + SG_TRACKS + i * SG_TRACK_SIZE;
  memset(t, 0, 40);
  strcpy((char *)t, uri);
}
static void edge(unsigned char *m, unsigned int a, unsigned int off, unsigned int b) {
  unsigned char *e = sg_state(m, a) + off;
  sg_set_u32(e, b);
  sg_set_u64(e + 8, (unsigned long)sg_state(m, b));
}
static unsigned int dest(unsigned char *m, unsigned int a, unsigned int off) {
  unsigned int n = ~0u;
  assert(sg_edge(m, sg_u32(m + SG_COUNT), a, off, &n));
  return n;
}
int main(void) {
  unsigned char *m = machine(4);
  kind(m, 1, "spotify:ad:fixture");
  kind(m, 2, "spotify:ad:fixture");
  edge(m, 0, SG_NEXT, 1); edge(m, 0, SG_ADVANCE, 1);
  edge(m, 1, SG_ADVANCE, 2); edge(m, 2, SG_ADVANCE, 3);
  edge(m, 0, 0x40, 1);
  assert(sg_filter(m) == 2);
  assert(dest(m, 0, SG_NEXT) == 3 && dest(m, 0, SG_ADVANCE) == 3);
  assert(dest(m, 0, 0x40) == 1);
  assert(sg_filter(m) == 0);
  free(m);

  m = machine(3);
  kind(m, 1, "spotify:ad:fixture"); kind(m, 2, "spotify:ad:fixture");
  edge(m, 0, SG_NEXT, 1); edge(m, 1, SG_ADVANCE, 2); edge(m, 2, SG_ADVANCE, 1);
  assert(sg_filter(m) == 0 && dest(m, 0, SG_NEXT) == 1);
  kind(m, 2, "unknown");
  assert(sg_filter(m) == 0);
  kind(m, 2, "spotify:track:fixture");
  sg_set_u64(sg_state(m, 1) + SG_ADVANCE + 8, 0);
  assert(sg_filter(m) == 0);
  free(m);

  m = machine(2);
  kind(m, 1, "spotify:ad:fixture");
  edge(m, 0, SG_NEXT, 1); edge(m, 1, SG_ADVANCE, 0);
  assert(sg_filter(m) == 0);
  sg_set_u32(m + SG_TRACK_COUNT, 13);
  assert(sg_filter(m) == 0);
  sg_set_u32(m + SG_COUNT, 38);
  assert(sg_filter(m) == 0);
  free(m);
  assert(sg_filter(NULL) == 0);
  assert(sg_redirect_ref(NULL) == 0);
  /* Shape observed in the live graph. The selected ad has no incoming
   * forward edge, but its advance link points to a track. */
  m = machine(4);
  kind(m, 2, "spotify:ad:fixture");
  edge(m, 2, SG_ADVANCE, 3);
  sg_set_u32(m + SG_REF_INDEX, 2);
  unsigned char *before = malloc(SG_REF_INDEX + 8);
  assert(before);
  memcpy(before, m, SG_REF_INDEX + 8);
  assert(sg_redirect_ref(m) == 1 && sg_u32(m + SG_REF_INDEX) == 3);
  sg_set_u32(m + SG_REF_INDEX, 2);
  assert(!memcmp(before, m, SG_REF_INDEX + 8));
  free(before);
  free(m);
  m = machine(4);
  kind(m, 1, "spotify:ad:fixture"); kind(m, 2, "spotify:ad:fixture");
  edge(m, 1, SG_ADVANCE, 2); edge(m, 2, SG_ADVANCE, 3);
  sg_set_u32(m + SG_REF_INDEX, 1);
  assert(sg_redirect_ref(m) == 1 && sg_u32(m + SG_REF_INDEX) == 3);
  assert(sg_redirect_ref(m) == 0);
  sg_set_u32(m + SG_REF_INDEX, 1);
  edge(m, 2, SG_ADVANCE, 1);
  assert(sg_redirect_ref(m) == 0 && sg_u32(m + SG_REF_INDEX) == 1);
  edge(m, 2, SG_ADVANCE, 3);
  kind(m, 3, "spotify:episode:fixture");
  assert(sg_redirect_ref(m) == 0 && sg_u32(m + SG_REF_INDEX) == 1);
  sg_set_u32(m + SG_REF_INDEX, ~0u);
  assert(sg_redirect_ref(m) == 0);
  free(m);
  puts("state graph filter tests passed");
  return 0;
}

