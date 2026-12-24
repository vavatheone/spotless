#ifndef SPOTLESS_AD_MEDIA_MATCH_H
#define SPOTLESS_AD_MEDIA_MATCH_H
/* Build-pinned 01.016.000 metadata only. Unknown layouts always pass through. */
typedef unsigned long sp_word;
static inline int sp_hex(char c) {
  if(c>='0'&&c<='9') return c-'0';
  if(c>='a'&&c<='f') return c-'a'+10;
  if(c>='A'&&c<='F') return c-'A'+10;
  return -1;
}
static inline int sp_prefix(const unsigned char *p,const char *s) {
  for(sp_word i=0;s[i];++i) if(p[i]!=(unsigned char)s[i]) return 0;
  return 1;
}
static inline int sp_ad_media_match(const char *path,const unsigned char *state) {
  if(!path || !state) return 0;
  if(*path=='/') ++path;
  if(path[0]!='a'||path[1]!='u'||path[2]!='d'||path[3]!='i'||path[4]!='o'||path[5]!='/') return 0;
  path+=6;
  unsigned char key[20];
  for(unsigned int i=0;i<20;++i) {
    int a=sp_hex(path[i*2]);
    if(a<0) return 0;
    int b=sp_hex(path[i*2+1]);
    if(b<0) return 0;
    key[i]=(unsigned char)((a<<4)|b);
  }
  if(path[40] && path[40]!='/' && path[40]!='?' && path[40]!='#') return 0;
  unsigned int count=*(const unsigned int *)(const void *)(state+0xd5a4);
  if(!count || count>12) return 0;
  int ad=0,track=0;
  for(unsigned int i=0;i<count;++i) {
    const unsigned char *t=state+0x99a4+(sp_word)i*0x500;
    int kind=sp_prefix(t,"spotify:ad:") ? 1 : sp_prefix(t,"spotify:track:") ? 2 : 0;
    if(!kind) continue;
    int equal=1;
    for(unsigned int j=0;j<20;++j) if(t[0x294+j]!=key[j]) {equal=0;break;}
    if(equal && kind==1) ad=1;
    if(equal && kind==2) track=1;
  }
  return ad && !track;
}
#endif
