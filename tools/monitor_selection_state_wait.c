/* Read-only selection diagnostics. Records structural state only. */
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
int main(void) {
  FILE *out=fopen("/data/spotless-selection-diag/selection-state-restarted.log","w");
  if(!out) return 1;
  pid_t initial=(pid_t)backend_pid(), pid=-1;
  fputs("Waiting for Spotify to restart. Read-only monitor.\n",out);fflush(out);
  for(unsigned int i=0;i<180;++i) {
    pid=(pid_t)backend_pid();
    if(pid>0 && pid!=initial) break;
    sleep(1);
  }
  if(pid<=0 || pid==initial) {fputs("Restart wait timed out.\n",out);fclose(out);return 1;}
  uint32_t handle=0;
  unsigned char getter[9],skip[8];
  static const unsigned char expected[]={0x48,0x8b,0x05,0xc1,0x6f,0x14,0,0x48,0x85};
  static const unsigned char original[]={0x8b,0x80,0x9c,0,0,0,0xbb,0xec};
  static const unsigned char v16[]={0x8b,0x80,0x9c,0,0,0,0x25,0xf7};
  if(pid<=0 || kernel_dynlib_handle(pid,"eboot2.bin",&handle) ||
     kernel_dynlib_mapbase_addr(pid,handle)!=0x400000 ||
     !read_target(pid,0x46add0,getter,sizeof(getter)) || memcmp(getter,expected,sizeof(expected)) ||
     !read_target(pid,0x46a445,skip,sizeof(skip))) {
    fputs("Pinned process unavailable. No changes made.\n",out);fclose(out);return 1;
  }
  fprintf(out,"pid=%d skip_code=%s\n",(int)pid,!memcmp(skip,original,8)?"original":
          !memcmp(skip,v16,8)?"v16":"unknown");fflush(out);
  char last[256]="";
  unsigned char *copy=malloc(SG_REF_INDEX+8);
  if(!copy) {fclose(out);return 1;}
  for(unsigned int i=0;i<120 && backend_pid()==pid;++i) {
    uint64_t global=0,outer=0,table=0,entries=0,callback=0,state=0,selected=0;
    uint64_t module=0,playback=0;
    uint32_t listeners=0,count=0,index=0; unsigned char ad=0,ready=0;
    int global_ok=read_target(pid,0x5b1d98,&global,8) && global &&
      read_target(pid,global+0xed0,&ready,1) && read_target(pid,global+0xed2,&ad,1);
    int queue_ok=global_ok && read_target(pid,global+0x260,&module,8) && module &&
      read_target(pid,module+0x28,&playback,8) && playback &&
      read_target(pid,playback+0x360,&count,4) && count<=3 &&
      read_target(pid,playback+0x4f4,&index,4) && index<=count;
    int selected_kind=-1,states=-1,tracks=-1;
    if(read_target(pid,0x5b5140,&outer,8) && outer &&
       read_target(pid,outer,&table,8) && table &&
       read_target(pid,table,&entries,8) && entries &&
       read_target(pid,table+8,&listeners,4) && listeners==6 &&
       read_target(pid,entries+5*0x28+0x20,&callback,8) && callback==0x4907c0 &&
       read_target(pid,entries+5*0x28+8,&state,8) && state &&
       read_target(pid,state+0x260,&selected,8) &&
       read_target(pid,state+0x9970,copy,SG_REF_INDEX+8)) {
      unsigned int n=sg_u32(copy+SG_COUNT),t=sg_u32(copy+SG_TRACK_COUNT);
      if(n<=SG_MAX_STATES && t<=SG_MAX_TRACKS) {
        states=(int)n;tracks=(int)t;selected_kind=0;
        uint64_t first=state+0x9970+SG_STATES;
        if(selected>=first && (selected-first)%SG_STATE_SIZE==0 &&
           (selected-first)/SG_STATE_SIZE<n) {
          unsigned char *s=sg_state(copy,(unsigned int)((selected-first)/SG_STATE_SIZE));
          unsigned int ti=sg_u32(s+SG_TRACK_INDEX);
          if(ti<t && sg_u64(s+SG_TRACK_PTR)==state+0x9970+SG_TRACKS+(uint64_t)ti*SG_TRACK_SIZE) {
            unsigned char *track=copy+SG_TRACKS+ti*SG_TRACK_SIZE;
            selected_kind=sg_prefix(track,"spotify:ad:")?2:sg_prefix(track,"spotify:track:")?1:0;
          }
        }
      }
    }
    char line[256];
    snprintf(line,sizeof(line),"ready=%d ad_flag=%d queue_count=%d queue_index=%d states=%d tracks=%d selected_kind=%d",
      global_ok?(int)ready:-1,global_ok?(int)ad:-1,queue_ok?(int)count:-1,
      queue_ok?(int)index:-1,states,tracks,selected_kind);
    if(strcmp(line,last)) {fprintf(out,"sample=%u %s\n",i,line);fflush(out);strcpy(last,line);}
    sleep(1);
  }
  fputs("Sampling ended. No playback requests or process writes.\n",out);
  free(copy);fclose(out);return 0;
}
