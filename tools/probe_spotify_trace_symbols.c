/* Read-only check for file I/O exports in the running Spotify process. */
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
#include "backend.h"

#define OUTDIR "/data/spotless-adskip-v19"
#define LOG_PATH OUTDIR "/trace-symbols.log"

int main(void) {
  if (mkdir(OUTDIR, 0777) && errno != EEXIST) return 1;
  FILE *out = fopen(LOG_PATH, "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  fprintf(out, "CustomMusicCore pid=%d\n", (int)pid);
  if (pid > 0) {
    pid_t self = getpid();
    fprintf(out, "same_root=%s same_jail=%s\n",
            kernel_get_proc_rootdir(pid) == kernel_get_proc_rootdir(self)
                ? "yes" : "no",
            kernel_get_proc_jaildir(pid) == kernel_get_proc_jaildir(self)
                ? "yes" : "no");
  }
  static const char *const modules[] = {
      "libkernel.sprx", "libSceLibcInternal.sprx", "libc.sprx",
      "libScePosix.sprx", "libkernel_sys.sprx", NULL};
  static const char *const symbols[] = {
      "open", "write", "close", "lseek", "sceKernelOpen", "sceKernelWrite",
      "sceKernelClose", "sceKernelLseek", "__error", "__errno_location", NULL};
  if (pid > 0) {
    for (size_t i = 0; modules[i]; ++i) {
      uint32_t handle = 0;
      if (kernel_dynlib_handle(pid, modules[i], &handle) != 0) continue;
      fprintf(out, "%s handle=0x%x\n", modules[i], handle);
      for (size_t j = 0; symbols[j]; ++j) {
        intptr_t address = kernel_dynlib_dlsym(pid, handle, symbols[j]);
        if (address > 0)
          fprintf(out, "  %s=0x%" PRIxPTR "\n", symbols[j], (uintptr_t)address);
      }
    }
  }
  fclose(out);
  return 0;
}
