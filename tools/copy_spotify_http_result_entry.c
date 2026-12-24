#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
int main(void) {
  const char *dir="/data/spotless-http-result-entry";
  if (mkdir(dir,0777) && errno!=EEXIST) return 1;
  FILE *log=fopen("/data/spotless-http-result-entry/copy.log","w");
  if (!log) return 1;
  FILE *src=fopen("/mnt/sandbox/NPXS40201_000/music_core/spotless-http-result-entry.log","r");
  if (!src) {fprintf(log,"No trace available (errno=%d).\n",errno); fclose(log); return 0;}
  FILE *out=fopen("/data/spotless-http-result-entry/results.log","w");
  if (!out) {fputs("Cannot open destination.\n",log); fclose(src); fclose(log); return 1;}
  char line[32]; unsigned int count=0;
  while (count<256 && fgets(line,sizeof(line),src)) {
    if (strlen(line)!=18 || strncmp(line,"result=0x",9) || line[17]!='\n' ||
        strspn(line+9,"0123456789abcdef")!=8) break;
    fputs(line,out); ++count;
  }
  fprintf(log,"Copied %u numeric result records.\n",count);
  fclose(src); fclose(out); fclose(log); return 0;
}
