/* Check the pinned HTTP formatter and reversible protection change on an empty page. */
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

#define OUTDIR "/data/spotless-adskip-v18"
#define LOG_PATH OUTDIR "/http-probe.log"
#define MODULE_BASE_EXPECTED UINT64_C(0x400000)
#define CALLSITE_OFFSET UINT64_C(0xa1811)
#define FORMATTER_OFFSET UINT64_C(0xa0450)
#define CAVE_OFFSETS_COUNT 5

static const uint64_t cave_offsets[CAVE_OFFSETS_COUNT] = {
    UINT64_C(0x19c000), UINT64_C(0x19d000), UINT64_C(0x19e000),
    UINT64_C(0x19f000), UINT64_C(0x1a0000)};

static int read_remote(pid_t pid, uint64_t addr, void *out, size_t len) {
  return mdbg_copyout(pid, (intptr_t)addr, out, len) == 0 ? 0 : -1;
}

int main(void) {
  if (mkdir(OUTDIR, 0777) && errno != EEXIST) return 1;
  FILE *out = fopen(LOG_PATH, "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  fprintf(out, "CustomMusicCore pid=%d\n", (int)pid);
  if (pid <= 0) {
    fprintf(out, "No unique running CustomMusicCore process.\n");
    fclose(out);
    return 0;
  }

  uint32_t handle = 0;
  if (kernel_dynlib_handle(pid, "eboot2.bin", &handle) != 0) {
    fprintf(out, "Could not find eboot2.bin.\n");
    fclose(out);
    return 0;
  }
  intptr_t mapbase = kernel_dynlib_mapbase_addr(pid, handle);
  fprintf(out, "eboot2 handle=0x%x base=0x%" PRIxPTR "\n", handle,
          (uintptr_t)mapbase);
  if ((uint64_t)mapbase != MODULE_BASE_EXPECTED) {
    fprintf(out, "Unexpected module base; no memory was changed.\n");
    fclose(out);
    return 0;
  }

  unsigned char call[5] = {0};
  if (read_remote(pid, MODULE_BASE_EXPECTED + CALLSITE_OFFSET, call,
                  sizeof(call)) == 0) {
    static const unsigned char expected[5] = {
        0xe8, 0x3a, 0xec, 0xff, 0xff};
    fprintf(out, "http formatter callsite=0x%" PRIx64 " bytes=",
            MODULE_BASE_EXPECTED + CALLSITE_OFFSET);
    for (size_t i = 0; i < sizeof(call); ++i)
      fprintf(out, "%s%02x", i ? " " : "", call[i]);
    fprintf(out, "\n");
    fprintf(out, "callsite_matches_pinned_call=%s\n",
            memcmp(call, expected, sizeof(expected)) == 0 ? "yes" : "no");
  } else {
    fprintf(out, "Could not read the known HTTP formatter call site.\n");
  }

  intptr_t formatter_prot = kernel_get_vmem_protection(
      pid, (intptr_t)(MODULE_BASE_EXPECTED + FORMATTER_OFFSET), 16);
  fprintf(out, "formatter page protection=%" PRIdPTR "\n",
          (intptr_t)formatter_prot);

  for (size_t i = 0; i < CAVE_OFFSETS_COUNT; ++i) {
    uint64_t addr = MODULE_BASE_EXPECTED + cave_offsets[i];
    unsigned char sample[16] = {0};
    intptr_t prot = kernel_get_vmem_protection(pid, (intptr_t)addr, 4096);
    int read_rc = read_remote(pid, addr, sample, sizeof(sample));
    unsigned nonzero = 0;
    if (read_rc == 0)
      for (size_t j = 0; j < sizeof(sample); ++j) nonzero += sample[j] != 0;
    fprintf(out, "candidate=0x%" PRIx64 " protection=%" PRIdPTR
                 " sample_read=%s sample_nonzero_bytes=%u\n",
            addr, (intptr_t)prot, read_rc == 0 ? "ok" : "failed", nonzero);
  }

  uint64_t test_page = MODULE_BASE_EXPECTED + UINT64_C(0x19d000);
  intptr_t original_prot =
      kernel_get_vmem_protection(pid, (intptr_t)test_page, 4096);
  if (original_prot == KVME_PROT_READ) {
    errno = 0;
    int set_rc = kernel_set_vmem_protection(
        pid, (intptr_t)test_page, 4096, KVME_PROT_READ | KVME_PROT_EXEC);
    int set_errno = errno;
    intptr_t executable_prot =
        kernel_get_vmem_protection(pid, (intptr_t)test_page, 4096);
    for (size_t i = 0; i < CAVE_OFFSETS_COUNT; ++i) {
      uint64_t addr = MODULE_BASE_EXPECTED + cave_offsets[i];
      intptr_t prot = kernel_get_vmem_protection(pid, (intptr_t)addr, 4096);
      fprintf(out, "after_rx candidate=0x%" PRIx64 " protection=%" PRIdPTR "\n",
              addr, (intptr_t)prot);
    }
    errno = 0;
    int restore_rc = kernel_set_vmem_protection(
        pid, (intptr_t)test_page, 4096, (int)original_prot);
    int restore_errno = errno;
    intptr_t final_prot =
        kernel_get_vmem_protection(pid, (intptr_t)test_page, 4096);
    for (size_t i = 0; i < CAVE_OFFSETS_COUNT; ++i) {
      uint64_t addr = MODULE_BASE_EXPECTED + cave_offsets[i];
      intptr_t prot = kernel_get_vmem_protection(pid, (intptr_t)addr, 4096);
      fprintf(out, "after_restore candidate=0x%" PRIx64 " protection=%" PRIdPTR "\n",
              addr, (intptr_t)prot);
    }
    fprintf(out,
            "temporary_rx_test set_rc=%d set_errno=%d prot_after=%" PRIdPTR
            " restore_rc=%d restore_errno=%d prot_final=%" PRIdPTR "\n",
            set_rc, set_errno, (intptr_t)executable_prot, restore_rc,
            restore_errno, (intptr_t)final_prot);
  } else {
    fprintf(out, "temporary_rx_test skipped: original page protection=%" PRIdPTR
                 "\n",
            (intptr_t)original_prot);
  }
  fclose(out);
  return 0;
}
