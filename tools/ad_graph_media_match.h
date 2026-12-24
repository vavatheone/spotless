#ifndef SPOTLESS_AD_GRAPH_MEDIA_MATCH_H
#define SPOTLESS_AD_GRAPH_MEDIA_MATCH_H
#include "ad_media_match.h"
#include "state_graph_filter.h"

/* Diagnostic stage mask mirroring sp_ad_graph_media_match below. Bits are
 * computed independently so one failure does not hide the rest:
 * 1=audio path, 2=selected is ad, 4=advance edge reaches a track,
 * 8=key in an ad entry only, 16=key matches selected entry, 32=selection
 * unchanged, 64=selected index valid, 128=selected is a track.
 * Passive observers log this; the predicate itself is unchanged. */
static inline unsigned int sp_ad_graph_media_stage(const char *path,const unsigned char *state) {
  unsigned int mask=0;
  if(!path || !state) return 0;
  const char *key=path;
  if(*key=='/') ++key;
  if(key[0]!='a'||key[1]!='u'||key[2]!='d'||key[3]!='i'||key[4]!='o'||key[5]!='/') return 0;
  mask|=1;
  key+=6;
  for(unsigned int i=0;i<20;++i) {
    if(sp_hex(key[2*i])<0 || sp_hex(key[2*i+1])<0) return mask;
  }
  const unsigned char *m=state+0x9970;
  unsigned int count=sg_u32(m+SG_COUNT), tracks=sg_u32(m+SG_TRACK_COUNT);
  if(!count || count>SG_MAX_STATES || !tracks || tracks>SG_MAX_TRACKS) return mask;
  if(sp_ad_media_match(path,state)) mask|=8;
  unsigned long selected=*(const volatile unsigned long *)(const void *)(state+0x260);
  unsigned long first=(unsigned long)(m+SG_STATES);
  if(selected<first || (selected-first)%SG_STATE_SIZE) return mask;
  unsigned long index=(selected-first)/SG_STATE_SIZE;
  if(index>=count) return mask;
  mask|=64;
  int kind=sg_kind((unsigned char *)(void *)m,(unsigned int)index);
  if(kind==2) {
    unsigned int target=0;
    mask|=2;
    if(sg_after_ads((unsigned char *)(void *)m,count,(unsigned int)index,count,&target)) mask|=4;
  } else if(kind==1) {
    mask|=128;
  }
  const unsigned char *slot=sg_state((unsigned char *)(void *)m,(unsigned int)index);
  unsigned int track_index=sg_u32(slot+SG_TRACK_INDEX);
  if(track_index<tracks) {
    const unsigned char *track=m+SG_TRACKS+(unsigned long)track_index*SG_TRACK_SIZE;
    unsigned int key_ok=1;
    for(unsigned int i=0;i<20;++i) {
      int a=sp_hex(key[2*i]); if(a<0) {key_ok=0;break;}
      int b=sp_hex(key[2*i+1]); if(b<0 || track[0x294+i]!=(unsigned char)((a<<4)|b)) {key_ok=0;break;}
    }
    if(key_ok) mask|=16;
  }
  if(selected==*(const volatile unsigned long *)(const void *)(state+0x260)) mask|=32;
  return mask;
}

/* Snapshot-only predicate. A match does not establish that rejecting the
 * request is safe or that Spotify will advance. No graph fields are written. */
static inline int sp_ad_graph_media_match(const char *path,const unsigned char *state) {
  if(!path || !state) return 0;
  const char *key=path;
  if(*key=='/') ++key;
  if(key[0]!='a'||key[1]!='u'||key[2]!='d'||key[3]!='i'||key[4]!='o'||key[5]!='/') return 0;
  key+=6;
  const unsigned char *m=state+0x9970;
  unsigned int count=sg_u32(m+SG_COUNT), tracks=sg_u32(m+SG_TRACK_COUNT);
  if(!count || count>SG_MAX_STATES || !tracks || tracks>SG_MAX_TRACKS) return 0;
  unsigned long selected=*(const volatile unsigned long *)(const void *)(state+0x260);
  unsigned long first=(unsigned long)(m+SG_STATES);
  if(selected<first || (selected-first)%SG_STATE_SIZE) return 0;
  unsigned long index=(selected-first)/SG_STATE_SIZE;
  if(index>=count || sg_kind((unsigned char *)(void *)m,(unsigned int)index)!=2) return 0;
  unsigned int target=0;
  if(!sg_after_ads((unsigned char *)(void *)m,count,(unsigned int)index,count,&target)) return 0;
  if(!sp_ad_media_match(path,state)) return 0;
  const unsigned char *slot=sg_state((unsigned char *)(void *)m,(unsigned int)index);
  unsigned int track_index=sg_u32(slot+SG_TRACK_INDEX);
  if(track_index>=tracks) return 0;
  const unsigned char *track=m+SG_TRACKS+(unsigned long)track_index*SG_TRACK_SIZE;
  for(unsigned int i=0;i<20;++i) {
    int a=sp_hex(key[2*i]); if(a<0) return 0;
    int b=sp_hex(key[2*i+1]); if(b<0 || track[0x294+i]!=(unsigned char)((a<<4)|b)) return 0;
  }
  /* A changing selection invalidates the snapshot. */
  return selected==*(const volatile unsigned long *)(const void *)(state+0x260);
}
#endif
