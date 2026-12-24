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
static char digit(unsigned int v) { return "0123456789abcdef"[v & 15u]; }
static int hexval(unsigned char c) {
  if(c>='0'&&c<='9') return c-'0';
  if(c>='a'&&c<='f') return c-'a'+10;
  if(c>='A'&&c<='F') return c-'A'+10;
  return -1;
}
static uint64_t add(uint64_t h, unsigned char c) { return (h ^ c)*UINT64_C(1099511628211); }
static uint64_t binary_hash(const unsigned char *p) {
  uint64_t h=UINT64_C(14695981039346656037);
  for(unsigned int i=0;i<20;++i) {
    h=add(h,(unsigned char)digit(p[i]>>4));
    h=add(h,(unsigned char)digit(p[i]));
  }
  return h;
}
static uint64_t ascii_hash(const unsigned char *p) {
  uint64_t h=UINT64_C(14695981039346656037);
  for(unsigned int i=0;i<40;++i) {
    int v=hexval(p[i]); if(v<0) return 0;
    h=add(h,(unsigned char)digit((unsigned int)v));
  }
  return h;
}
static int matches(uint64_t h, const uint64_t *keys, size_t n) {
  if(!h) return 0;
  for(size_t i=0;i<n;++i) if(h==keys[i]) return 1;
  return 0;
}
static size_t read_keys(uint64_t keys[64]) {
  FILE *in=fopen("/mnt/sandbox/NPXS40201_000/music_core/spotless-http-fingerprint.log","r");
  if(!in) return 0;
  size_t n=0; char line[32];
  while(n<64 && fgets(line,sizeof(line),in)) {
    uint64_t k=0;
    if(strlen(line)==17 && line[16]=='\n' && sscanf(line,"%16" SCNx64,&k)==1 && k)
      keys[n++]=k;
  }
  fclose(in); return n;
}
int main(void) {
  FILE *out=fopen("/data/spotless-http-fingerprint/correlation-layout.log","w");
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
  uint64_t remote=state+0x9970; int last_keys=-1,last_ad=-1,last_track=-1,last_sel=-1;
  for(unsigned int sample=0;sample<120;++sample) {
    uint64_t keys[64],selected=0; size_t n=read_keys(keys);
    int ads=0,tracks=0,selected_match=0;
    if(!read_target(pid,remote,copy,SG_REF_INDEX+8) ||
       !read_target(pid,state+0x260,&selected,sizeof(selected))) break;
    unsigned int count=sg_u32(copy+SG_COUNT),total=sg_u32(copy+SG_TRACK_COUNT);
    if(count>SG_MAX_STATES || total>SG_MAX_TRACKS) break;
    int selected_track=-1;
    if(selected>=remote+SG_STATES && (selected-remote-SG_STATES)%SG_STATE_SIZE==0) {
      uint64_t idx=(selected-remote-SG_STATES)/SG_STATE_SIZE;
      if(idx<count) {
        unsigned char *slot=sg_state(copy,(unsigned int)idx);
        unsigned int t=sg_u32(slot+SG_TRACK_INDEX);
        if(t<total && sg_u64(slot+SG_TRACK_PTR)==remote+SG_TRACKS+(uint64_t)t*SG_TRACK_SIZE)
          selected_track=(int)t;
      }
    }
    for(unsigned int t=0;n && t<total;++t) {
      unsigned char *track=copy+SG_TRACKS+(size_t)t*SG_TRACK_SIZE;
      int kind=sg_prefix(track,"spotify:ad:") ? 2 : sg_prefix(track,"spotify:track:") ? 1 : 0;
      if(!kind) continue;
      int found=0;
      for(size_t j=0;!found && j+20<=SG_TRACK_SIZE;++j) {
        found=matches(binary_hash(track+j),keys,n);
        int encoding=1;
        if(!found && j+40<=SG_TRACK_SIZE) { found=matches(ascii_hash(track+j),keys,n); encoding=2; }
        if(found) {
          fprintf(out,"sample=%u kind=%d track_offset=0x%zx encoding=%s\n",
                  sample,kind,j,encoding==1?"binary":"hex");
          fflush(out);
        }
      }
      if(found) { if(kind==2) ++ads; else ++tracks; if((int)t==selected_track) selected_match=kind; }
    }
    if((int)n!=last_keys || ads!=last_ad || tracks!=last_track || selected_match!=last_sel) {
      fprintf(out,"sample=%u keys=%zu states=%u tracks=%u ad_matches=%d track_matches=%d selected_match=%d\n",
              sample,n,count,total,ads,tracks,selected_match);fflush(out);
      last_keys=(int)n;last_ad=ads;last_track=tracks;last_sel=selected_match;
    }
    if(ads && selected_match==2) break;
    sleep(1);
  }
  fputs("Sampling ended. No process writes or playback requests.\n",out);
  free(copy);fclose(out);return 0;
}
