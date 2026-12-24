#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int (*spotless_trace_open)(const char *,int,...);
long (*spotless_trace_write)(int,const void *,unsigned long);
int (*spotless_trace_close)(int);
long (*spotless_trace_seek)(int,long,int);
int *(*spotless_trace_errno)(void);
#include "queue_filter_trace.c"
static unsigned char *state,*m;
static void build(int nstates,int nad) {
  state=calloc(1,0x14000); assert(state); m=state+0x9970;
  sg_set_u32(m+SG_COUNT,nstates); sg_set_u32(m+SG_TRACK_COUNT,nstates);
  for(unsigned int i=0;i<(unsigned)nstates;++i) {
    unsigned char *track=m+SG_TRACKS+(unsigned long)i*SG_TRACK_SIZE;
    strcpy((char *)track,i<nad?"spotify:ad:sample":"spotify:track:sample");
    unsigned char *slot=sg_state(m,i);
    sg_set_u32(slot+SG_TRACK_INDEX,i); sg_set_u64(slot+SG_TRACK_PTR,(unsigned long)track);
    if(i+1<nstates) { sg_set_u32(slot+SG_ADVANCE,i+1); sg_set_u64(slot+SG_ADVANCE+8,(unsigned long)sg_state(m,i+1)); }
  }
}
int main(void) {
  /* mixed page: T0 -> ad1 -> ad2 -> T3, selection on ad1 */
  build(4,2);
  sg_set_u64(state+0x260,(unsigned long)sg_state(m,1));
  sg_set_u32(sg_state(m,0)+SG_ADVANCE,1); sg_set_u64(sg_state(m,0)+SG_ADVANCE+8,(unsigned long)sg_state(m,1));
  spotless_queue_filter(state);
  /* T0's advance should now point to T3 (index 3). */
  assert(sg_u32(sg_state(m,0)+SG_ADVANCE)==3);
  assert(sg_u64(sg_state(m,0)+SG_ADVANCE+8)==(unsigned long)sg_state(m,3));
  /* selection moved off the ad. */
  assert(*(unsigned long *)(void *)(state+0x260)!=(unsigned long)sg_state(m,1));
  /* all-ads page: untouched. */
  build(3,3);
  sg_set_u64(state+0x260,(unsigned long)sg_state(m,0));
  unsigned char snap[0x14000]; memcpy(snap,state,0x14000);
  spotless_queue_filter(state);
  assert(!memcmp(snap,state,0x14000));
  /* no-ads page: untouched. */
  build(3,0);
  sg_set_u64(state+0x260,(unsigned long)sg_state(m,0));
  memcpy(snap,state,0x14000);
  spotless_queue_filter(state);
  assert(!memcmp(snap,state,0x14000));
  /* null args safe. */
  spotless_queue_filter(NULL);
  free(state);
  puts("queue filter tests passed");
  return 0;
}
