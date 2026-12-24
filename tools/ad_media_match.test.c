#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ad_media_match.h"
static const char *path="/audio/0123456789abcdef0123456789abcdef01234567?ignored=1";
static void key(unsigned char *track) {
  const char *s="0123456789abcdef0123456789abcdef01234567";
  for(unsigned int i=0;i<20;++i) track[0x294+i]=(unsigned char)((sp_hex(s[2*i])<<4)|sp_hex(s[2*i+1]));
}
int main(void) {
  unsigned char *state=calloc(1,0x10000); assert(state);
  unsigned char *a=state+0x99a4, *b=a+0x500;
  *(unsigned int *)(void *)(state+0xd5a4)=2;
  strcpy((char *)a,"spotify:ad:example"); key(a);
  strcpy((char *)b,"spotify:track:example");
  assert(sp_ad_media_match(path,state)==1);
  key(b); assert(sp_ad_media_match(path,state)==0);
  memset(b+0x294,0,20);
  assert(sp_ad_media_match("audio/0123456789ABCDEF0123456789ABCDEF01234567",state)==1);
  assert(sp_ad_media_match("audio/0123",state)==0);
  assert(sp_ad_media_match("/other/0123456789abcdef0123456789abcdef01234567",state)==0);
  assert(sp_ad_media_match("audio/0123456789abcdef0123456789abcdef01234567x",state)==0);
  assert(sp_ad_media_match(NULL,state)==0 && sp_ad_media_match(path,NULL)==0);
  *(unsigned int *)(void *)(state+0xd5a4)=13; assert(sp_ad_media_match(path,state)==0);
  *(unsigned int *)(void *)(state+0xd5a4)=1; strcpy((char *)a,"unknown");
  assert(sp_ad_media_match(path,state)==0);
  free(state); puts("ad media matching tests passed");
}
