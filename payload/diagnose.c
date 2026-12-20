/* Read-only Spotify startup observations. No requests, cache writes or account data. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include "cache_format.h"
#ifndef HOST_TEST
#include <sys/param.h>
#include <sys/proc.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include "backend.h"
#define DISK "/mnt/sandbox/PPSA05688_000/download0/webkit/diskcache/"
#define CACHE DISK "Version 16/"
#define DNS_LOG "/data/nanodns/nanodns.log"
#define REPORT "/data/spotless/startup.log"
typedef struct { char reserved[45], message[3075]; } notification;
int sceKernelSendNotificationRequest(int, notification *, size_t, int);
static void notify(const char *msg) {
  notification n = {0};
  snprintf(n.message, sizeof(n.message), "Spotify Check: %s", msg);
  sceKernelSendNotificationRequest(0, &n, sizeof(n), 0);
}
#else
#define DISK "cache/"
#define CACHE DISK "Version 16/"
#define DNS_LOG "nanodns.log"
static int backend_pid(void) { return 0; }
#endif

#define TV "https://tv.scdn.co/ps5/v2/"
#define V12 TV "ad3ec52/"
typedef struct {
  unsigned files, decoded, failed, js, vendor, css, other;
  char version[8];
} stats;

static void inspect(stats *s, const char *path) {
  unsigned char data[4096];
  int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
  if (fd < 0) { s->failed++; return; }
  struct stat st;
  ssize_t n = !fstat(fd, &st) && S_ISREG(st.st_mode)
                  ? read(fd, data, sizeof(data)) : -1;
  close(fd);
  sp_record r;
  if (n <= 0) { s->failed++; return; }
  if (sp_decode(data, (size_t)n, &r, 1)) return;
  s->decoded++;
  if (!r.body_bytes || r.body > (size_t)st.st_size ||
      r.body_bytes > (size_t)st.st_size - r.body) return;
  const char *url = r.identifier;
  if (!strcmp(url, V12 "js/spotifytv.js")) s->js++;
  else if (!strcmp(url, V12 "js/vendors.7a43c6f3806ab84ab1b8.js")) s->vendor++;
  else if (!strcmp(url, V12 "css/spotifytv.css")) s->css++;
  else if (!strncmp(url, TV, sizeof(TV)-1)) {
    const char *v = url + sizeof(TV)-1;
    if (strspn(v, "0123456789abcdef") == 7 && !strcmp(v+7, "/js/spotifytv.js")) {
      s->other++;
      memcpy(s->version, v, 7);
    }
  }
}

static int id(const char *name) {
  return strlen(name) == 40 && strspn(name, "0123456789ABCDEF") == 40;
}
static void snapshot(FILE *out) {
  struct stat st;
  const char *salt = lstat(CACHE "salt", &st) ? (errno == ENOENT ? "missing" : "inaccessible")
                    : S_ISREG(st.st_mode) && st.st_size == 8 ? "present" : "unexpected";
  fprintf(out, "backend=%s salt=%s ", backend_pid() ? "detected" : "undetected", salt);
  DIR *root = opendir(CACHE "Records");
  if (!root) {
    fprintf(out, "Records_errno=%d ", errno);
    DIR *disk = opendir(DISK);
    if (!disk) fprintf(out, "diskcache_errno=%d", errno);
    else {
      struct dirent *entry;
      fputs("versions=", out);
      while ((entry = readdir(disk))) {
        const char *name = entry->d_name;
        if (!strncmp(name, "Version ", 8) && strlen(name+8) <= 3 &&
            strspn(name+8, "0123456789") == strlen(name+8))
          fprintf(out, "%s,", name+8);
      }
      closedir(disk);
    }
    fputc('\n', out);
    return;
  }
  stats s = {0};
  struct dirent *p, *e;
  unsigned parts = 0;
  while ((p = readdir(root))) {
    if (!id(p->d_name)) continue;
    if (++parts > 128) break;
    char dir[512], path[640];
    snprintf(dir, sizeof(dir), CACHE "Records/%.40s/Resource", p->d_name);
    DIR *d = !lstat(dir, &st) && S_ISDIR(st.st_mode) ? opendir(dir) : NULL;
    if (!d) { s.failed++; continue; }
    while ((e = readdir(d))) {
      if (!id(e->d_name)) continue;
      if (++s.files > 4096) break;
      snprintf(path, sizeof(path), "%s/%.40s", dir, e->d_name);
      inspect(&s, path);
    }
    closedir(d);
    if (s.files > 4096) break;
  }
  closedir(root);
  fprintf(out, "files=%u decoded=%u read_errors=%u ad3ec52(js=%u vendor=%u css=%u) "
          "other_js=%u example=%s limited=%d\n", s.files, s.decoded, s.failed,
          s.js, s.vendor, s.css, s.other, s.other ? s.version : "-",
          parts > 128 || s.files > 4096);
}

/* Only report the two known startup hosts, never raw DNS log lines. */
static void dns(FILE *out, off_t start) {
  FILE *in = fopen(DNS_LOG, "r");
  if (!in || fseeko(in, 0, SEEK_END)) {
    if (in) fclose(in);
    fputs("nanoDNS log unavailable\n", out);
    return;
  }
  off_t end = ftello(in);
  if (start > end) start = 0;
  if (end - start > 262144) start = end - 262144;
  if (end < 0 || fseeko(in, start, SEEK_SET)) { fclose(in); return; }
  const char *hosts[] = {"tv.scdn.co", "api-partner.spotify.com"};
  char line[1024];
  unsigned count[2][4] = {{0}};
  while (start < end && fgets(line, sizeof(line), in)) {
    start += strlen(line);
    if (!line[0]) break;
    for (int i = 0; i < 2; i++) {
      char key[96];
      snprintf(key, sizeof(key), "qname=%s ", hosts[i]);
      if (strstr(line, key) && strstr(line, "response via=")) {
        if (strstr(line, "via=override")) count[i][0]++;
        else if (strstr(line, "rcode=NOERROR(0)") && strstr(line, " answers=") &&
                 !strstr(line, " answers=0 ")) count[i][1]++;
        else count[i][2]++;
      }
      snprintf(key, sizeof(key), "all upstreams failed for %s", hosts[i]);
      const char *failure = strstr(line, key);
      if (failure && strchr("\r\n", failure[strlen(key)])) count[i][3]++;
    }
  }
  fclose(in);
  for (int i = 0; i < 2; i++)
    fprintf(out, "%s overrides=%u answered=%u empty_or_error=%u upstream_failures=%u\n",
            hosts[i], count[i][0], count[i][1], count[i][2], count[i][3]);
}

int main(void) {
#ifdef HOST_TEST
  snapshot(stdout);
  dns(stdout, 0);
#else
  if (mkdir("/data/spotless", 0700) && errno != EEXIST) {
    notify("Cannot create report directory."); return 1;
  }
  int fd = open(REPORT, O_WRONLY | O_APPEND | O_CREAT | O_NOFOLLOW, 0600);
  FILE *out = fd < 0 ? NULL : fdopen(fd, "a");
  if (!out) { if (fd >= 0) close(fd); notify("Cannot open startup.log."); return 1; }
  struct stat st;
  off_t start = !stat(DNS_LOG, &st) ? st.st_size : 0;
  fputs("--- Spotify startup check (metadata only) ---\n", out);
  notify("Open Spotify now. Leave it open for 90 seconds.");
  for (int i = 0; i <= 6; i++) {
    if (i) sleep(i < 4 ? 5 : 25);
    fprintf(out, "sample=%d ", i);
    snapshot(out);
    fflush(out);
  }
  dns(out, start);
  int failed = ferror(out);
  failed |= fclose(out) != 0;
  notify(failed ? "Report write failed." : "Done. See " REPORT);
#endif
  return 0;
}
