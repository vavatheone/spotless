#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "state_graph_filter.h"
/* Trace slots are unresolved on host: logging path must be skipped safely. */
int (*spotless_trace_open)(const char *,int,...);
long (*spotless_trace_write)(int,const void *,unsigned long);
int (*spotless_trace_close)(int);
long (*spotless_trace_seek)(int,long,int);
int *(*spotless_trace_errno)(void);
void spotless_select_observe(const unsigned char *,unsigned long,unsigned long);
static unsigned char *state, *m;
static void build(void) {
  state=calloc(1,0x14000); assert(state);
  m=state+0x9970;
  sg_set_u32(m+SG_COUNT,3); sg_set_u32(m+SG_TRACK_COUNT,3);
  for(unsigned int i=0;i<3;++i) {
    unsigned char *track=m+SG_TRACKS+(unsigned long)i*SG_TRACK_SIZE;
    strcpy((char *)track,i==1?"spotify:ad:sample":"spotify:track:sample");
    sg_set_u32(track+0x2b0,180000u+i); sg_set_u32(track+0x2b4,180000u+i);
    unsigned char *slot=sg_state(m,i);
    sg_set_u32(slot+SG_TRACK_INDEX,i); sg_set_u64(slot+SG_TRACK_PTR,(unsigned long)track);
  }
}
int main(void) {
  build();
  /* Music target: byte-for-byte no change. */
  unsigned char *before=malloc(0x14000); memcpy(before,state,0x14000);
  spotless_select_observe(state,(unsigned long)sg_state(m,0),0);
  assert(!memcmp(before,state,0x14000));
  /* Ad target: exactly the two duration fields change, to 1000 ms. */
  spotless_select_observe(state,(unsigned long)sg_state(m,1),0);
  unsigned char *ad=m+SG_TRACKS+SG_TRACK_SIZE;
  assert(sg_u32(ad+0x2b0)==1000u && sg_u32(ad+0x2b4)==1000u);
  sg_set_u32(ad+0x2b0,180001u); sg_set_u32(ad+0x2b4,180001u);
  assert(!memcmp(before,state,0x14000));
  /* Invalid / foreign pointers and unknown layouts are ignored. */
  spotless_select_observe(state,(unsigned long)sg_state(m,2)+1,0);
  spotless_select_observe(state,(unsigned long)sg_state(m,3),0);
  spotless_select_observe(NULL,0,0);
  sg_set_u32(m+SG_COUNT,0);
  spotless_select_observe(state,(unsigned long)sg_state(m,1),0);
  sg_set_u32(m+SG_COUNT,3); /* undo the test's own layout change */
  assert(!memcmp(before,state,0x14000));
  free(before); free(state);
  puts("ad duration neutraliser tests passed");
  return 0;
}
