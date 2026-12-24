#include <assert.h>
#include <stdio.h>
#include <string.h>
int (*spotless_trace_open)(const char *, int, ...);
long (*spotless_trace_write)(int,const void *,unsigned long);
int (*spotless_trace_close)(int);
long (*spotless_trace_seek)(int,long,int);
int *(*spotless_trace_errno)(void);
int spotless_http_category(const unsigned char *);
static int category(const char *host, const char *path) {
  _Alignas(8) unsigned char c[512]={0};
  assert(strlen(host)<0x98);
  strcpy((char *)c+0xd8,host);
  memcpy(c+0x170,&path,sizeof(path));
  return spotless_http_category(c);
}
int main(void) {
  assert(category("spclient.spotify.com","/v1/ads/decision")==1);
  assert(category("api.spotify.com","/ad-logic/v1")==1);
  assert(category("aet.spotify.com","/anything")==1);
  assert(category("spclient.spotify.com","/v1/track")==2);
  assert(category("spclient.spotify.com","/v1/adsomething")==2);
  assert(category("spclient.spotify.com","/v1/track?next=/ads")==2);
  assert(category("example.com","/ads")==3);
  assert(category("example.com",NULL)==3);
  assert(spotless_http_category(NULL)==0);
  puts("synthetic HTTP category tests passed");
}
