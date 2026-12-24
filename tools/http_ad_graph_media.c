/* Build-pinned candidate. Rejects only the currently selected ad's own
 * audio request: stage bits 1(audio)|2(selected=ad)|8(ad-only key)|
 * 16(key matches selected)|32(selection stable). The graph advance-to-track
 * gate is intentionally not required: live local-ad graphs may contain only
 * ad states, yet the selected-ad/key gates were verified live (stage=7b).
 * No playback commands or graph writes. */
#include "ad_graph_media_match.h"
static int valid_pointer(sp_word p) { return p>=0x10000ul && p<0x800000000000ul && !(p&7ul); }
int spotless_ad_media_decide(const unsigned char *context) {
  if(!context) return 0;
  const char *path=*(const char *const *)(const void *)(context+0x170);
  if(!path) return 0;
  const char *p=path; if(*p=='/') ++p;
  if(p[0]!='a'||p[1]!='u'||p[2]!='d'||p[3]!='i'||p[4]!='o'||p[5]!='/') return 0;
  sp_word outer=*(const sp_word *)(sp_word)0x5b5140ul;
  if(!valid_pointer(outer)) return 0;
  sp_word table=*(const sp_word *)outer;
  if(!valid_pointer(table)) return 0;
  sp_word entries=*(const sp_word *)table;
  if(!valid_pointer(entries) || *(const unsigned int *)(table+8)!=6) return 0;
  if(*(const sp_word *)(entries+5*0x28+0x20)!=0x4907c0ul) return 0;
  sp_word state=*(const sp_word *)(entries+5*0x28+8);
  if(!valid_pointer(state)) return 0;
  unsigned int stage=sp_ad_graph_media_stage(path,(const unsigned char *)state);
  return (stage&0x3bu)==0x3bu;
}
