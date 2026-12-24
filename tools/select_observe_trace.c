/* Passive observer at apply-selection (0x496c00), called with the original
 * arguments before the original runs: rdi=state, rsi=target state ptr.
 * Logs target kind, previously-selected kind, whether a track is reachable
 * from the target via advance edges, and the state count. Kinds use
 * sg_kind encoding: 1=track, 2=ad, 13=structurally unknown, 14=no track
 * reachable, 15=invalid/unavailable. No state is modified. */
#include "state_graph_filter.h"
typedef unsigned long usize;
extern int (*spotless_trace_open)(const char *,int,...);
extern long (*spotless_trace_write)(int,const void *,usize);
extern int (*spotless_trace_close)(int);
extern long (*spotless_trace_seek)(int,long,int);
extern int *(*spotless_trace_errno)(void);
static void hex2(char *out,unsigned int v) {
  out[0]="0123456789abcdef"[(v>>4)&15u];
  out[1]="0123456789abcdef"[v&15u];
}
static unsigned int kind_of(unsigned char *m,unsigned int count,unsigned long ptr) {
  unsigned long first=(unsigned long)(m+SG_STATES);
  if(!ptr || ptr<first || (ptr-first)%SG_STATE_SIZE) return 15;
  unsigned long index=(ptr-first)/SG_STATE_SIZE;
  if(index>=count) return 15;
  unsigned int k=sg_kind(m,(unsigned int)index);
  return k ? k : 13;
}
void spotless_select_observe(const unsigned char *state,unsigned long target,unsigned long flag) {
  (void)flag;
  if(!spotless_trace_open || !spotless_trace_write || !spotless_trace_close ||
     !spotless_trace_seek || !spotless_trace_errno) return;
  unsigned int tk=15, sk=15, rk=15, xk=15, yk=15, n=15;
  if(state) {
    unsigned char *m=(unsigned char *)(void *)(state+0x9970);
    unsigned int count=sg_u32(m+SG_COUNT), tracks=sg_u32(m+SG_TRACK_COUNT);
    if(count && count<=SG_MAX_STATES && tracks && tracks<=SG_MAX_TRACKS) {
      n=count;
      tk=kind_of(m,count,target);
      sk=kind_of(m,count,*(const volatile unsigned long *)(const void *)(state+0x260));
      unsigned long first=(unsigned long)(m+SG_STATES);
      if(target>=first && (target-first)%SG_STATE_SIZE==0 && (target-first)/SG_STATE_SIZE<count) {
        unsigned int start=(unsigned int)((target-first)/SG_STATE_SIZE);
        static const unsigned int offs[3]={SG_ADVANCE,SG_NEXT,0x40u};
        unsigned int *res[3]={&rk,&xk,&yk};
        for(unsigned int e=0;e<3;++e) {
          unsigned long seen=0; unsigned int cur=start; unsigned int found=14;
          for(unsigned int step=0;step<count;++step) {
            if(cur==count || (seen&(1ul<<cur))) { found=14; break; }
            seen|=1ul<<cur;
            int k=sg_kind(m,cur);
            if(k==1) { found=1; break; }
            if(k!=2) { found=14; break; }
            unsigned int nxt=0;
            if(!sg_edge(m,count,cur,offs[e],&nxt)) { found=14; break; }
            cur=nxt;
          }
          *res[e]=found;
        }
      }
    }
  }
  char line[30]={'t','=','f','f',' ','s','=','f','f',' ','r','=','f','f',' ',
                 'x','=','f','f',' ','y','=','f','f',' ','n','=','f','f','\n'};
  hex2(line+2,tk); hex2(line+7,sk); hex2(line+12,rk);
  hex2(line+17,xk); hex2(line+22,yk); hex2(line+27,n>15?15:n);
  int *err=spotless_trace_errno(),saved=err?*err:0;
  int fd=spotless_trace_open("/music_core/spotless-select-observe.log",0x209,0666);
  if(fd>=0) {
    long pos=spotless_trace_seek(fd,0,2);
    if(pos==0) (void)spotless_trace_write(fd,"audio_seen\n",11);
    if(pos>=0 && pos<4096) {
      (void)spotless_trace_write(fd,"hit\n",4);
      (void)spotless_trace_write(fd,line,sizeof(line));
    }
    (void)spotless_trace_close(fd);
  }
  if(err) *err=saved;
}
