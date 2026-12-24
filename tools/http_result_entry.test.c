#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
extern int spotless_http_result_entry(const void *);
static const void *seen;
static unsigned int value,calls;
void spotless_http_result_hit(const void *p,unsigned int v) {seen=p;value=v;++calls;}
int main(void) {
  void *page=mmap((void *)0x4a2000,4096,PROT_READ|PROT_WRITE,
    MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
  assert(page==(void *)0x4a2000);
  const unsigned char code[]={0xb8,0xd6,0xff,0xff,0xff,0xc3};
  memcpy((char *)page+0x608,code,sizeof(code));
  assert(mprotect(page,4096,PROT_READ|PROT_EXEC)==0);
  uint32_t v=0x80000042;
  assert((unsigned int)spotless_http_result_entry(&v)==v && seen==&v && value==v && calls==1);
  assert(spotless_http_result_entry(NULL)==-42 && calls==1);
  assert(munmap(page,4096)==0);
  puts("synthetic result entry test passed");
}
