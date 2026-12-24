/* Migrate only the verified session-only record. Restore returns to that record. */
#define HOME "/data/spotless-ad-mute-v2-migration"
#define main unused_watcher_main
#include "out/payload/watcher.c"
#undef main
#define SESSION_HOME "/data/spotless-session"
#define OLD_HOME "/data/spotless-selection-recovery"
#define OLD_SHA "b90b324b49c57b291e620e4832e205816c109c5cd72ae7e703aed596ac1c7a71"

int main(void) {
  if (mkdir(HOME,0700) && errno!=EEXIST) return 1;
  struct stat st;
  if (lstat(HOME,&st) || !S_ISDIR(st.st_mode)) return 1;
  sp_log=fopen(HOME "/migration.log","w");
  unsigned char *path=NULL,*original=NULL,*old=NULL,*next=NULL,salt[8];
  size_t pn=0,on=0,oldn=0,nextn=0;
  sp_record a,b;
  int rc=1, stage=1;
  if (read_regular(OLD_HOME "/record-path",&path,&pn,sizeof(record_path)-1) ||
      memchr(path,0,pn)) goto done;
  memcpy(record_path,path,pn); record_path[pn]=0;
  stage=2; const char *prefix=CACHE "Records/";
  size_t n=strlen(prefix);
  if(strncmp(record_path,prefix,n) || strlen(record_path)!=n+90 ||
     strncmp(record_path+n+40,"/Resource/",10) || !hex_name(record_path+n+50))
    goto done;
  char partition[41];
  memcpy(partition,record_path+n,40); partition[40]=0;
  stage=3; if(!hex_name(partition) || read_salt(salt) ||
     read_regular(SESSION_HOME "/original.record",&original,&on,SP_MAX_RECORD) ||
     read_regular(OLD_HOME "/patched.record",&old,&oldn,SP_MAX_RECORD)) goto done;
  stage=4; if(sp_validate(original,on,salt,&a) || strcmp(a.identifier,SP_IDENTIFIER) ||
     !sp_sha256_matches(original+a.body,(size_t)a.body_bytes,SP_SOURCE_SHA) ||
     sp_validate(old,oldn,salt,&b) || strcmp(b.identifier,SP_IDENTIFIER) ||
     !sp_sha256_matches(old+b.body,(size_t)b.body_bytes,OLD_SHA)) goto done;
  stage=5; next=patch_record(original,on,salt,&nextn);
  if(!next) goto done;
#ifdef SPOTLESS_MUTE_RESTORE
  if(same_file(HOME "/original.record",OLD_HOME "/patched.record") ||
     same_file(HOME "/patched.record",record_path)) goto done;
  rc=replace_cache(1);
#elif defined(SPOTLESS_MUTE_PREFLIGHT)
  stage=6; rc=same_file(record_path,OLD_HOME "/patched.record");
#else
  if(!same_file(record_path,HOME "/patched.record")) { rc=0; goto done; }
  if(same_file(record_path,OLD_HOME "/patched.record")) goto done;
  rc=save_exclusive(HOME "/original.record",old,oldn) ||
     save_exclusive(HOME "/patched.record",next,nextn) ||
     save_exclusive(HOME "/record-path",(const unsigned char *)record_path,pn);
  if(!rc) rc=replace_cache(0);
#endif
done:
  if(sp_log) { fprintf(sp_log,"Ad mute migration result=%d stage=%d\n",rc,stage); fclose(sp_log); }
  free(path);free(original);free(old);free(next);
  return rc ? 1 : 0;
}
