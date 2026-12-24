#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>
/* Copies the bounded, whitelist-only diagnostic log out of the app jail. */
int main(void) {
  const char *src="/mnt/sandbox/NPXS40201_000/music_core/spotless-http-shape.log";
  const char *dst="/data/spotless-http-shape/requests.log";
  FILE *in=fopen(src,"rb");
  if (!in) return 1;
  if (mkdir("/data/spotless-http-shape",0777) && errno!=EEXIST) { fclose(in); return 1; }
  FILE *out=fopen(dst,"wb");
  if (!out) { fclose(in); return 1; }
  char buf[128]; size_t n, total=0;
  while (total<8192 && (n=fread(buf,1,sizeof(buf),in))==sizeof(buf)) {
    if (fwrite(buf,1,n,out)!=n) { fclose(in); fclose(out); return 1; }
    total+=n;
  }
  fclose(in); fclose(out); return 0;
}
