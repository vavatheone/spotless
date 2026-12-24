#include <assert.h>
#include <stdio.h>
#include "http_path_category.h"
int main(void) {
  assert(sp_http_path_category("spclient.wg.spotify.com","/ads/v3/ads")==1);
  assert(sp_http_path_category("spclient.wg.spotify.com","/ad-logic/prefetch")==1);
  assert(sp_http_path_category("spclient.wg.spotify.com","/AD-LOGIC/v3/config")==1);
  assert(sp_http_path_category("spclient.wg.spotify.com","/spotify.ads.esperanto.proto.AdService/Get")==1);
  assert(sp_http_path_category("aet.spotify.com","/anything")==1);
  assert(sp_http_path_category("aet-va.spotify.com","/x")==3); /* Eevee: exact aet.spotify.com or aet. prefix only */
  assert(sp_http_path_category("spclient.wg.spotify.com","/audio/0123456789abcdef0123456789abcdef01234567")==2);
  assert(sp_http_path_category("spclient.wg.spotify.com","audio/0123")==2);
  assert(sp_http_path_category("spclient.wg.spotify.com","/v1/me/player")==3);
  assert(sp_http_path_category("spclient.wg.spotify.com","/metadata/track")==3);
  assert(sp_http_path_category("example.com","/ads/v3/ads")==1); /* path class only */
  assert(sp_http_path_category(NULL,NULL)==3);
  assert(sp_http_path_category("spclient.wg.spotify.com","/adsx/v1")==3);
  puts("http path category tests passed");
  return 0;
}
