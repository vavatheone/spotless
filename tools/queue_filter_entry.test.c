#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
extern unsigned long spotless_queue_filter_entry(unsigned char *);
static unsigned char *seen;
void spotless_queue_filter(unsigned char *p) { assert(p != NULL); seen = p; }
int main(void) {
  void *page = mmap((void *)0x499000, 4096, PROT_READ|PROT_WRITE,
    MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE, -1, 0);
  assert(page == (void *)0x499000);
  unsigned char code[] = {0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};
  uintptr_t fn = (uintptr_t)0x499320; /* original target stub */
  memcpy(code+2, &fn, 8);
  memcpy((char *)page + 0x320, code, sizeof(code));
  assert(!mprotect(page, 4096, PROT_READ|PROT_EXEC));
  unsigned char machine[8] = {0};
  (void)spotless_queue_filter_entry(machine);
  assert(seen == machine);
  assert(!munmap(page, 4096));
  puts("queue filter entry ABI test passed");
  return 0;
}
