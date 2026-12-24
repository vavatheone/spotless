#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
extern unsigned long spotless_graph_observe_entry(unsigned char *);
static unsigned char *seen;
static unsigned long caller;
static unsigned long resolver(unsigned char *p) {p[0]=42;return 0x12345678ul;}
void spotless_graph_observe(unsigned char *p,unsigned long c) {assert(p[0]==42);seen=p;caller=c;}
int main(void) {
  void *page=mmap((void *)0x496000,4096,PROT_READ|PROT_WRITE,
    MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
  assert(page==(void *)0x496000);
  unsigned char code[]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};
  uintptr_t fn=(uintptr_t)resolver;memcpy(code+2,&fn,8);memcpy((char *)page+0xf70,code,sizeof(code));
  assert(!mprotect(page,4096,PROT_READ|PROT_EXEC));
  unsigned char machine[2]={0,0};
  assert(spotless_graph_observe_entry(machine)==0x12345678ul && seen==machine && caller && machine[0]==42);
  assert(!munmap(page,4096));puts("graph observation entry ABI test passed");
}
