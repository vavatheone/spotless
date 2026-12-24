/* Passive observer for the native advance function (0x493f10), called after
 * the original advance runs. Logs selected kind, advance-edge target kind,
 * graph counts, and the caller's flag argument. No state is modified. */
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
static unsigned int kind_at(unsigned char *m,unsigned int count,unsigned long sel) {
  unsigned long first=(unsigned long)(m+SG_STATES);
  if(sel<first || (sel-first)%SG_STATE_SIZE) return 15;
  unsigned long index=(sel-first)/SG_STATE_SIZE;
  if(index>=count) return 15;
  unsigned int k=sg_kind(m,(unsigned int)index);
  return k ? k : 13; /* 13 = structurally unknown */
}
void spotless_advance_observe(const unsigned char *state,unsigned long arg2) {
  if(!spotless_trace_open || !spotless_trace_write || !spotless_trace_close ||
     !spotless_trace_seek || !spotless_trace_errno) return;
  unsigned int selk=15, advk=15, count=0, tracks=0;
  if(state) {
    unsigned char *m=(unsigned char *)(void *)(state+0x9970);
    count=sg_u32(m+SG_COUNT); tracks=sg_u32(m+SG_TRACK_COUNT);
    if(count && count<=SG_MAX_STATES && tracks && tracks<=SG_MAX_TRACKS) {
      unsigned long sel=*(const volatile unsigned long *)(const void *)(state+0x260);
      selk=kind_at(m,count,sel);
      unsigned long first=(unsigned long)(m+SG_STATES);
      if(sel>=first && (sel-first)%SG_STATE_SIZE==0 && (sel-first)/SG_STATE_SIZE<count) {
        unsigned int idx=(unsigned int)((sel-first)/SG_STATE_SIZE);
        unsigned char *slot=sg_state(m,idx);
        unsigned int to=sg_u32(slot+SG_ADVANCE);
        if(to<count && sg_u64(slot+SG_ADVANCE+8)==(unsigned long)sg_state(m,to)) {
          unsigned int k=sg_kind(m,to);
          advk=k ? k : 13;
        } else {
          advk=14; /* edge missing/invalid */
        }
      }
    } else {
      count=15; tracks=15; /* sentinel: unreadable graph */
    }
  }
  char line[24]={'k','=','f','f',' ','a','=','f','f',' ','n','=','f','f',' ',
                 't','=','f','f',' ','f','=','0','\n'};
  hex2(line+2,selk); hex2(line+7,advk);
  hex2(line+12,count>15?15:count); hex2(line+17,tracks>15?15:tracks);
  line[22]="0123456789abcdef"[arg2&15ul];
  int *err=spotless_trace_errno(),saved=err?*err:0;
  int fd=spotless_trace_open("/music_core/spotless-advance-observe.log",0x209,0666);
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
