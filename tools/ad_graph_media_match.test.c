#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ad_graph_media_match.h"
static const char *path="/audio/0123456789abcdef0123456789abcdef01234567?test=1";
static void key(unsigned char *track) {
  const char *s="0123456789abcdef0123456789abcdef01234567";
  for(unsigned int i=0;i<20;++i) track[0x294+i]=(unsigned char)((sp_hex(s[2*i])<<4)|sp_hex(s[2*i+1]));
}
static void edge(unsigned char *m,unsigned int from,int to) {
  unsigned char *e=sg_state(m,from)+SG_ADVANCE;
  sg_set_u32(e,to<0?~0u:(unsigned int)to);
  sg_set_u64(e+8,to<0?0:(unsigned long)sg_state(m,(unsigned int)to));
}
int main(void) {
  unsigned char *state=calloc(1,0x14000); assert(state);
  unsigned char *m=state+0x9970;
  sg_set_u32(m+SG_COUNT,3);sg_set_u32(m+SG_TRACK_COUNT,3);
  for(unsigned int i=0;i<3;++i) {
    unsigned char *track=m+SG_TRACKS+(unsigned long)i*SG_TRACK_SIZE;
    strcpy((char *)track,i<2?"spotify:ad:example":"spotify:track:example");
    unsigned char *slot=sg_state(m,i);
    sg_set_u32(slot+SG_TRACK_INDEX,i);sg_set_u64(slot+SG_TRACK_PTR,(unsigned long)track);
  }
  key(m+SG_TRACKS);
  sg_set_u64(state+0x260,(unsigned long)sg_state(m,0));
  edge(m,0,1);edge(m,1,2);
  assert(sp_ad_graph_media_match(path,state)==1);
  assert(sp_ad_graph_media_stage(path,state)==127); /* 63 predicate bits + valid index */
  sg_set_u64(state+0x260,(unsigned long)sg_state(m,1));
  assert(sp_ad_graph_media_match(path,state)==0); /* prefetched ad key */
  assert((sp_ad_graph_media_stage(path,state)&16)==0); /* key belongs to other ad */
  sg_set_u64(state+0x260,(unsigned long)sg_state(m,0));
  edge(m,1,0); assert(sp_ad_graph_media_match(path,state)==0); /* cycle */
  assert((sp_ad_graph_media_stage(path,state)&4)==0); /* no track reachable */
  /* Filter-v2 gate (selected-ad identity, no graph reachability) still fires. */
  assert((sp_ad_graph_media_stage(path,state)&0x3bu)==0x3bu);
  edge(m,1,-1); assert(sp_ad_graph_media_match(path,state)==0);
  edge(m,1,2); key(m+SG_TRACKS+2*SG_TRACK_SIZE);
  assert(sp_ad_graph_media_match(path,state)==0); /* shared with music */
  assert((sp_ad_graph_media_stage(path,state)&8)==0); /* key also in a track */
  memset(m+SG_TRACKS+2*SG_TRACK_SIZE+0x294,0,20);
  sg_set_u64(state+0x260,(unsigned long)sg_state(m,2));
  assert(sp_ad_graph_media_match(path,state)==0);
  sg_set_u64(state+0x260,(unsigned long)sg_state(m,0)+1);
  assert(sp_ad_graph_media_match(path,state)==0);
  sg_set_u64(state+0x260,(unsigned long)sg_state(m,0));
  sg_set_u64(sg_state(m,0)+SG_TRACK_PTR,0);assert(sp_ad_graph_media_match(path,state)==0);
  assert(sp_ad_graph_media_match("audio/0123",state)==0 && !sp_ad_graph_media_match(NULL,state));
  free(state); puts("ad graph media predicate tests passed");
}
