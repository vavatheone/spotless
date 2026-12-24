/* Passive formatter classifier. Logs one category digit per request
 * (1=Eevee ad-related, 2=audio file, 3=other) using the same bounded
 * trace slots as the graph observer. Always passes requests through. */
#include "http_path_category.h"
typedef unsigned long trace_size;
extern int (*spotless_trace_open)(const char *,int,...);
extern long (*spotless_trace_write)(int,const void *,trace_size);
extern int (*spotless_trace_close)(int);
extern long (*spotless_trace_seek)(int,long,int);
extern int *(*spotless_trace_errno)(void);
int spotless_ad_media_decide(const unsigned char *context) {
  if(!context || !spotless_trace_open || !spotless_trace_write || !spotless_trace_close ||
     !spotless_trace_seek || !spotless_trace_errno) return 0;
  const char *host=(const char *)(context+0xd8);
  const char *path=*(const char *const *)(const void *)(context+0x170);
  int cat=sp_http_path_category(host,path);
  int *err=spotless_trace_errno(),saved=err?*err:0;
  int fd=spotless_trace_open("/music_core/spotless-ad-graph-observe.log",0x209,0666);
  if(fd>=0) {
    long pos=spotless_trace_seek(fd,0,2);
    if(pos==0) (void)spotless_trace_write(fd,"audio_seen\n",11);
    if(pos>=0 && pos<512) {
      char line[6]={'c','a','t','=','0','\n'};
      line[4]=(char)('0'+cat);
      (void)spotless_trace_write(fd,line,6);
    }
    (void)spotless_trace_close(fd);
  }
  if(err) *err=saved;
  return 0;
}
