/* Read-only scan of the pinned eboot2 module: direct E8 callsites to the
 * HTTP formatter (base+0xa0450) within .text, and counts of ad-decision
 * endpoint strings anywhere in the scanned module range. Counts/offsets
 * only; no strings from the binary are written out. */
#include <ctype.h>
#include <inttypes.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/param.h>
#include <sys/proc.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <unistd.h>
#include <ps5/kernel.h>
#include <ps5/mdbg.h>
#include "backend.h"

#define SCAN_SIZE 0x200000u
#define TEXT_SIZE 0x114000u
#define FORMATTER_OFF 0xa0450u

static const char *const patterns[] = {
  "ad-logic", "esperanto", "aet.spotify", "ads/v3", "ad.spotify.com",
  "spclient", "track_window", "wg.spotify", "api.spotify", "msdk",
  "playback", "spotify.com", "https", ".com"
};
#define NPATTERNS (sizeof(patterns) / sizeof(patterns[0]))

static int match_at(const unsigned char *buf, size_t len, size_t i, const char *pat) {
  for (size_t j = 0; pat[j]; ++j) {
    if (i + j >= len) return 0;
    if (tolower(buf[i + j]) != pat[j]) return 0;
  }
  return 1;
}

int main(void) {
  FILE *out = fopen("/data/formatter-xrefs.log", "w");
  if (!out) return 1;
  pid_t pid = (pid_t)backend_pid();
  uint32_t handle = 0;
  if (pid <= 0 || kernel_dynlib_handle(pid, "eboot2.bin", &handle)) {
    fprintf(out, "Spotify process or module unavailable.\n");
    fclose(out);
    return 1;
  }
  intptr_t base = kernel_dynlib_mapbase_addr(pid, handle);
  if (base != 0x400000) {
    fprintf(out, "unexpected base=0x%" PRIxPTR "\n", (uintptr_t)base);
    fclose(out);
    return 1;
  }
  unsigned char *buf = malloc(SCAN_SIZE);
  if (!buf) { fclose(out); return 1; }
  memset(buf, 0, SCAN_SIZE);
  size_t got = 0;
  while (got < SCAN_SIZE) {
    size_t chunk = SCAN_SIZE - got;
    if (chunk > 65536) chunk = 65536;
    if (mdbg_copyout(pid, (intptr_t)((uintptr_t)base + got), buf + got, chunk)) break;
    got += chunk;
  }
  unsigned int xrefs = 0;
  fprintf(out, "pid=%d scanned=0x%zx formatter=0x%x\n", (int)pid, got, FORMATTER_OFF);
  fprintf(out, "formatter_xrefs:");
  for (size_t i = 0; i + 5 <= got && i < TEXT_SIZE; ++i) {
    if (buf[i] != 0xe8) continue;
    int32_t rel;
    memcpy(&rel, buf + i + 1, sizeof(rel));
    int64_t target = (int64_t)i + 5 + rel;
    if (target == FORMATTER_OFF) {
      ++xrefs;
      if (xrefs <= 32) fprintf(out, " 0x%zx", i);
    }
  }
  fprintf(out, " total=%u\n", xrefs);
  for (size_t p = 0; p < NPATTERNS; ++p) {
    unsigned int count = 0;
    size_t offs[4] = {0, 0, 0, 0};
    for (size_t i = 0; i < got; ++i) {
      if (i >= 0x19d000 && i < 0x19f000) continue; /* skip hook cave pages (own strings) */
      if (match_at(buf, got, i, patterns[p])) {
        if (count < 4) offs[count] = i;
        ++count;
      }
    }
    fprintf(out, "pattern %s count=%u offs:", patterns[p], count);
    for (unsigned int k = 0; k < count && k < 4; ++k) fprintf(out, " 0x%zx", offs[k]);
    fprintf(out, " xrefs:");
    if (count) {
      unsigned int shown = 0;
      for (size_t i = 0; i + 7 <= got && i < TEXT_SIZE; ++i) {
        if ((buf[i] == 0x48 || buf[i] == 0x4c) && buf[i + 1] == 0x8d &&
            (buf[i + 2] & 0xc7) == 0x05) {
          int32_t rel;
          memcpy(&rel, buf + i + 3, sizeof(rel));
          int64_t target = (int64_t)i + 7 + rel;
          for (unsigned int k = 0; k < count && k < 4; ++k)
            if (target == (int64_t)offs[k] && shown < 8) {
              fprintf(out, " 0x%zx", i);
              ++shown;
            }
        }
      }
      for (size_t i = 0; i + 10 <= got && i < TEXT_SIZE; ++i) {
        if (buf[i] == 0x48 && (buf[i + 1] & 0xf8) == 0xb8) {
          uint64_t imm;
          memcpy(&imm, buf + i + 2, sizeof(imm));
          for (unsigned int k = 0; k < count && k < 4; ++k)
            if (imm == (uint64_t)0x400000 + offs[k] && shown < 12) {
              fprintf(out, " M0x%zx", i);
              ++shown;
            }
        }
      }
      if (!shown) fprintf(out, " none");
    }
    fprintf(out, "\n");
  }
  {
    unsigned int count = 0;
    for (size_t i = 0; i < got; ++i) {
      if (i >= 0x19d000 && i < 0x19f000) continue;
      if (match_at(buf, got, i, "httpio_")) ++count;
    }
    fprintf(out, "pattern httpio_ count=%u\n", count);
  }
  free(buf);
  fclose(out);
  return 0;
}
