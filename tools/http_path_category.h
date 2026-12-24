#ifndef SPOTLESS_HTTP_PATH_CATEGORY_H
#define SPOTLESS_HTTP_PATH_CATEGORY_H

/* EeveeSpotifyReincarnated URL classes (SpotifyResponsePatcher.shouldBlock /
 * URL+Extension.isAdRelated) mapped to the PS5 formatter's host/path fields.
 * Returns 1=ad decision/analytics request, 2=audio file request, 3=other.
 * Pure matching only; callers decide what (if anything) to do. */
static inline char sp_lower_ch(char c) {
  return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c;
}
static inline int sp_starts_ci(const char *s, const char *token) {
  if (!s) return 0;
  for (unsigned int i = 0; token[i]; ++i)
    if (!s[i] || sp_lower_ch(s[i]) != token[i]) return 0;
  return 1;
}
static inline int sp_contains_ci(const char *s, const char *token) {
  if (!s) return 0;
  for (unsigned int i = 0; i < 4096 && s[i] && s[i] != '?' && s[i] != '#'; ++i)
    if (sp_starts_ci(s + i, token)) return 1;
  return 0;
}
/* Slash-delimited path segment equal to token (case-insensitive). */
static inline int sp_segment_ci(const char *s, const char *token) {
  if (!s) return 0;
  unsigned int n = 0;
  while (token[n]) ++n;
  for (unsigned int i = 0; i < 4096 && s[i] && s[i] != '?' && s[i] != '#'; ++i) {
    if ((i == 0 || s[i - 1] == '/') && sp_starts_ci(s + i, token)) {
      char end = s[i + n];
      if (!end || end == '/' || end == '?' || end == '#') return 1;
    }
  }
  return 0;
}
static inline int sp_http_path_category(const char *host, const char *path) {
  if (!path) return 3;
  const char *p = path;
  if (*p == '/') ++p;
  if (sp_starts_ci(host, "aet.spotify.com") || sp_starts_ci(host, "aet.") ||
      sp_contains_ci(host, "doubleclick") || sp_contains_ci(host, "googlesyndication"))
    return 1;
  if (sp_segment_ci(path, "ads") || sp_segment_ci(path, "ad-logic") ||
      sp_contains_ci(path, "spotify.ads.esperanto.proto") ||
      sp_segment_ci(path, "dac"))
    return 1;
  if (sp_starts_ci(p, "audio/")) return 2;
  return 3;
}
#endif
