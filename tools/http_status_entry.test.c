#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
extern int invoke_status(const void *,long,long,long,long);
static const void *seen_context;
static int seen_result, calls;
void spotless_http_status_hit(const void *p,int result) { seen_context=p;seen_result=result;++calls; }
static int original(long a,long b,long c,long d) { return (int)(a+2*b+3*c+4*d); }
int main(void) {
  void *page=mmap((void *)0x4a0000,4096,PROT_READ|PROT_WRITE,
    MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
  assert(page==(void *)0x4a0000);
  unsigned char jump[]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};
  uintptr_t fn=(uintptr_t)original;memcpy(jump+2,&fn,sizeof(fn));
  memcpy((char *)page+0xf20,jump,sizeof(jump));
  assert(mprotect(page,4096,PROT_READ|PROT_EXEC)==0);
  int ctx=42, result=invoke_status(&ctx,1,2,3,4);
  assert(result==30 && seen_result==30 && seen_context==&ctx && calls==1);
  assert(munmap(page,4096)==0);
  puts("synthetic response observer ABI test passed");
}
