/* Read-only correlation of bounded audio-key fingerprints with pinned local
 * metadata. Outputs counts only, and never starts playback or logs IDs. */
#include <errno.h>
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
#include <unistd.h>
#include <ps5/kernel.h>
#include <ps5/mdbg.h>
#include "backend.h"
#include "state_graph_filter.h"
static int read_target(pid_t pid, uint64_t address, void *out, size_t size) {
  return mdbg_copyout(pid,(intptr_t)address,out,size)==0;
}
int main(void) {
  FILE *out=fopen("/data/spotless-ad-media-preflight.log","w");
  if(!out) return 1;
  pid_t pid=(pid_t)backend_pid(); uint32_t handle=0,listeners=0;
  uint64_t outer=0,table=0,entries=0,callback=0,state=0;
  unsigned char *copy=malloc(SG_REF_INDEX+8);
  if(!copy || pid<=0 || kernel_dynlib_handle(pid,"eboot2.bin",&handle) ||
     (uint64_t)kernel_dynlib_mapbase_addr(pid,handle)!=UINT64_C(0x400000) ||
     !read_target(pid,UINT64_C(0x5b5140),&outer,sizeof(outer)) || !outer ||
     !read_target(pid,outer,&table,sizeof(table)) || !table ||
     !read_target(pid,table,&entries,sizeof(entries)) || !entries ||
     !read_target(pid,table+8,&listeners,sizeof(listeners)) || listeners!=6 ||
     !read_target(pid,entries+5*0x28+0x20,&callback,sizeof(callback)) || callback!=UINT64_C(0x4907c0) ||
     !read_target(pid,entries+5*0x28+8,&state,sizeof(state)) || !state) {
    fputs("Pinned state unavailable. No changes made.\n",out);
    free(copy);fclose(out);return 1;
  }
  int aligned=!(outer&7) && !(table&7) && !(entries&7) && !(state&7) &&
    outer>=0x10000 && outer<0x800000000000ul && table>=0x10000 && table<0x800000000000ul &&
    entries>=0x10000 && entries<0x800000000000ul && state>=0x10000 && state<0x800000000000ul;
  unsigned int total=0;
  if(!read_target(pid,state+0xd5a4,&total,sizeof(total)) || total>12) {
    fputs("Invalid track count. No changes made.\n",out);free(copy);fclose(out);return 1;
  }
  unsigned int ads=0,tracks=0;
  for(unsigned int i=0;i<total;++i) {
    unsigned char track[0x500];
    if(!read_target(pid,state+0x99a4+(uint64_t)i*0x500,track,sizeof(track))) continue;
    if(sg_prefix(track,"spotify:ad:")) ++ads;
    else if(sg_prefix(track,"spotify:track:")) ++tracks;
  }
  fprintf(out,"pointer_checks=%d tracks=%u ad_entries=%u song_entries=%u callback_valid=1\n",
          aligned,total,ads,tracks);
  free(copy);fclose(out);return aligned ? 0 : 1;
}
