#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
extern unsigned long spotless_select_observe_entry(unsigned char *,unsigned char *,unsigned long);
static unsigned char *seen_state, *seen_target;
static unsigned long seen_flag, seen_align;
static unsigned char *targ_state, *targ_target;
static unsigned long targ_flag;
static unsigned long fake_apply(unsigned char *s,unsigned char *t,unsigned long f) {
  targ_state=s; targ_target=t; targ_flag=f; return 0xabcdeful;
}
void spotless_select_observe(unsigned char *s,unsigned char *t,unsigned long f) {
  unsigned long rsp;
  __asm__ volatile("mov %%rsp,%0":"=r"(rsp));
  seen_align=rsp&15ul;
  seen_state=s; seen_target=t; seen_flag=f;
}
int main(void) {
  void *page=mmap((void *)0x496000,4096,PROT_READ|PROT_WRITE,
    MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
  assert(page==(void *)0x496000);
  unsigned char code[]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};
  uintptr_t fn=(uintptr_t)fake_apply;memcpy(code+2,&fn,8);memcpy((char *)page+0xc00,code,sizeof(code));
  assert(!mprotect(page,4096,PROT_READ|PROT_EXEC));
  unsigned char state[64]={0}, target[64]={0};
  unsigned long rc=spotless_select_observe_entry(state,target,0xfeedul);
  assert(rc==0xabcdeful);
  assert(seen_state==state && seen_target==target && seen_flag==0xfeedul);
  assert(targ_state==state && targ_target==target && targ_flag==0xfeedul);
  printf("observe entry stack alignment offset=%lu (ABI expects 8)\n",seen_align);
  assert(seen_align==8);
  assert(!munmap(page,4096));puts("select observation entry ABI test passed");
  return 0;
}
