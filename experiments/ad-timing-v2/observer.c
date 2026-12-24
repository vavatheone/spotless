/* Pass-through observation only. No request, player, or audio data is written.
 * The trace contains a monotonic timestamp and the existing stage bit mask. */
#include "ad_graph_media_match.h"

typedef unsigned long trace_size;
struct sp_timespec { long seconds; long nanoseconds; };
extern int (*spotless_trace_open)(const char *, int, ...);
extern long (*spotless_trace_write)(int, const void *, trace_size);
extern int (*spotless_trace_close)(int);
extern long (*spotless_trace_seek)(int, long, int);
extern int *(*spotless_trace_errno)(void);
extern int (*spotless_trace_clock)(int, struct sp_timespec *);

static int valid_pointer(sp_word p) {
  return p >= 0x10000ul && p < 0x800000000000ul && !(p & 7ul);
}

/* Fixed-width output, with no request paths or identifiers. */
static void format_event(char line[32], unsigned long seconds,
                         unsigned long nanos, unsigned int stage) {
  const char hex[] = "0123456789abcdef";
  line[0] = 't'; line[1] = '=';
  for (int i = 9; i >= 2; --i) {
    line[i] = (char)('0' + seconds % 10);
    seconds /= 10;
  }
  line[10] = '.';
  for (int i = 19; i >= 11; --i) {
    line[i] = (char)('0' + nanos % 10);
    nanos /= 10;
  }
  line[20] = ' '; line[21] = 's'; line[22] = '=';
  line[23] = hex[(stage >> 4) & 15u];
  line[24] = hex[stage & 15u]; line[25] = '\n';
}

int spotless_ad_media_decide(const unsigned char *context) {
  if (!context || !spotless_trace_open || !spotless_trace_write ||
      !spotless_trace_close || !spotless_trace_seek ||
      !spotless_trace_errno || !spotless_trace_clock) return 0;
  const char *path = *(const char *const *)(const void *)(context + 0x170);
  if (!path) return 0;
  const char *p = path;
  if (*p == '/') ++p;
  const char prefix[] = "audio/";
  for (unsigned int i = 0; i < 6; ++i)
    if (p[i] != prefix[i]) return 0;

  struct sp_timespec now;
  int *err = spotless_trace_errno();
  int saved = err ? *err : 0;
  /* FreeBSD CLOCK_MONOTONIC is 4. A failed clock produces no event. */
  if (spotless_trace_clock(4, &now) != 0 || now.seconds < 0 ||
      now.seconds > 99999999 || now.nanoseconds < 0 ||
      now.nanoseconds >= 1000000000) {
    if (err) *err = saved;
    return 0;
  }

  unsigned int stage = 1;
  sp_word outer = *(const sp_word *)(sp_word)0x5b5140ul;
  if (valid_pointer(outer)) {
    sp_word table = *(const sp_word *)outer;
    if (valid_pointer(table)) {
      sp_word entries = *(const sp_word *)table;
      if (valid_pointer(entries) && *(const unsigned int *)(table + 8) == 6 &&
          *(const sp_word *)(entries + 5 * 0x28 + 0x20) == 0x4907c0ul) {
        sp_word state = *(const sp_word *)(entries + 5 * 0x28 + 8);
        if (valid_pointer(state))
          stage = sp_ad_graph_media_stage(path, (const unsigned char *)state);
      }
    }
  }
  int fd = spotless_trace_open("/music_core/spotless-ad-timing-v2.log", 0x209, 0666);
  if (fd >= 0) {
    long pos = spotless_trace_seek(fd, 0, 2);
    /* Bound the log. Concurrent writers can exceed this by a few records. */
    if (pos >= 0 && pos < 32768) {
      char line[32];
      format_event(line, (unsigned long)now.seconds,
                   (unsigned long)now.nanoseconds, stage);
      (void)spotless_trace_write(fd, line, 26);
    }
    (void)spotless_trace_close(fd);
  }
  if (err) *err = saved;
  return 0;
}
