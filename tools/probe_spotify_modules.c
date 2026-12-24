/* Read-only probe of Spotify's loaded PS5 modules and exported HTTP symbols. */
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
#include <ps5/kernel.h>
#include "backend.h"

#define LOG_PATH "/data/spotless-adskip-v17/module-probe.log"

static void probe(FILE *out, pid_t pid, const char *name) {
  uint32_t handle = 0;
  errno = 0;
  int rc = kernel_dynlib_handle(pid, name, &handle);
  if (rc != 0) {
    fprintf(out, "%s: unavailable rc=%d errno=%d\n", name, rc, errno);
    return;
  }
  intptr_t base = kernel_dynlib_mapbase_addr(pid, handle);
  fprintf(out, "%s: loaded handle=0x%x base=0x%" PRIxPTR "\n", name, handle,
          (uintptr_t)base);
  static const char *const symbols[] = {
      "sceHttpSendRequest", "sceHttpSendRequest2", "sceHttpSendRequestWithURL",
      "sceNetConnect", "sceNetSend", "sceNetSendto", NULL};
  for (size_t i = 0; symbols[i]; ++i) {
    errno = 0;
    intptr_t address = kernel_dynlib_dlsym(pid, handle, symbols[i]);
    if (address > 0)
      fprintf(out, "  %s=0x%" PRIxPTR "\n", symbols[i], (uintptr_t)address);
  }
}

int main(void) {
  FILE *out = fopen(LOG_PATH, "w");
  if (!out) return 1;
  int pid = backend_pid();
  fprintf(out, "CustomMusicCore pid=%d\n", pid);
  if (pid > 0) {
    static const char *const modules[] = {
        "eboot2.bin", "libSceHttp.sprx", "libSceHttp2.sprx",
        "libSceSsl.sprx", "libSceLibreSsl.sprx", "libSceLibreSsl3.sprx",
        "libSceNet.sprx", "libSceNetCtl.sprx", "libSceMusicCoreInterface.sprx",
        "libSceMusicFrameworkInterface.sprx", "libSceCustomMusicAudioOut.sprx",
        "libSceCustomMusicSysCallWrapper.sprx", "libSceAvPlayerStreaming.sprx",
        "libSceSystemService.sprx", NULL};
    for (size_t i = 0; modules[i]; ++i) probe(out, (pid_t)pid, modules[i]);
  }
  fclose(out);
  return 0;
}
