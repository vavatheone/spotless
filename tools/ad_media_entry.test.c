#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
extern long invoke_ad_media(const void *,long,long,long);
int spotless_ad_media_decide(const unsigned char *c) { return c[0]; }
static long original(long a,long b,long c) { return a+2*b+3*c; }
int main(void) {
  void *page=mmap((void *)0x4a0000,4096,PROT_READ|PROT_WRITE,
                  MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
  assert(page==(void *)0x4a0000);
  unsigned char trampoline[]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};
  uintptr_t fn=(uintptr_t)original; memcpy(trampoline+2,&fn,sizeof(fn));
  memcpy((char *)page+0x450,trampoline,sizeof(trampoline));
  assert(mprotect(page,4096,PROT_READ|PROT_EXEC)==0);
  unsigned char pass=0, reject=1;
  assert(invoke_ad_media(&pass,2,3,4)==20);
  assert(invoke_ad_media(&reject,2,3,4)==-1);
  assert(munmap(page,4096)==0);
  puts("ad media entry ABI and rejection tests passed");
}
