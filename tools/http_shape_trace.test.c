#include <assert.h>
#include <stdio.h>
#include <string.h>
static char record[128];
static int mock_open(const char *p,int f,...) { (void)p;(void)f;return 3; }
static long mock_write(int fd,const void *p,unsigned long n) { (void)fd;assert(n==sizeof(record));memcpy(record,p,n);return (long)n; }
static int mock_close(int fd) { (void)fd;return 0; }
static long mock_seek(int fd,long p,int w) { (void)fd;(void)p;(void)w;return 0; }
static int errnum=42;
static int *mock_errno(void) { return &errnum; }
int (*spotless_trace_open)(const char *,int,...)=mock_open;
long (*spotless_trace_write)(int,const void *,unsigned long)=mock_write;
int (*spotless_trace_close)(int)=mock_close;
long (*spotless_trace_seek)(int,long,int)=mock_seek;
int *(*spotless_trace_errno)(void)=mock_errno;
void spotless_http_shape_hit(const unsigned char *);
int main(void) {
  _Alignas(8) unsigned char c[512]={0};
  const char *path="/v1/ads/secret-id?token=secret";
  strcpy((char *)c+0xd8,"spclient.spotify.com");
  memcpy(c+0x170,&path,sizeof(path));
  spotless_http_shape_hit(c);
  assert(!memcmp(record,"spclient /v1/ads/*",17));
  assert(!memmem(record,sizeof(record),"secret",6));
  assert(!memmem(record,sizeof(record),"token",5));
  assert(errnum==42);
  puts("synthetic whitelist and redaction test passed");
}
