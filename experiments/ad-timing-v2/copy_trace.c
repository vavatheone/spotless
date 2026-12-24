/* Copy only well-formed timestamp/stage records into the readable data area. */
#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>

static int digit(char c) { return c >= '0' && c <= '9'; }
static int hex(char c) { return digit(c) || (c >= 'a' && c <= 'f'); }

static int valid_record(const char *p) {
  if (p[0] != 't' || p[1] != '=' || p[10] != '.' || p[20] != ' ' ||
      p[21] != 's' || p[22] != '=' || p[25] != '\n') return 0;
  for (int i = 2; i < 10; ++i) if (!digit(p[i])) return 0;
  for (int i = 11; i < 20; ++i) if (!digit(p[i])) return 0;
  return hex(p[23]) && hex(p[24]);
}

int main(void) {
  const char *dir = "/data/spotless-ad-timing-v2";
  if (mkdir(dir, 0777) && errno != EEXIST) return 1;
  FILE *log = fopen("/data/spotless-ad-timing-v2/copy.log", "w");
  if (!log) return 1;
  FILE *in = fopen("/mnt/sandbox/NPXS40201_000/music_core/spotless-ad-timing-v2.log", "rb");
  if (!in) {
    fprintf(log, "Trace unavailable (errno=%d).\n", errno);
    fclose(log);
    return 1;
  }
  char data[34000];
  size_t count = fread(data, 1, sizeof(data), in);
  int failed = ferror(in) || !feof(in) || count % 26 != 0;
  fclose(in);
  for (size_t i = 0; !failed && i < count; i += 26)
    if (!valid_record(data + i)) failed = 1;
  if (failed) {
    fprintf(log, "Trace incomplete or invalid; nothing copied.\n");
    fclose(log);
    return 1;
  }
  FILE *out = fopen("/data/spotless-ad-timing-v2/trace.log", "wb");
  if (!out) { fclose(log); return 1; }
  failed = fwrite(data, 1, count, out) != count;
  if (fclose(out)) failed = 1;
  fprintf(log, "%s\n", failed ? "Copy failed." : "Validated trace copied.");
  fclose(log);
  return failed ? 1 : 0;
}
