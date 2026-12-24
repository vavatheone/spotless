/* Records only native result codes. */
typedef unsigned long usize;
extern int (*spotless_trace_open)(const char *,int,...);
extern long (*spotless_trace_write)(int,const void *,usize);
extern int (*spotless_trace_close)(int);
extern long (*spotless_trace_seek)(int,long,int);
extern int *(*spotless_trace_errno)(void);
void spotless_http_result_hit(const unsigned char *context,unsigned int result) {
  (void)context;
  if(!spotless_trace_open || !spotless_trace_write || !spotless_trace_close ||
     !spotless_trace_seek || !spotless_trace_errno) return;
  char record[17]={'r','e','s','u','l','t','=','0','x','0','0','0','0','0','0','0','0'};
  for(unsigned int i=0;i<8;++i) record[9+i]="0123456789abcdef"[(result>>((7-i)*4))&15u];
  char output[18]; for(unsigned int i=0;i<17;++i) output[i]=record[i]; output[17]='\n';
  int *err=spotless_trace_errno(),saved=err?*err:0;
  int fd=spotless_trace_open("/music_core/spotless-http-result-entry.log",0x201,0666);
  if(fd>=0) {
    long off=spotless_trace_seek(fd,0,2);
    if(off>=0 && off<4608 && (result!=0 || off==0)) (void)spotless_trace_write(fd,output,sizeof(output));
    (void)spotless_trace_close(fd);
  }
  if(err) *err=saved;
}
