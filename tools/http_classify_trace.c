/* Observes only coarse request categories. Never changes the request. */
typedef unsigned long usize;
extern int (*spotless_trace_open)(const char *, int, ...);
extern long (*spotless_trace_write)(int, const void *, usize);
extern int (*spotless_trace_close)(int);
extern long (*spotless_trace_seek)(int, long, int);
extern int *(*spotless_trace_errno)(void);
static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static int prefix(const char *s, const char *t) {
  if (!s) return 0;
  for (usize i=0;t[i];++i) if (!s[i] || lower(s[i]) != lower(t[i])) return 0;
  return 1;
}
static int host_has(const char *s, const char *t) {
  if (!s) return 0;
  for (usize i=0;i<96 && s[i];++i) if (prefix(s+i,t)) return 1;
  return 0;
}
static int path_segment(const char *s, const char *t) {
  if (!s) return 0;
  usize n=0; while(t[n]) ++n;
  for (usize i=0;i<256 && s[i] && s[i]!='?' && s[i]!='#';++i) {
    if ((i==0 || s[i-1]=='/') && prefix(s+i,t)) {
      char end=s[i+n];
      if (!end || end=='/' || end=='?' || end=='#') return 1;
    }
  }
  return 0;
}
/* Context layout is pinned to 01.016.000 at the formatter call. */
int spotless_http_category(const unsigned char *context) {
  if (!context) return 0;
  const char *host=(const char *)(context+0xd8);
  const char *path=*(const char *const *)(context+0x170);
  int spotify=host_has(host,"spotify") || host_has(host,"spclient");
  if (prefix(host,"aet.spotify.com") ||
      (spotify && (path_segment(path,"ads") || path_segment(path,"ad-logic") ||
                   host_has(path,"spotify.ads.esperanto.proto")))) return 1;
  return spotify ? 2 : 3;
}
void spotless_http_classify_hit(const unsigned char *context) {
  if (!spotless_trace_open || !spotless_trace_write || !spotless_trace_close ||
      !spotless_trace_seek || !spotless_trace_errno) return;
  int *err=spotless_trace_errno(), saved=err ? *err : 0;
  int category=spotless_http_category(context);
  const char *path=category==1 ? "/music_core/spotless-http-ad.hit" :
                   category==2 ? "/music_core/spotless-http-spotify.hit" :
                                 "/music_core/spotless-http-other.hit";
  int fd=spotless_trace_open(path,0x201,0600);
  if (fd>=0) {
    long pos=spotless_trace_seek(fd,0,2);
    if (pos>=0 && pos<1024) (void)spotless_trace_write(fd,"hit\n",4);
    (void)spotless_trace_close(fd);
  }
  if (err) *err=saved;
}
