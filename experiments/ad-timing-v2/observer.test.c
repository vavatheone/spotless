#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "observer.c"

int (*spotless_trace_open)(const char *, int, ...);
long (*spotless_trace_write)(int, const void *, trace_size);
int (*spotless_trace_close)(int);
long (*spotless_trace_seek)(int, long, int);
int *(*spotless_trace_errno)(void);
int (*spotless_trace_clock)(int, struct sp_timespec *);

static int test_error;
static int *get_error(void) { return &test_error; }
static int failing_clock(int clock_id, struct sp_timespec *time) {
  (void)time;
  assert(clock_id == 4);
  test_error = 123;
  return -1;
}
static int unused_open(const char *path, int flags, ...) {
  (void)path; (void)flags;
  assert(!"trace must not open when the clock fails");
  return -1;
}
static long unused_write(int fd, const void *buf, trace_size size) {
  (void)fd; (void)buf; (void)size; return -1;
}
static int unused_close(int fd) { (void)fd; return -1; }
static long unused_seek(int fd, long offset, int whence) {
  (void)fd; (void)offset; (void)whence; return -1;
}

int main(void) {
  char line[32] = {0};
  format_event(line, 123, 456789, 0x7b);
  assert(!memcmp(line, "t=00000123.000456789 s=7b\n", 26));
  format_event(line, 0, 0, 0);
  assert(!memcmp(line, "t=00000000.000000000 s=00\n", 26));
  assert(spotless_ad_media_decide(NULL) == 0);
  spotless_trace_open = unused_open;
  spotless_trace_write = unused_write;
  spotless_trace_close = unused_close;
  spotless_trace_seek = unused_seek;
  spotless_trace_errno = get_error;
  spotless_trace_clock = failing_clock;
  unsigned char context[0x178] = {0};
  const char *path = "audio/example";
  memcpy(context + 0x170, &path, sizeof(path));
  test_error = 42;
  assert(spotless_ad_media_decide(context) == 0 && test_error == 42);
  assert(!strcmp(path, "audio/example"));
  puts("timing format tests passed");
  return 0;
}
