/* Observes the resolver result without changing the graph or requesting playback. */
#include "state_graph_filter.h"
typedef unsigned long usize;
extern int (*spotless_trace_open)(const char *,int,...);
extern long (*spotless_trace_write)(int,const void *,usize);
extern int (*spotless_trace_close)(int);
extern long (*spotless_trace_seek)(int,long,int);
extern int *(*spotless_trace_errno)(void);
static void hex(char *out,unsigned int v) {
  for(unsigned int i=0;i<8;++i) out[i]="0123456789abcdef"[(v>>((7-i)*4))&15u];
}
void spotless_graph_observe(const unsigned char *m,unsigned long caller) {
  if(!spotless_trace_open || !spotless_trace_write || !spotless_trace_close ||
     !spotless_trace_seek || !spotless_trace_errno) return;
  { /* Heartbeat: record any entry, before validity checks on m. */
    int *err=spotless_trace_errno(),saved=err?*err:0;
    int fd=spotless_trace_open("/music_core/spotless-graph-observe.log",0x209,0666);
    if(fd>=0) {
      long pos=spotless_trace_seek(fd,0,2);
      if(pos==0) (void)spotless_trace_write(fd,"audio_seen\n",11);
      if(pos>=0 && pos<4096) (void)spotless_trace_write(fd,"hit\n",4);
      (void)spotless_trace_close(fd);
    }
    if(err) *err=saved;
  }
  if(!m) return;
  unsigned int count=sg_u32(m+SG_COUNT), tracks=sg_u32(m+SG_TRACK_COUNT), ads=0;
  /* Log every invocation with a readable graph, including ads=0, so silence
   * means the resolver was never called rather than merely ad-free. */
  if(!count || count>SG_MAX_STATES || !tracks || tracks>SG_MAX_TRACKS) return;
  for(unsigned int i=0;i<count;++i) if(sg_kind((unsigned char *)(void *)m,i)==2) ++ads;
  char line[50]={'s','=', '0',' ','r','e','f','=', '0','0','0','0','0','0','0','0',
    ' ','n','=','0','0','0','0','0','0','0','0',' ','a','=','0','0','0','0','0','0','0','0',
    ' ','t','=','0','0','0','0','0','0','0','0','\n'};
  line[2]=caller==0x4923eb ? '1' : caller==0x4924fd ? '2' : '0';
  hex(line+8,sg_u32(m+SG_REF_INDEX)); hex(line+19,count); hex(line+30,ads); hex(line+41,tracks);
  int *err=spotless_trace_errno(),saved=err?*err:0;
  int fd=spotless_trace_open("/music_core/spotless-graph-observe.log",0x209,0666);
  if(fd>=0) {
    long pos=spotless_trace_seek(fd,0,2);
    if(pos>=0 && pos<4096) (void)spotless_trace_write(fd,line,sizeof(line));
    (void)spotless_trace_close(fd);
  }
  if(err) *err=saved;
}
