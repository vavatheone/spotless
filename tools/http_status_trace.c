/* Observes only numeric HTTP status for audio requests. */
typedef unsigned long usize;
extern int (*spotless_trace_open)(const char *,int,...);
extern long (*spotless_trace_write)(int,const void *,usize);
extern int (*spotless_trace_close)(int);
extern long (*spotless_trace_seek)(int,long,int);
extern int *(*spotless_trace_errno)(void);
void spotless_http_status_hit(const unsigned char *context,int result) {
  if(!context || !spotless_trace_open || !spotless_trace_write || !spotless_trace_close ||
     !spotless_trace_seek || !spotless_trace_errno) return;
  const char *path=*(const char *const *)(const void *)(context+0x170);
  if(!path) return;
  if(*path=='/') ++path;
  if(path[0]!='a'||path[1]!='u'||path[2]!='d'||path[3]!='i'||path[4]!='o'||path[5]!='/') return;
  int status=result<0 ? 0 : *(const int *)(const void *)(context+0x190);
  if(status<100||status>599) status=0;
  char line[32]={'a','u','d','i','o',' ','s','t','a','t','u','s','=','0','0','0',
                ' ','p','a','r','s','e','=','o','k',' ',' ',' ',' ',' ',' ','\n'};
  line[13]=(char)('0'+status/100);line[14]=(char)('0'+status/10%10);line[15]=(char)('0'+status%10);
  if(result<0) {line[23]='e';line[24]='r';}
  int *err=spotless_trace_errno(), saved=err ? *err : 0;
  int fd=spotless_trace_open("/music_core/spotless-http-status.log",0x201,0666);
  if(fd>=0) {
    long off=spotless_trace_seek(fd,0,2);
    if(off>=0 && off<4096) (void)spotless_trace_write(fd,line,sizeof(line));
    (void)spotless_trace_close(fd);
  }
  if(err) *err=saved;
}
