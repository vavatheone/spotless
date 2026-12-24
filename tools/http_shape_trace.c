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

static int equal_part(const char *s, usize len, const char *t) {
  usize i=0;
  for (;i<len && t[i];++i) if (lower(s[i])!=lower(t[i])) return 0;
  return i==len && !t[i];
}
static const char *const tokens[] = {
  "v1","v2","v3","ads","ad","ad-logic","ad-delivery","ad-analytics","ad-requests",
  "ad-request","audio","audio-attributes","audio-ads","audio-ad","track","tracks",
  "track-playback","playback","playplay","storage-resolve","storage","resolve",
  "manifest","manifests","file","files","cdn","stream","streams","download",
  "downloads","token","license","licenses","bootstrap","connect-state","player",
  "players","context","contexts","radio","interstitial","interstitials","partner",
  "metadata","metadata-json","clienttoken","client-token","device","devices","hm",
  "gabo","pubsub","lyrics","color-lyrics","playlist","playlists","images","image",
  "seeker","seek","event","events","client","session","sessions","endpoint",
  "delivery","enabled","mobile","desktop","restriction","restrictions","decision",
  "decisions","music","episode","episodes","episode-ads","monetization","campaign",
  "campaigns","promotions","promotion","sponsor","sponsored","spotify.ads.esperanto.proto",
  0
};
static const char *host_class(const char *s) {
  if (!s || !*s) return "unknown";
  if (prefix(s,"spclient")) return "spclient";
  if (prefix(s,"api.spotify")) return "api-spotify";
  if (prefix(s,"aet.spotify")) return "aet-spotify";
  if (prefix(s,"audio")) return "audio";
  if (prefix(s,"cdn") || prefix(s,"heads-")) return "cdn";
  if (prefix(s,"accounts.spotify")) return "accounts";
  if (prefix(s,"gew")) return "gew";
  if (prefix(s,"gae")) return "gae";
  return "other";
}
static void append(char *out, usize *pos, const char *s) {
  for (usize i=0;s[i] && *pos<126;++i) out[(*pos)++]=s[i];
}
/* Whitelist-only output. Unknown path segments are always replaced by '*'.
 * No host strings, IDs, query strings, headers or credentials are recorded. */
void spotless_http_shape_hit(const unsigned char *context) {
  if (!context || !spotless_trace_open || !spotless_trace_write ||
      !spotless_trace_close || !spotless_trace_seek || !spotless_trace_errno) return;
  int *err=spotless_trace_errno(), saved=err ? *err : 0;
  const char *host=(const char *)(context+0xd8);
  const char *path=*(const char *const *)(context+0x170);
  char line[128];
  volatile char *fill=line;
  for (usize i=0;i<sizeof(line);++i) fill[i]=' ';
  usize pos=0;
  append(line,&pos,host_class(host));
  append(line,&pos," ");
  if (path) {
    usize i=0; unsigned segments=0;
    while (i<256 && path[i] && path[i]!='?' && path[i]!='#' && segments<4) {
      if (path[i]=='/') { append(line,&pos,"/"); ++i; continue; }
      usize start=i;
      while (i<256 && path[i] && path[i]!='/' && path[i]!='?' && path[i]!='#') ++i;
      const char *label="*";
      if (i<256) for (usize k=0;tokens[k];++k)
        if (equal_part(path+start,i-start,tokens[k])) { label=tokens[k]; break; }
      append(line,&pos,label); ++segments;
    }
  } else append(line,&pos,"unknown");
  line[127]='\n';
  int fd=spotless_trace_open("/music_core/spotless-http-shape.log",0x201,0666);
  if (fd>=0) {
    long offset=spotless_trace_seek(fd,0,2);
    if (offset>=0 && offset<8192) (void)spotless_trace_write(fd,line,sizeof(line));
    (void)spotless_trace_close(fd);
  }
  if (err) *err=saved;
}

