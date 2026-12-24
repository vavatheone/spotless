/* Logging variant of the combined filter: same stage-based decision as
 * http_ad_graph_media.c, but records stage=XX and reject=1 to a bounded
 * trace before returning the decision to the entry stub. */
#define spotless_ad_media_decide spotless_ad_graph_match_raw
#include "http_ad_graph_media.c"
#undef spotless_ad_media_decide
typedef unsigned long trace_size;
extern int (*spotless_trace_open)(const char *,int,...);
extern long (*spotless_trace_write)(int,const void *,trace_size);
extern int (*spotless_trace_close)(int);
extern long (*spotless_trace_seek)(int,long,int);
extern int *(*spotless_trace_errno)(void);
int spotless_ad_media_decide(const unsigned char *context) {
  if(!context) return 0;
  const char *path=*(const char *const *)(const void *)(context+0x170);
  if(!path) return 0;
  if(*path=='/') ++path;
  if(path[0]!='a'||path[1]!='u'||path[2]!='d'||path[3]!='i'||path[4]!='o'||path[5]!='/') return 0;
  int matched=spotless_ad_graph_match_raw(context);
  unsigned int stage=0;
  {
    sp_word outer=*(const sp_word *)(sp_word)0x5b5140ul;
    if(valid_pointer(outer)) {
      sp_word table=*(const sp_word *)outer;
      if(valid_pointer(table)) {
        sp_word entries=*(const sp_word *)table;
        if(valid_pointer(entries) && *(const unsigned int *)(table+8)==6 &&
           *(const sp_word *)(entries+5*0x28+0x20)==0x4907c0ul) {
          sp_word st=*(const sp_word *)(entries+5*0x28+8);
          if(valid_pointer(st)) stage=sp_ad_graph_media_stage(path,(const unsigned char *)st);
        }
      }
    }
  }
  if(spotless_trace_open && spotless_trace_write && spotless_trace_close &&
     spotless_trace_seek && spotless_trace_errno) {
    int *err=spotless_trace_errno(),saved=err?*err:0;
    int fd=spotless_trace_open("/music_core/spotless-ad-graph-filterlog.log",0x209,0666);
    if(fd>=0) {
      long pos=spotless_trace_seek(fd,0,2);
      if(pos==0) (void)spotless_trace_write(fd,"audio_seen\n",11);
      if(pos>=0 && pos<512) {
        char line[8]={'s','t','a','g','e','=','0','0'};
        const char hexd[]="0123456789abcdef";
        line[6]=hexd[(stage>>4)&15];
        line[7]=hexd[stage&15];
        (void)spotless_trace_write(fd,line,8);
        (void)spotless_trace_write(fd,"\n",1);
        if(matched) (void)spotless_trace_write(fd,"reject=1\n",8);
      }
      (void)spotless_trace_close(fd);
    }
    if(err) *err=saved;
  }
  return matched;
}
