#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
int main(void) {
  const char *dir="/data/spotless-advance-observe";
  if(mkdir(dir,0777) && errno!=EEXIST) return 1;
  FILE *log=fopen("/data/spotless-advance-observe/copy.log","w");
  if(!log) return 1;
  FILE *in=fopen("/mnt/sandbox/NPXS40201_000/music_core/spotless-advance-observe.log","r");
  if(!in) {fprintf(log,"No trace available (errno=%d).\n",errno);fclose(log);return 0;}
  FILE *out=fopen("/data/spotless-advance-observe/results.log","w");
  if(!out) {fclose(in);fclose(log);return 1;}
  char line[64]; unsigned int count=0;
  while(count<160 && fgets(line,sizeof(line),in)) {
    if(!strcmp(line,"hit\n") || !strcmp(line,"audio_seen\n")) { fputs(line,out);++count;continue; }
    /* k=SS a=AA n=NN t=TT f=F\n (24 chars, hex fields) */
    if(strlen(line)!=24 || strncmp(line,"k=",2) || line[4]!=' ' ||
       strncmp(line+5,"a=",2) || line[9]!=' ' || strncmp(line+10,"n=",2) ||
       line[14]!=' ' || strncmp(line+15,"t=",2) || line[19]!=' ' ||
       strncmp(line+20,"f=",2) || line[23]!='\n') break;
    int valid=1; int starts[]={2,7,12,17,22};
    for(int i=0;i<5;++i) for(int j=0;j<(i==4?1:2);++j)
      if(!strchr("0123456789abcdef",line[starts[i]+j])) valid=0;
    if(!valid) break;
    fputs(line,out);++count;
  }
  fprintf(log,"Copied %u structural records.\n",count);
  fclose(in);fclose(out);fclose(log);return 0;
}
