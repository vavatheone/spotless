/* Bounded, read-only graph topology sampler. Never records IDs or requests playback. */
#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/param.h>
#include <sys/proc.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/user.h>
#include <ps5/kernel.h>
#include <ps5/mdbg.h>
#include <unistd.h>
#include "backend.h"
#include "state_graph_filter.h"
static int read_target(pid_t pid,uint64_t addr,void *out,size_t size) {
  return addr && mdbg_copyout(pid,(intptr_t)addr,out,size)==0;
}
static int edge_index(const unsigned char *copy,uint64_t remote,unsigned int count,
                      unsigned int from,unsigned int offset) {
  const unsigned char *edge=copy+SG_STATES+(size_t)from*SG_STATE_SIZE+offset;
  unsigned int index=sg_u32(edge);
  return index<count && sg_u64(edge+8)==remote+SG_STATES+(uint64_t)index*SG_STATE_SIZE ? (int)index : -1;
}
int main(void) {
  FILE *out=fopen("/data/spotless-adskip-v22/graph-topology.log","w");
  if(!out) return 1;
  pid_t pid=(pid_t)backend_pid(); uint32_t handle=0;
  uint64_t outer=0,table=0,entries=0,callback=0,state=0;
  uint32_t listeners=0;
  if(pid<=0 || kernel_dynlib_handle(pid,"eboot2.bin",&handle) ||
     kernel_dynlib_mapbase_addr(pid,handle)!=0x400000 ||
     !read_target(pid,0x5b5140,&outer,8) || !read_target(pid,outer,&table,8) ||
     !read_target(pid,table,&entries,8) || !read_target(pid,table+8,&listeners,4) || listeners!=6 ||
     !read_target(pid,entries+5*0x28+0x20,&callback,8) || callback!=0x4907c0 ||
     !read_target(pid,entries+5*0x28+8,&state,8) || !state) {
    fputs("Pinned graph unavailable. No changes made.\n",out);fclose(out);return 1;
  }
  size_t size=SG_REF_INDEX+8; unsigned char *copy=malloc(size);
  if(!copy) {fclose(out);return 1;}
  uint64_t remote=state+0x9970;
  fputs("Waiting up to 180 seconds for a selected ad. Read-only.\n",out);fflush(out);
  for(unsigned int sample=0;sample<180 && backend_pid()==pid;++sample) {
    uint64_t selected=0,again=0;
    if(read_target(pid,state+0x260,&selected,8) && read_target(pid,remote,copy,size) &&
       read_target(pid,state+0x260,&again,8) && selected==again) {
      unsigned int count=sg_u32(copy+SG_COUNT), tracks=sg_u32(copy+SG_TRACK_COUNT);
      if(count<=SG_MAX_STATES && tracks<=SG_MAX_TRACKS && selected>=remote+SG_STATES &&
         (selected-remote-SG_STATES)%SG_STATE_SIZE==0) {
        uint64_t index=(selected-remote-SG_STATES)/SG_STATE_SIZE;
        if(index<count) {
          int kinds[SG_MAX_STATES]={0};
          for(unsigned int i=0;i<count;++i) {
            unsigned char *s=sg_state(copy,i); unsigned int t=sg_u32(s+SG_TRACK_INDEX);
            if(t<tracks && sg_u64(s+SG_TRACK_PTR)==remote+SG_TRACKS+(uint64_t)t*SG_TRACK_SIZE) {
              unsigned char *track=copy+SG_TRACKS+(size_t)t*SG_TRACK_SIZE;
              kinds[i]=sg_prefix(track,"spotify:ad:")?2:sg_prefix(track,"spotify:track:")?1:0;
            }
          }
          if(kinds[index]==2) {
            fprintf(out,"sample=%u states=%u tracks=%u selected=%" PRIu64 " incoming_ref=%d\n",
                    sample,count,tracks,index,(int32_t)sg_u32(copy+SG_REF_INDEX));
            for(unsigned int i=0;i<count;++i) {
              fprintf(out,"state=%u kind=%s",i,kinds[i]==2?"ad":kinds[i]==1?"track":"unknown");
              for(unsigned int off=SG_NEXT;off<=SG_ADVANCE;off+=0x10)
                fprintf(out," edge_%02x=%d",off,edge_index(copy,remote,count,i,off));
              fputc('\n',out);
            }
            fputs("Snapshot complete. No process writes or playback requests.\n",out);
            free(copy);fclose(out);return 0;
          }
        }
      }
    }
    sleep(1);
  }
  fputs("No selected ad captured. No changes made.\n",out);free(copy);fclose(out);return 0;
}
