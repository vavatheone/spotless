#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Trace slots stay unresolved on host: logging must be skipped safely. */
int (*spotless_trace_open)(const char *,int,...);
long (*spotless_trace_write)(int,const void *,unsigned long);
int (*spotless_trace_close)(int);
long (*spotless_trace_seek)(int,long,int);
int *(*spotless_trace_errno)(void);
#include "http_ad_replace.c"
static unsigned char *state,*m;
static const char *music="0123456789abcdef0123456789abcdef01234567";
static const char *adkey="fedcba9876543210fedcba9876543210fedcba98";
static void setkey(unsigned char *track,const char *s) {
  for(unsigned int i=0;i<20;++i) track[0x294+i]=(unsigned char)((sp_hex(s[2*i])<<4)|sp_hex(s[2*i+1]));
}
static void select(unsigned int i) { sg_set_u64(state+0x260,(unsigned long)sg_state(m,i)); }
int main(void) {
  state=calloc(1,0x14000); assert(state); m=state+0x9970;
  sg_set_u32(m+SG_COUNT,2); sg_set_u32(m+SG_TRACK_COUNT,2);
  strcpy((char *)(m+SG_TRACKS),"spotify:track:example");
  strcpy((char *)(m+SG_TRACKS+SG_TRACK_SIZE),"spotify:ad:example");
  setkey(m+SG_TRACKS,music); setkey(m+SG_TRACKS+SG_TRACK_SIZE,adkey);
  for(unsigned int i=0;i<2;++i) {
    unsigned char *slot=sg_state(m,i);
    sg_set_u32(slot+SG_TRACK_INDEX,i);
    sg_set_u64(slot+SG_TRACK_PTR,(unsigned long)(m+SG_TRACKS+(unsigned long)i*SG_TRACK_SIZE));
  }
  char buf[96];
  /* 1. Advertisement requested before any music was seen: left untouched. */
  select(1); strcpy(buf,"/audio/fedcba9876543210fedcba9876543210fedcba98?x=1");
  assert(sp_ad_replace_step(buf+1,state)==0);
  assert(!strcmp(buf,"/audio/fedcba9876543210fedcba9876543210fedcba98?x=1"));
  /* 2. Malformed or non-audio request: untouched. */
  strcpy(buf,"audio/fedcba9876543210fedcba9876543210fedcba9");
  assert(sp_ad_replace_step(buf,state)==0);
  /* 3. Music request for the selected track is remembered, not modified. */
  select(0); strcpy(buf,"/audio/0123456789abcdef0123456789abcdef01234567");
  assert(sp_ad_replace_step(buf+1,state)==1);
  assert(!strcmp(buf,"/audio/0123456789abcdef0123456789abcdef01234567"));
  /* 4. Advertisement request is rewritten to the remembered music id, and
   *    everything around the 40 characters is preserved. */
  select(1); strcpy(buf,"/audio/FEDCBA9876543210FEDCBA9876543210FEDCBA98?v=2");
  assert(sp_ad_replace_step(buf+1,state)==2);
  assert(!strcmp(buf,"/audio/0123456789abcdef0123456789abcdef01234567?v=2"));
  /* 5. The remembered id itself is never disturbed by later ad requests. */
  strcpy(buf,"/audio/fedcba9876543210fedcba9876543210fedcba98");
  assert(sp_ad_replace_step(buf+1,state)==2);
  assert(!strcmp(buf,"/audio/0123456789abcdef0123456789abcdef01234567"));
  /* 6. A key shared by music and an advertisement is music: not rewritten. */
  setkey(m+SG_TRACKS+SG_TRACK_SIZE,music);
  strcpy(buf,"/audio/0123456789abcdef0123456789abcdef01234567");
  assert(sp_ad_replace_step(buf+1,state)==0);
  /* 8. Ad selected whose entry has no key recorded (zeroed placeholder) and
   *    the request key is in no song entry: rewritten to the saved music id. */
  memset(m+SG_TRACKS+SG_TRACK_SIZE+0x294,0,20);
  select(1); strcpy(buf,"/audio/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
  assert(sp_ad_replace_step(buf+1,state)==2);
  assert(!strcmp(buf,"/audio/0123456789abcdef0123456789abcdef01234567"));
  /* 9. Ad selected, request key belongs to a song entry (prefetch of the
   *    next song while an ad plays): left untouched. */
  strcpy(buf,"/audio/0123456789abcdef0123456789abcdef01234567");
  assert(sp_ad_replace_step(buf+1,state)==0);
  assert(!strcmp(buf,"/audio/0123456789abcdef0123456789abcdef01234567"));
  /* 7. Null arguments are safe. */
  assert(sp_ad_replace_step(NULL,state)==0 && sp_ad_replace_step(buf,NULL)==0);
  assert(spotless_ad_media_decide(NULL)==0);
  free(state);
  puts("ad audio replacement tests passed");
  return 0;
}
