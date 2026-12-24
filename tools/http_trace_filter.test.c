/* Host-side checks for the freestanding classifier and trace redaction. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

int spotless_filter_decide(const unsigned char *);
static char recorded[192];
static int mock_errno;
static long mock_pos;
static int mock_open(const char *path, int flags, ...) {
#ifdef SPOTLESS_TRACE_APPDATA
  assert(strcmp(path, "/data/spotless-http-requests.log") == 0);
#elif defined(SPOTLESS_TRACE_SANDBOX)
  assert(strcmp(path, "/music_core/spotless-http-requests.log") == 0);
#else
  assert(strcmp(path, "/data/spotless-adskip-v19/http-requests.log") == 0);
#endif
  assert(flags == 0x201);
  mock_errno = 42;
  return 3;
}
static long mock_write(int fd, const void *buf, unsigned long len) {
  assert(fd == 3 && len == sizeof(recorded));
  memcpy(recorded, buf, len);
  return (long)len;
}
static int mock_close(int fd) { assert(fd == 3); return 0; }
static long mock_seek(int fd, long offset, int whence) {
  assert(fd == 3 && offset == 0);
  return whence == 2 ? mock_pos : 0;
}
static int *mock_error(void) { return &mock_errno; }
int (*spotless_trace_open)(const char *, int, ...) = mock_open;
long (*spotless_trace_write)(int, const void *, unsigned long) = mock_write;
int (*spotless_trace_close)(int) = mock_close;
long (*spotless_trace_seek)(int, long, int) = mock_seek;
int *(*spotless_trace_errno)(void) = mock_error;

static void check(const char *host, const char *path, int expected) {
  _Alignas(8) unsigned char request[0x178] = {0};
  assert(strlen(host) < 0x90);
  memcpy(request + 0xd8, host, strlen(host) + 1);
  memcpy(request + 0x170, &path, sizeof(path));
  mock_errno = 7;
  assert(spotless_filter_decide(request) == expected);
  assert(mock_errno == 7);
  assert(recorded[0] == (expected ? 'B' : 'P'));
  assert(recorded[sizeof(recorded) - 1] == '\n');
}
int main(void) {
  check("spclient.wg.spotify.com", "/ads/v3/ads?token=secret", 1);
  assert(memchr(recorded, '?', sizeof(recorded)) == NULL);
  check("spclient.wg.spotify.com", "/users/foo/ads?token=secret", 1);
  check("spclient.wg.spotify.com", "/ad-logic/prefetch", 1);
  check("spclient.wg.spotify.com", "/spotify.ads.esperanto.proto.AdService/Get", 1);
  check("aet.spotify.com", "/event", 1);
  check("spclient.wg.spotify.com", "/nebula/v1/configuration/attributes", 0);
  check("example.com", "/ads/v3/ads", 0);
  check("spclient.wg.spotify.com", "/tracks/advertisement", 0);
  check("spclient.wg.spotify.com", "/users/verylongidentifier123456789?secret", 0);
  assert(memchr(recorded, '?', sizeof(recorded)) == NULL);
  mock_pos = 192 * 256;
  check("spotify.com", "/ads", 1);
  puts("HTTP trace classifier checks passed");
  return 0;
}
