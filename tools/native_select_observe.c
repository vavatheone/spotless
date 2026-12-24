/* Experimental, build-pinned graph filter installer. Not a verified ad blocker.
 * The restore leaves the RX stub in place until the target process exits. */
#include <errno.h>
#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/param.h>
#include <sys/proc.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/user.h>
#include <unistd.h>
#include <ps5/kernel.h>
#include <ps5/mdbg.h>
#include "backend.h"
#include "digest.h"
#include "select_stub.h"

#define BASE UINT64_C(0x400000)
#define TEXT_SIZE 0x114000u
#define CAVE UINT64_C(0x59f000)
#define PAGE 4096u
#define NSITES 4u
static const uint64_t sites[NSITES] = {UINT64_C(0x493cc4), UINT64_C(0x494bde), UINT64_C(0x4963e7), UINT64_C(0x49a5f5)};
static const unsigned char original[NSITES][5] = {
  {0xe8, 0x37, 0x2f, 0x00, 0x00}, {0xe8, 0x1d, 0x20, 0x00, 0x00},
  {0xe8, 0x14, 0x08, 0x00, 0x00}, {0xe8, 0x06, 0xc6, 0xff, 0xff}};
static const unsigned char skip_original[32] = {
  0x8b,0x80,0x9c,0x00,0x00,0x00,0xbb,0xec,0x03,0x00,0x00,0xa8,0x08,0x0f,0x85,0x18,
  0x01,0x00,0x00,0xbb,0xf6,0x03,0x00,0x00,0x85,0xc0,0x0f,0x85,0x0b,0x01,0x00,0x00};
static const unsigned char skip_v16[32] = {
  0x8b,0x80,0x9c,0x00,0x00,0x00,0x25,0xf7,0xff,0xff,0xff,0xbb,0xf6,0x03,0x00,0x00,
  0x85,0xc0,0x0f,0x85,0x13,0x01,0x00,0x00,0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90};
static unsigned char expected_stub[PAGE];
static FILE *status_file;
static void report(const char *message) {
  puts(message);
  if (status_file) {
    fprintf(status_file, "%s\n", message);
    fflush(status_file);
  }
}
static const char hash[] = "5737c66498d57fce9d372af3a43be903c7222ce8a0d0d4fbc9ee65651931fb35";
static int read_target(pid_t pid, uint64_t addr, void *out, size_t size) {
  unsigned char *p = out;
  for (size_t n = 0; n < size;) {
    size_t chunk = size - n > 65536 ? 65536 : size - n;
    if (mdbg_copyout(pid, (intptr_t)(addr + n), p + n, chunk)) return -1;
    n += chunk;
  }
  return 0;
}
static int write_target(pid_t pid, uint64_t addr, const void *p, size_t size) {
  return kernel_proc_copyin(pid, p, (intptr_t)addr, size);
}
static void hook_bytes(unsigned int i, unsigned char out[5]) {
  int32_t rel = (int32_t)(CAVE - (sites[i] + 5));
  out[0] = 0xe8;
  memcpy(out + 1, &rel, sizeof(rel));
}
static int prepare_observer(pid_t pid) {
  uint32_t handle=0;
  if(SPOTLESS_HTTP_STUB_SIZE>PAGE || kernel_dynlib_handle(pid,"libkernel.sprx",&handle)) return 0;
  memcpy(expected_stub,spotless_http_stub,SPOTLESS_HTTP_STUB_SIZE);
  static const struct { uint64_t marker; const char *name; } slots[]={
    {UINT64_C(0x4e45504f544f5053),"open"},{UINT64_C(0x45544952544f5053),"write"},
    {UINT64_C(0x45534f4c43544f50),"close"},{UINT64_C(0x4b454553544f5053),"lseek"},
    {UINT64_C(0x4f4e5252544f5053),"__error"}};
  for(size_t j=0;j<sizeof(slots)/sizeof(slots[0]);++j) {
    intptr_t address=kernel_dynlib_dlsym(pid,handle,slots[j].name); size_t found=0;
    for(size_t i=0;i+8<=SPOTLESS_HTTP_STUB_SIZE;++i) {
      uint64_t v; memcpy(&v,expected_stub+i,8);
      if(v==slots[j].marker) {uint64_t a=(uint64_t)address;memcpy(expected_stub+i,&a,8);++found;}
    }
    if(address<=0 || found!=1) return 0;
  }
  return 1;
}
static int stub_matches(const unsigned char page[PAGE]) {
  if (SPOTLESS_HTTP_STUB_SIZE > PAGE ||
      memcmp(page, expected_stub, SPOTLESS_HTTP_STUB_SIZE)) return 0;
  for (size_t i = SPOTLESS_HTTP_STUB_SIZE; i < PAGE; ++i) if (page[i]) return 0;
  return 1;
}
static int zero_page(const unsigned char page[PAGE]) {
  for (size_t i = 0; i < PAGE; ++i) if (page[i]) return 0;
  return 1;
}
static int check_text(pid_t pid, const unsigned char hooks[NSITES][5]) {
  unsigned char *text = malloc(TEXT_SIZE);
  if (!text) return 0;
  int ok = !read_target(pid, BASE, text, TEXT_SIZE);
  if (ok) {
    unsigned char *skip = text + 0x6a445;
    if (!memcmp(skip, skip_v16, sizeof(skip_v16))) memcpy(skip, skip_original, sizeof(skip_v16));
    else if (memcmp(skip, skip_original, sizeof(skip_original))) ok = 0;
    for (unsigned int i = 0; i < NSITES; ++i) {
      unsigned char *call = text + sites[i] - BASE;
      if (!memcmp(call, hooks[i], 5)) memcpy(call, original[i], 5);
      else if (memcmp(call, original[i], 5)) ok = 0;
    }
    if (ok) ok = sp_sha256_matches(text, TEXT_SIZE, hash);
  }
  free(text);
  return ok;
}
static int set_call(pid_t pid, unsigned int i, const unsigned char bytes[5]) {
  unsigned char check[5];
  return !write_target(pid, sites[i], bytes, 5) &&
         !read_target(pid, sites[i], check, 5) && !memcmp(check, bytes, 5);
}
int main(void) {
  if (mkdir("/data/spotless-select-observe", 0777) && errno != EEXIST) return 1;
#if defined(SPOTLESS_GRAPH_PREFLIGHT)
  status_file = fopen("/data/spotless-select-observe/preflight.log", "w");
#elif defined(SPOTLESS_GRAPH_RESTORE)
  status_file = fopen("/data/spotless-select-observe/restore.log", "w");
#else
  status_file = fopen("/data/spotless-select-observe/install.log", "w");
#endif
  pid_t pid = 0;
  uint32_t handle = 0;
#ifdef SPOTLESS_GRAPH_WAIT
  report("Waiting up to 120 seconds for the pinned Spotify process.");
  for (unsigned int attempt = 0; attempt < 120; ++attempt) {
    pid = (pid_t)backend_pid();
    if (pid > 0 && !kernel_dynlib_handle(pid, "eboot2.bin", &handle)) break;
    pid = 0;
    sleep(1);
  }
  if (pid > 0) report("Spotify process found. Checking pinned build and reserved page.");
#else
  pid = (pid_t)backend_pid();
#endif
  unsigned char hooks[NSITES][5], calls[NSITES][5], page[PAGE];
#if !defined(SPOTLESS_GRAPH_RESTORE) && !defined(SPOTLESS_GRAPH_PREFLIGHT)
  unsigned char check[PAGE];
#endif
  if (pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle) ||
      (uint64_t)kernel_dynlib_mapbase_addr(pid, handle) != BASE) {
    report("Pinned Spotify process unavailable. No changes made.");
    return 1;
  }
  if(!prepare_observer(pid)) { report("Cannot resolve observer slots. No changes made."); return 1; }
  for (unsigned int i = 0; i < NSITES; ++i) {
    hook_bytes(i, hooks[i]);
    if (read_target(pid, sites[i], calls[i], 5)) {
      report("Could not read the pinned call sites. No changes made.");
      return 1;
    }
  }
  if (!check_text(pid, hooks) || read_target(pid, CAVE, page, PAGE)) {
    report("Pinned text or reserved page did not validate. No changes made.");
    return 1;
  }
  int clean = zero_page(page), staged = stub_matches(page);
  int original_calls = 1, known_calls = 1;
  for (unsigned int i = 0; i < NSITES; ++i) {
    if (memcmp(calls[i], original[i], 5)) original_calls = 0;
    if (memcmp(calls[i], original[i], 5) && memcmp(calls[i], hooks[i], 5)) known_calls = 0;
  }
#if defined(SPOTLESS_GRAPH_PREFLIGHT)
  char message[192];
  intptr_t prot = kernel_get_vmem_protection(pid, (intptr_t)CAVE, PAGE);
  snprintf(message, sizeof(message),
           "Read-only preflight: page_empty=%d stub_matches=%d original_calls=%d known_calls=%d protection=%" PRIdPTR,
           clean, staged, original_calls, known_calls, prot);
  report(message);
  return 0;
#elif defined(SPOTLESS_GRAPH_RESTORE)
  if (!known_calls || (!staged && !(clean && original_calls))) {
    report("Unknown graph hook state. No changes made.");
    return 1;
  }
  for (unsigned int i = 0; i < NSITES; ++i)
    if (memcmp(calls[i], original[i], 5) && !set_call(pid, i, original[i])) {
      report("Could not verify original call. Restart Spotify to clear process patches.");
      return 1;
    }
  report("Original calls restored. Inert stub remains until Spotify exits.");
  return 0;
#else
  if (!known_calls) return 1;
  int all_hooks = 1;
  for (unsigned int i = 0; i < NSITES; ++i)
    if (memcmp(calls[i], hooks[i], 5)) all_hooks = 0;
  if (staged && all_hooks) {
    report("Experimental select hook is already installed.");
    return 0;
  }
  if (!clean || !original_calls || SPOTLESS_HTTP_STUB_SIZE > PAGE) {
    report("Reserved page is occupied or calls differ. Restart Spotify before retrying.");
    return 1;
  }
  intptr_t prot = kernel_get_vmem_protection(pid, (intptr_t)CAVE, PAGE);
  if (prot != KVME_PROT_READ && prot != (KVME_PROT_READ | KVME_PROT_EXEC)) {
    report("Unexpected reserved page protection. No changes made.");
    return 1;
  }
  memset(page, 0, PAGE);
  memcpy(page, expected_stub, SPOTLESS_HTTP_STUB_SIZE);
  int rx = KVME_PROT_READ | KVME_PROT_EXEC;
  if (kernel_set_vmem_protection(pid, (intptr_t)CAVE, PAGE, rx) ||
      write_target(pid, CAVE, page, PAGE) ||
      kernel_set_vmem_protection(pid, (intptr_t)CAVE, PAGE, rx) ||
      kernel_get_vmem_protection(pid, (intptr_t)CAVE, PAGE) != rx ||
      read_target(pid, CAVE, check, PAGE) || memcmp(page, check, PAGE)) {
    report("Could not stage and verify stub. Restart Spotify before retrying.");
    return 1;
  }
  for (unsigned int i = 0; i < NSITES; ++i) {
    if (!set_call(pid, i, hooks[i])) {
      int restored = 1;
      for (unsigned int j = 0; j < NSITES; ++j) restored &= set_call(pid, j, original[j]);
      report(restored ? "Call patch failed; original calls restored." :
                     "Call restoration unverified. Restart Spotify.");
      return 1;
    }
  }
  report("Read-only select observer installed. Original apply-selection preserved.");
  return 0;
#endif
}



