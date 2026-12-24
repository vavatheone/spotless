/* Ad audio replacement for Spotify PS5 01.016.000.
 *
 * The player requests every audio file as "audio/<40 hex file id>". Requests
 * for advertisement audio are identifiable from the player's own queue
 * metadata (see ad_graph_media_match.h). Refusing such a request is treated
 * by the player as an error, so instead the file id of an advertisement
 * request is replaced in place with the id of the most recently requested
 * music track. The request itself is left to succeed normally.
 *
 * Only the 40 hexadecimal characters of an identified advertisement request
 * are written. No playback command, queue, graph or account state is touched.
 * Nothing is logged except single letters marking saved/replaced requests. */
typedef unsigned long sp_word;
#include "ad_graph_media_match.h"
typedef unsigned long trace_size;
extern int (*spotless_trace_open)(const char *,int,...);
extern long (*spotless_trace_write)(int,const void *,trace_size);
extern int (*spotless_trace_close)(int);
extern long (*spotless_trace_seek)(int,long,int);
extern int *(*spotless_trace_errno)(void);

/* Writable storage inside the staged image; the installer maps the page
 * read/write/execute. Must not contain the installer's slot marker values. */
static unsigned char spotless_saved_key[20] __attribute__((section(".slots"),used,aligned(8)));
static unsigned char spotless_have_key __attribute__((section(".slots"),used,aligned(8)));

/* True when the key belongs to some song entry of the current queue page. */
static int sp_key_in_track(const unsigned char *key,const unsigned char *state) {
  unsigned int count=*(const unsigned int *)(const void *)(state+0xd5a4);
  if(!count || count>12) return 1; /* unknown layout: never treat as ad */
  for(unsigned int i=0;i<count;++i) {
    const unsigned char *t=state+0x99a4+(sp_word)i*0x500;
    if(!sp_prefix(t,"spotify:track:")) continue;
    int equal=1;
    for(unsigned int j=0;j<20;++j) if(t[0x294+j]!=key[j]) {equal=0;break;}
    if(equal) return 1;
  }
  return 0;
}

/* Pure step, host-testable: audio points at "audio/<40 hex>...".
 * Returns 1 when a music key was remembered, 2 when an advertisement request
 * was rewritten, 0 when nothing was done. */
static int sp_ad_replace_step(char *audio,const unsigned char *state) {
  if(!audio || !state) return 0;
  char *p=audio+6;
  unsigned char key[20];
  for(unsigned int i=0;i<20;++i) {
    int a=sp_hex(p[2*i]),b=sp_hex(p[2*i+1]);
    if(a<0 || b<0) return 0;
    key[i]=(unsigned char)((a<<4)|b);
  }
  if(p[40] && p[40]!='/' && p[40]!='?' && p[40]!='#') return 0;
  unsigned int stage=sp_ad_graph_media_stage(audio,state);
  if((stage&0x90u)==0x90u) { /* music: selected track's own audio */
    for(unsigned int i=0;i<20;++i) spotless_saved_key[i]=key[i];
    spotless_have_key=1;
    return 1;
  }
  int identified_ad = (stage&0x08u) != 0;
  /* An ad is selected but its placeholder entry carries no file key yet:
   * the request key is found in no song entry of this page. */
  int unlisted_ad = (stage&0x02u) && !(stage&0x08u) && !(stage&0x10u) &&
                    !sp_key_in_track(key,state);
  if((identified_ad || unlisted_ad) && spotless_have_key) {
#ifdef SPOTLESS_AD_BAD_KEY
    /* Point the request at a file id that cannot exist. */
    for(unsigned int i=0;i<40;++i) p[i]='0';
#else
    for(unsigned int i=0;i<20;++i) {
      p[2*i]="0123456789abcdef"[spotless_saved_key[i]>>4];
      p[2*i+1]="0123456789abcdef"[spotless_saved_key[i]&15u];
    }
#endif
    return 2;
  }
  return 0;
}

static int valid_pointer(sp_word p) { return p>=0x10000ul && p<0x800000000000ul && !(p&7ul); }

static void trace_mark(char mark) {
  if(!spotless_trace_open || !spotless_trace_write || !spotless_trace_close ||
     !spotless_trace_seek || !spotless_trace_errno) return;
  int *err=spotless_trace_errno(),saved=err?*err:0;
  int fd=spotless_trace_open("/music_core/spotless-ad-replace.log",0x209,0666);
  if(fd>=0) {
    long pos=spotless_trace_seek(fd,0,2);
    if(pos>=0 && pos<256) (void)spotless_trace_write(fd,&mark,1);
    (void)spotless_trace_close(fd);
  }
  if(err) *err=saved;
}
/* One 4-character record per audio request: two hex digits of the stage
 * code, then '1' saved, '2' replaced, '0' passed, then newline. Bounded. */
static void trace_record(unsigned int stage,int step) {
  if(!spotless_trace_open || !spotless_trace_write || !spotless_trace_close ||
     !spotless_trace_seek || !spotless_trace_errno) return;
  if(stage>255) stage=255;
  const char hexd[]="0123456789abcdef";
  char rec[4]={hexd[(stage>>4)&15],hexd[stage&15],(char)('0'+(step==2?2:step==1?1:0)),'\n'};
  int *err=spotless_trace_errno(),saved=err?*err:0;
  int fd=spotless_trace_open("/music_core/spotless-ad-replace-stage.log",0x209,0666);
  if(fd>=0) {
    long pos=spotless_trace_seek(fd,0,2);
    if(pos>=0 && pos<1024) (void)spotless_trace_write(fd,rec,4);
    (void)spotless_trace_close(fd);
  }
  if(err) *err=saved;
}

int spotless_ad_media_decide(const unsigned char *context) {
  if(!context) return 0;
  char *path=*(char *const *)(const void *)(context+0x170);
  if(!path) return 0;
  char *p=path; if(*p=='/') ++p;
  if(p[0]!='a'||p[1]!='u'||p[2]!='d'||p[3]!='i'||p[4]!='o'||p[5]!='/') return 0;
  p+=6;
  /* Same listener-table route to the player state as the live observers. */  sp_word outer=*(const sp_word *)(sp_word)0x5b5140ul;
  if(!valid_pointer(outer)) return 0;
  sp_word table=*(const sp_word *)outer;
  if(!valid_pointer(table)) return 0;
  sp_word entries=*(const sp_word *)table;
  if(!valid_pointer(entries) || *(const unsigned int *)(table+8)!=6) return 0;
  if(*(const sp_word *)(entries+5*0x28+0x20)!=0x4907c0ul) return 0;
  sp_word state=*(const sp_word *)(entries+5*0x28+8);
  if(!valid_pointer(state)) { trace_record(0,0); return 0; }
  unsigned int stage=sp_ad_graph_media_stage(p-6,(const unsigned char *)state);
  int step=sp_ad_replace_step(p-6,(const unsigned char *)state);
  trace_record(stage,step);
  if(step==1) trace_mark('S');
  else if(step==2) trace_mark('R');
  return 0;
}
