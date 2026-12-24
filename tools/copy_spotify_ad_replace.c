#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
/* Copies only the single-letter S/R activity marks and the per-request
 * stage records (hex, digit, newline). The log holds nothing else. */
int main(void) {
  const char *dir="/data/spotless-ad-replace";
  if(mkdir(dir,0777) && errno!=EEXIST) return 1;
  FILE *log=fopen("/data/spotless-ad-replace/copy.log","w");
  if(!log) return 1;
  FILE *in=fopen("/mnt/sandbox/NPXS40201_000/music_core/spotless-ad-replace.log","rb");
  if(!in) {fprintf(log,"No trace available (errno=%d).\n",errno);fclose(log);return 0;}
  FILE *out=fopen("/data/spotless-ad-replace/results.log","w");
  if(!out) {fclose(in);fclose(log);return 1;}
  unsigned int saved=0,replaced=0,other=0; int c;
  while((c=fgetc(in))!=EOF) {
    if(c=='S') ++saved; else if(c=='R') ++replaced; else if(c!='\n') ++other;
  }
  fprintf(out,"music_requests_seen=%u\nad_requests_replaced=%u\nother_bytes=%u\n",saved,replaced,other);
  fclose(in);
  fclose(out);
  FILE *s=fopen("/mnt/sandbox/NPXS40201_000/music_core/spotless-ad-replace-stage.log","rb");
  FILE *o=fopen("/data/spotless-ad-replace/stage.log","w");
  if(s && o) {
    unsigned int n=0;
    while((c=fgetc(s))!=EOF && n<1100) { fputc(c,o); ++n; }
  }
  if(s) fclose(s);
  if(o) fclose(o);
  fprintf(log,"Copied activity counts and stage records.\n");
  fclose(log);return 0;
}
