#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
int main(void) {
  const char *dir="/data/spotless-queue-filter";
  if(mkdir(dir,0777) && errno!=EEXIST) return 1;
  FILE *log=fopen("/data/spotless-queue-filter/copy.log","w");
  if(!log) return 1;
  FILE *in=fopen("/mnt/sandbox/NPXS40201_000/music_core/spotless-queue-filter.log","r");
  if(!in) {fprintf(log,"No trace available (errno=%d).\n",errno);fclose(log);return 0;}
  FILE *out=fopen("/data/spotless-queue-filter/results.log","w");
  if(!out) {fclose(in);fclose(log);return 1;}
  char line[16]; unsigned int count=0;
  while(count<128 && fgets(line,sizeof(line),in)) {
    if(strlen(line)!=9 || strncmp(line,"q=",2) || line[4]!=' ' || strncmp(line+5,"n=",2) || line[8]!='\n') continue;
    int valid=1; int starts[]={2,7};
    for(int i=0;i<2;++i) for(int j=0;j<2;++j)
      if(!strchr("0123456789abcdef",line[starts[i]+j])) valid=0;
    if(!valid) continue;
    fputs(line,out);++count;
  }
  fprintf(log,"Copied %u filter records.\n",count);
  fclose(in);fclose(out);fclose(log);return 0;
}
