#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
/* Copies only "ad a=<8 hex> b=<8 hex>" duration records. No identifiers. */
int main(void) {
  const char *dir="/data/spotless-ad-neutralize";
  if(mkdir(dir,0777) && errno!=EEXIST) return 1;
  FILE *log=fopen("/data/spotless-ad-neutralize/copy.log","w");
  if(!log) return 1;
  FILE *in=fopen("/mnt/sandbox/NPXS40201_000/music_core/spotless-ad-neutralize.log","r");
  if(!in) {fprintf(log,"No trace available (errno=%d).\n",errno);fclose(log);return 0;}
  FILE *out=fopen("/data/spotless-ad-neutralize/results.log","w");
  if(!out) {fclose(in);fclose(log);return 1;}
  char line[64]; unsigned int count=0;
  while(count<64 && fgets(line,sizeof(line),in)) {
    if(strlen(line)!=25 || strncmp(line,"ad a=",5) || line[13]!=' ' || line[14]!='b' ||
       line[15]!='=' || line[24]!='\n') continue;
    int valid=1; int starts[]={5,16};
    for(int i=0;i<2;++i) for(int j=0;j<8;++j)
      if(!strchr("0123456789abcdef",line[starts[i]+j])) valid=0;
    if(!valid) continue;
    fputs(line,out);++count;
  }
  fprintf(log,"Copied %u duration records.\n",count);
  fclose(in);fclose(out);fclose(log);return 0;
}
