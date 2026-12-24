/* Records only a non-reversible diagnostic fingerprint of an audio URL's
 * 40-hex file key. No URL, headers, credentials, or media bytes are logged. */
typedef unsigned long usize;
extern int (*spotless_trace_open)(const char *, int, ...);
extern long (*spotless_trace_write)(int,const void *,usize);
extern int (*spotless_trace_close)(int);
extern long (*spotless_trace_seek)(int,long,int);
extern int *(*spotless_trace_errno)(void);
static int hexval(char c) {
  if (c>='0' && c<='9') return c-'0';
  if (c>='a' && c<='f') return c-'a'+10;
  if (c>='A' && c<='F') return c-'A'+10;
  return -1;
}
static char digit(unsigned int v) { return "0123456789abcdef"[v & 15u]; }
unsigned long spotless_fingerprint_hex(const char *s) {
  unsigned long h=14695981039346656037ul;
  for (int i=0;i<40;++i) {
    int v=hexval(s[i]); if (v<0) return 0;
    h=(h^(unsigned char)digit((unsigned int)v))*1099511628211ul;
  }
  return h;
}
void spotless_http_fingerprint_hit(const unsigned char *context) {
  if (!context || !spotless_trace_open || !spotless_trace_write ||
      !spotless_trace_close || !spotless_trace_seek || !spotless_trace_errno) return;
  const char *path=*(const char *const *)(context+0x170);
  if (!path) return;
  if (*path=='/') ++path;
  if (path[0]!='a' || path[1]!='u' || path[2]!='d' || path[3]!='i' ||
      path[4]!='o' || path[5]!='/') return;
  path+=6;
  unsigned int len=0, hex=1, b64=1;
  while (len<255 && path[len] && path[len]!='/' && path[len]!='?' && path[len]!='#') {
    char c=path[len];
    if (hexval(c)<0) hex=0;
    if (!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='=')) b64=0;
    ++len;
  }
  int *err=spotless_trace_errno(), saved=err ? *err : 0;
  char line[16]={'l','e','n','=', '0','0','0',' ','h','0',' ','b','0',' ',' ','\n'};
  line[4]=(char)('0'+len/100); line[5]=(char)('0'+(len/10)%10);
  line[6]=(char)('0'+len%10); line[9]=(char)('0'+hex); line[12]=(char)('0'+b64);
  int fd=spotless_trace_open("/music_core/spotless-http-keyshape.log",0x201,0666);
  if(fd>=0) {
    long off=spotless_trace_seek(fd,0,2);
    if(off>=0 && off<1024) (void)spotless_trace_write(fd,line,sizeof(line));
    (void)spotless_trace_close(fd);
  }
  if(hex && len==40) {
    unsigned long h=spotless_fingerprint_hex(path);
    char key[17];
    for(int i=0;i<16;++i) key[i]=digit((unsigned int)(h>>((15-i)*4)));
    key[16]='\n';
    fd=spotless_trace_open("/music_core/spotless-http-fingerprint.log",0x201,0666);
    if(fd>=0) {
      long off=spotless_trace_seek(fd,0,2);
      if(off>=0 && off<1088) (void)spotless_trace_write(fd,key,sizeof(key));
      (void)spotless_trace_close(fd);
    }
  }
  if (err) *err=saved;
}
