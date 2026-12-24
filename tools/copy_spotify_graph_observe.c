#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
int main(void) {
  const char *dir="/data/spotless-graph-observe";
  if(mkdir(dir,0777) && errno!=EEXIST) return 1;
  FILE *log=fopen("/data/spotless-graph-observe/copy.log","w");
  if(!log) return 1;
  FILE *in=fopen("/mnt/sandbox/NPXS40201_000/music_core/spotless-graph-observe.log","r");
  if(!in) {fprintf(log,"No trace available (errno=%d).\n",errno);fclose(log);return 0;}
  FILE *out=fopen("/data/spotless-graph-observe/results.log","w");
  if(!out) {fclose(in);fclose(log);return 1;}
  char line[64]; unsigned int count=0;
  while(count<82 && fgets(line,sizeof(line),in)) {
    if(!strcmp(line,"hit\n") || !strcmp(line,"audio_seen\n")) { fputs(line,out);++count;continue; }
    if(strlen(line)!=50 || strncmp(line,"s=",2) || line[3]!=' ' ||
       strncmp(line+4,"ref=",4) || strncmp(line+16," n=",3) ||
       strncmp(line+27," a=",3) || strncmp(line+38," t=",3) || line[49]!='\n') break;
    int valid=1; int starts[]={8,19,30,41};
    for(int i=0;i<4;++i) for(int j=0;j<8;++j)
      if(!strchr("0123456789abcdef",line[starts[i]+j])) valid=0;
    if(!valid) break;
    fputs(line,out);++count;
  }
  fprintf(log,"Copied %u structural records.\n",count);
  fclose(in);fclose(out);fclose(log);return 0;
}
