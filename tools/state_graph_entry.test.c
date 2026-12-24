#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

/* Exercise the entry wrapper with a synthetic resolver, never the app. */
extern unsigned long spotless_graph_entry(unsigned char *);
static unsigned long mock_resolver(unsigned char *machine) {
  machine[0] = 42;
  return 0x12345678ul;
}
void spotless_graph_filter(unsigned char *machine) {
  assert(machine[0] == 42);
  machine[1] = 17;
}
int main(void) {
  void *page = mmap((void *)0x496000, 4096, PROT_READ | PROT_WRITE,
                    MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
  assert(page == (void *)0x496000);
  unsigned char trampoline[] = {0x48, 0xb8, 0,0,0,0,0,0,0,0, 0xff, 0xe0};
  uintptr_t fn = (uintptr_t)mock_resolver;
  memcpy(trampoline + 2, &fn, sizeof(fn));
  memcpy((unsigned char *)page + 0xf70, trampoline, sizeof(trampoline));
  assert(mprotect(page, 4096, PROT_READ | PROT_EXEC) == 0);
  unsigned char machine[2] = {0, 0};
  assert(spotless_graph_entry(machine) == 0x12345678ul);
  assert(machine[0] == 42 && machine[1] == 17);
  assert(munmap(page, 4096) == 0);
  puts("synthetic entry ABI test passed");
  return 0;
}
