#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
int main(void) {
  const char *dir="/data/spotless-select-observe";
  if(mkdir(dir,0777) && errno!=EEXIST) return 1;
  FILE *log=fopen("/data/spotless-select-observe/copy.log","w");
  if(!log) return 1;
  FILE *in=fopen("/mnt/sandbox/NPXS40201_000/music_core/spotless-select-observe.log","r");
  if(!in) {fprintf(log,"No trace available (errno=%d).\n",errno);fclose(log);return 0;}
  FILE *out=fopen("/data/spotless-select-observe/results.log","w");
  if(!out) {fclose(in);fclose(log);return 1;}
  char line[64]; unsigned int count=0;
  while(count<400 && fgets(line,sizeof(line),in)) {
    if(!strcmp(line,"hit\n") || !strcmp(line,"audio_seen\n")) { fputs(line,out);++count;continue; }
    size_t len=strlen(line);
    int starts[6]; int nfields=0;
    if(len==30 && !strncmp(line,"t=",2) && line[4]==' ' && !strncmp(line+5,"s=",2) &&
       line[9]==' ' && !strncmp(line+10,"r=",2) && line[14]==' ' &&
       !strncmp(line+15,"x=",2) && line[19]==' ' && !strncmp(line+20,"y=",2) &&
       line[24]==' ' && !strncmp(line+25,"n=",2) && line[29]=='\n') {
      int s[]={2,7,12,17,22,27}; memcpy(starts,s,sizeof(s)); nfields=6;
    } else if(len==20 && !strncmp(line,"t=",2) && line[4]==' ' &&
       !strncmp(line+5,"s=",2) && line[9]==' ' && !strncmp(line+10,"r=",2) &&
       line[14]==' ' && !strncmp(line+15,"n=",2) && line[19]=='\n') {
      int s[]={2,7,12,17}; memcpy(starts,s,sizeof(s)); nfields=4;
    } else {
      continue; /* unknown/legacy line: skip, keep scanning */
    }
    int valid=1;
    for(int i=0;i<nfields;++i) for(int j=0;j<2;++j)
      if(!strchr("0123456789abcdef",line[starts[i]+j])) valid=0;
    if(!valid) continue;
    fputs(line,out);++count;
  }
  fprintf(log,"Copied %u structural records.\n",count);
  fclose(in);fclose(out);fclose(log);return 0;
}
