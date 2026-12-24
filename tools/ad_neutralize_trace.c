/* Ad neutraliser at apply-selection (0x496c00). Called with the original
 * arguments before the original runs: rdi=state, rsi=target state ptr.
 * If the target is an identified ad (spotify:ad: track entry), its stored
 * duration fields (track+0x2b0, track+0x2b4, milliseconds) are set to
 * SPOTLESS_AD_DURATION_MS so the core's own end-of-track logic advances.
 * No selection, edge, graph-shape or request fields are changed. The edit
 * lives in the current graph window and disappears with the next rebuild.
 * One bounded log line per ad selection records the previous values. */
#include "state_graph_filter.h"
typedef unsigned long usize;
extern int (*spotless_trace_open)(const char *,int,...);
extern long (*spotless_trace_write)(int,const void *,usize);
extern int (*spotless_trace_close)(int);
extern long (*spotless_trace_seek)(int,long,int);
extern int *(*spotless_trace_errno)(void);
#ifndef SPOTLESS_AD_DURATION_MS
#define SPOTLESS_AD_DURATION_MS 1000u
#endif
static void hex8(char *out,unsigned int v) {
  for(unsigned int i=0;i<8;++i)
    out[i]="0123456789abcdef"[(v>>((7-i)*4))&15u];
}
void spotless_select_observe(const unsigned char *state,unsigned long target,unsigned long flag) {
  (void)flag;
  if(!state) return;
  unsigned char *m=(unsigned char *)(void *)(state+0x9970);
  unsigned int count=sg_u32(m+SG_COUNT), tracks=sg_u32(m+SG_TRACK_COUNT);
  if(!count || count>SG_MAX_STATES || !tracks || tracks>SG_MAX_TRACKS) return;
  unsigned long first=(unsigned long)(m+SG_STATES);
  if(target<first || (target-first)%SG_STATE_SIZE) return;
  unsigned long index=(target-first)/SG_STATE_SIZE;
  if(index>=count || sg_kind(m,(unsigned int)index)!=2) return;
  unsigned char *slot=sg_state(m,(unsigned int)index);
  unsigned int track_index=sg_u32(slot+SG_TRACK_INDEX);
  if(track_index>=tracks) return;
  unsigned char *track=m+SG_TRACKS+(unsigned long)track_index*SG_TRACK_SIZE;
  if(sg_u64(slot+SG_TRACK_PTR)!=(unsigned long)track) return;
  unsigned int before0=sg_u32(track+0x2b0), before1=sg_u32(track+0x2b4);
  sg_set_u32(track+0x2b0,SPOTLESS_AD_DURATION_MS);
  sg_set_u32(track+0x2b4,SPOTLESS_AD_DURATION_MS);
  if(!spotless_trace_open || !spotless_trace_write || !spotless_trace_close ||
     !spotless_trace_seek || !spotless_trace_errno) return;
  char line[25]={'a','d',' ','a','=','0','0','0','0','0','0','0','0',
                 ' ','b','=','0','0','0','0','0','0','0','0','\n'};
  hex8(line+5,before0); hex8(line+16,before1);
  int *err=spotless_trace_errno(),saved=err?*err:0;
  int fd=spotless_trace_open("/music_core/spotless-ad-neutralize.log",0x209,0666);
  if(fd>=0) {
    long pos=spotless_trace_seek(fd,0,2);
    if(pos>=0 && pos<2048) (void)spotless_trace_write(fd,line,sizeof(line));
    (void)spotless_trace_close(fd);
  }
  if(err) *err=saved;
}
