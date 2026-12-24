/* One-time diagnostic for the pinned 85582b5 session-only frontend.
 * Reuses the verified session-only patch builder and atomic cache writer.
 * No credentials or playback commands are involved. */
#define HOME "/data/spotless-playback-event"
#define main spotless_unused_watcher_main
#include "watcher.c"
#undef main
#define OLD_HOME "/data/spotless-selection-diag"
#define SOURCE_HOME "/data/spotless-adskip-v17"
#define OLD_PATCH_SHA "82ce3b0a78c59985581c7fd413296f106595e3bc0241d5ebb461e07e27449d2f"

static int load_verified(unsigned char **old, size_t *old_size,
                         unsigned char **next, size_t *next_size) {
  unsigned char *path=NULL,*original=NULL;
  size_t path_size=0,original_size=0;
  unsigned char salt[8];
  sp_record a,b;
  int rc=1;
  if (read_regular(OLD_HOME "/record-path",&path,&path_size,sizeof(record_path)-1) ||
      memchr(path,0,path_size)) goto done;
  memcpy(record_path,path,path_size); record_path[path_size]=0;
  const char *prefix=CACHE "Records/";
  size_t n=strlen(prefix);
  if(strncmp(record_path,prefix,n) || strlen(record_path)!=n+90 ||
     strncmp(record_path+n+40,"/Resource/",10) || !hex_name(record_path+n+50)) goto done;
  char partition[41];
  memcpy(partition,record_path+n,40); partition[40]=0;
  if(!hex_name(partition) || read_salt(salt) ||
     read_regular(SOURCE_HOME "/original.record",&original,&original_size,SP_MAX_RECORD) ||
     read_regular(OLD_HOME "/patched.record",old,old_size,SP_MAX_RECORD)) goto done;
  if(sp_validate(original,original_size,salt,&a) ||
     strcmp(a.identifier,SP_IDENTIFIER) ||
     !sp_sha256_matches(original+a.body,(size_t)a.body_bytes,SP_SOURCE_SHA) ||
     sp_validate(*old,*old_size,salt,&b) || strcmp(b.identifier,SP_IDENTIFIER) ||
     !sp_sha256_matches(*old+b.body,(size_t)b.body_bytes,OLD_PATCH_SHA)) goto done;
  *next=patch_record(original,original_size,salt,next_size);
  if(!*next) goto done;
  rc=0;
done:
  free(path);free(original);return rc;
}
int main(void) {
  struct stat st;
  if(mkdir(HOME,0700) && errno!=EEXIST) return 1;
  if(lstat(HOME,&st) || !S_ISDIR(st.st_mode)) return 1;
#ifdef SPOTLESS_SELECTION_PREFLIGHT
  sp_log=fopen(HOME "/preflight.log","w");
#else
  sp_log=fopen(HOME "/migration.log","w");
#endif
  unsigned char *old=NULL,*next=NULL;
  size_t old_size=0,next_size=0;
  int rc=load_verified(&old,&old_size,&next,&next_size);
  if(rc) { notice("Selection recovery refused. Pinned backups did not validate."); goto done; }
#ifdef SPOTLESS_SELECTION_RESTORE
  if(same_file(HOME "/original.record",OLD_HOME "/patched.record") ||
     same_file(HOME "/patched.record",record_path)) {
    rc=1; notice("Selection rollback refused. Live cache changed."); goto done;
  }
  rc=replace_cache(1);
  notice(rc ? "Selection rollback failed." : "Session-only frontend restored. Fully restart Spotify.");
#elif defined(SPOTLESS_SELECTION_PREFLIGHT)
  if(same_file(record_path,OLD_HOME "/patched.record")) {
    rc=1;notice("Selection preflight refused. Live cache differs.");
  } else notice("Selection preflight passed. No changes made.");
#else
  if(!same_file(record_path,HOME "/patched.record")) {
    notice("Selection recovery already installed."); goto done;
  }
  if(same_file(record_path,OLD_HOME "/patched.record")) {
    rc=1;notice("Selection recovery refused. Live cache differs.");goto done;
  }
  rc=save_exclusive(HOME "/original.record",old,old_size) ||
     save_exclusive(HOME "/patched.record",next,next_size) ||
     save_exclusive(HOME "/record-path",(const unsigned char *)record_path,strlen(record_path));
  if(!rc) rc=replace_cache(0);
  notice(rc ? "Selection recovery failed. Backups retained." :
              "Playback event diagnostic installed. Fully close and reopen Spotify.");
#endif
done:
  free(old);free(next);
  if(sp_log) fclose(sp_log);
  return rc ? 1 : 0;
}
