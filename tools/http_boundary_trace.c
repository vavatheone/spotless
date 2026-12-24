/* Observes the pinned HTTP entry without changing its arguments or result.
 * Records no request data. The log is bounded and stays inside the app jail. */
typedef unsigned long usize;
extern int (*spotless_trace_open)(const char *, int, ...);
extern long (*spotless_trace_write)(int, const void *, usize);
extern int (*spotless_trace_close)(int);
extern long (*spotless_trace_seek)(int, long, int);
extern int *(*spotless_trace_errno)(void);
void spotless_http_boundary_hit(void) {
  if (!spotless_trace_open || !spotless_trace_write || !spotless_trace_close ||
      !spotless_trace_seek || !spotless_trace_errno) return;
  int *err = spotless_trace_errno();
  int saved = err ? *err : 0;
  int fd = spotless_trace_open("/music_core/spotless-http-boundary.log", 0x201, 0600);
  if (fd >= 0) {
    long pos = spotless_trace_seek(fd, 0, 2);
    if (pos >= 0 && pos < 4096) (void)spotless_trace_write(fd, "hit\n", 4);
    (void)spotless_trace_close(fd);
  }
  if (err) *err = saved;
}
