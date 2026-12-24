#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
extern double spotless_http_boundary_entry(long, long, long, long, long, long, long, long,
                                          double, double, double, double);
static int hits;
void spotless_http_boundary_hit(void) {
  ++hits;
  errno = EINVAL;
  __asm__ volatile("pxor %%xmm0, %%xmm0; pxor %%xmm1, %%xmm1; "
                   "pxor %%xmm2, %%xmm2; pxor %%xmm3, %%xmm3"
                   : : : "xmm0", "xmm1", "xmm2", "xmm3");
}
static double original(long a, long b, long c, long d, long e, long f, long g, long h,
                       double i, double j, double k, double l) {
  return a + 2*b + 3*c + 4*d + 5*e + 6*f + 7*g + 8*h + i + j + k + l;
}
int main(void) {
  void *page = mmap((void *)0x4a1000, 4096, PROT_READ | PROT_WRITE,
                    MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
  assert(page == (void *)0x4a1000);
  unsigned char trampoline[] = {0x48, 0xb8, 0,0,0,0,0,0,0,0, 0xff, 0xe0};
  uintptr_t fn = (uintptr_t)original;
  memcpy(trampoline + 2, &fn, sizeof(fn));
  memcpy((unsigned char *)page + 0x3d0, trampoline, sizeof(trampoline));
  assert(mprotect(page, 4096, PROT_READ | PROT_EXEC) == 0);
  double result = spotless_http_boundary_entry(1,2,3,4,5,6,7,8,1.25,2.25,3.25,4.25);
  assert(result == original(1,2,3,4,5,6,7,8,1.25,2.25,3.25,4.25));
  assert(hits == 1 && errno == EINVAL);
  assert(munmap(page, 4096) == 0);
  puts("synthetic HTTP boundary ABI test passed");
  return 0;
}
