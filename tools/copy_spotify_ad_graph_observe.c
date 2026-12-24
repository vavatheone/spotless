#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
int main(void) {
  const char *dir="/data/spotless-ad-graph-observe";
  if(mkdir(dir,0777) && errno!=EEXIST) return 1;
  FILE *log=fopen("/data/spotless-ad-graph-observe/copy.log","w");
  if(!log) return 1;
  FILE *in=fopen("/mnt/sandbox/NPXS40201_000/music_core/spotless-ad-graph-observe.log","r");
  if(!in) {fprintf(log,"No trace available (errno=%d).\n",errno);fclose(log);return 0;}
  FILE *out=fopen("/data/spotless-ad-graph-observe/results.log","w");
  if(!out) {fclose(in);fclose(log);return 1;}
  char line[32];unsigned int count=0;
  while(count<65 && fgets(line,sizeof(line),in)) {
    if(strcmp(line,"audio_seen\n") && strcmp(line,"match=1\n") && strncmp(line,"stage=",6) && strncmp(line,"cat=",4)) break;
    fputs(line,out);++count;
  }
  fprintf(log,"Copied %u category records.\n",count);
  fclose(in);fclose(out);fclose(log);return 0;
}
