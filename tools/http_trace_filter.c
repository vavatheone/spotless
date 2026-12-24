/* Freestanding code staged into the pinned Spotify process. No headers or
 * external symbols are used except the installer-resolved I/O slots. */
typedef unsigned long usize;
extern int (*spotless_trace_open)(const char *, int, ...);
extern long (*spotless_trace_write)(int, const void *, usize);
extern int (*spotless_trace_close)(int);
extern long (*spotless_trace_seek)(int, long, int);
extern int *(*spotless_trace_errno)(void);

static char lower(char c) {
  return c >= 'A' && c <= 'Z' ? (char)(c + ('a' - 'A')) : c;
}

static int starts(const char *s, const char *token) {
  if (!s) return 0;
  for (usize i = 0; token[i]; ++i)
    if (!s[i] || lower(s[i]) != lower(token[i])) return 0;
  return 1;
}

static int contains(const char *s, const char *token) {
  if (!s) return 0;
  for (usize i = 0; i < 4096 && s[i] && s[i] != '?' && s[i] != '#'; ++i)
    if (starts(s + i, token)) return 1;
  return 0;
}

static int segment(const char *s, const char *token) {
  if (!s) return 0;
  for (usize i = 0; i < 4096 && s[i] && s[i] != '?' && s[i] != '#'; ++i) {
    if ((i == 0 || s[i - 1] == '/') && starts(s + i, token)) {
      usize n = 0;
      while (token[n]) ++n;
      char end = s[i + n];
      if (!end || end == '/' || end == '?' || end == '#') return 1;
    }
  }
  return 0;
}

static int safe_letter(char c) {
  c = lower(c);
  return (c >= 'a' && c <= 'z') || c == '-' || c == '_';
}

/* Fixed size, bounded local ring. Never record query strings or headers.
 * Only the first three path segments are retained; identifiers are redacted. */
static void trace_request(const char *host, const char *path, int blocked) {
  if (!spotless_trace_open || !spotless_trace_write || !spotless_trace_close ||
      !spotless_trace_seek || !spotless_trace_errno) return;
  int *err = spotless_trace_errno();
  int saved_errno = err ? *err : 0;
  char line[192];
  volatile char *fill = line;
  for (usize i = 0; i < sizeof(line); ++i) fill[i] = ' ';
  line[0] = blocked ? 'B' : 'P';
  line[1] = ' ';
  usize out = 2;
  if (host) {
    for (usize i = 0; i < 60 && host[i]; ++i) {
      char c = host[i];
      if (!safe_letter(c) && !(c >= '0' && c <= '9') && c != '.') break;
      line[out++] = c;
    }
  }
  line[out++] = ' ';
  if (path) {
    usize i = 0;
    unsigned count = 0;
    while (i < 4096 && path[i] && path[i] != '?' && path[i] != '#' &&
           count < 3 && out < sizeof(line) - 25) {
      if (path[i] == '/') { line[out++] = '/'; ++i; continue; }
      usize start = i;
      int valid = 1;
      while (i < 4096 && path[i] && path[i] != '/' &&
             path[i] != '?' && path[i] != '#') {
        char c = path[i];
        if (!safe_letter(c) && !(i == start + 1 && lower(path[start]) == 'v' &&
                                 c >= '0' && c <= '9')) valid = 0;
        ++i;
      }
      usize len = i - start;
      if (valid && len <= 20) {
        for (usize j = 0; j < len; ++j) line[out++] = path[start + j];
      } else {
        line[out++] = '*';
      }
      ++count;
    }
  }
  line[sizeof(line) - 1] = '\n';
#ifdef SPOTLESS_TRACE_APPDATA
  const char *log_path = "/data/spotless-http-requests.log";
#elif defined(SPOTLESS_TRACE_SANDBOX)
  const char *log_path = "/music_core/spotless-http-requests.log";
#else
  const char *log_path = "/data/spotless-adskip-v19/http-requests.log";
#endif
  int fd = spotless_trace_open(log_path, 0x201, 0600);
  if (fd >= 0) {
    long pos = spotless_trace_seek(fd, 0, 2);
    if (pos >= 0) {
      if (pos >= (long)(sizeof(line) * 256) || pos % (long)sizeof(line))
        pos = 0;
      if (spotless_trace_seek(fd, pos, 0) == pos)
        (void)spotless_trace_write(fd, line, sizeof(line));
    }
    (void)spotless_trace_close(fd);
  }
  if (err) *err = saved_errno;
}

int spotless_filter_decide(const unsigned char *request) {
  if (!request) return 0;
  const char *host = (const char *)(request + 0xd8);
  const char *path = *(const char *const *)(request + 0x170);
  int spotify = contains(host, "spotify") || contains(host, "spclient");
  int blocked = (spotify && (segment(path, "ads") || segment(path, "ad-logic") ||
                  contains(path, "spotify.ads.esperanto.proto"))) ||
                starts(host, "aet.spotify.com");
  trace_request(host, path, blocked);
  return blocked;
}
