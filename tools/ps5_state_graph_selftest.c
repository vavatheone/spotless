/* Standalone PS5 self-test. Uses synthetic graph data only. */
#define main run_graph_tests
#include "state_graph_filter.test.c"
#undef main

int main(void) {
  FILE *out = fopen("/data/spotless-adskip-v22/graph-selftest.log", "w");
  if (!out) return 1;
  fputs("Starting synthetic graph tests. No Spotify process is accessed.\n", out);
  fflush(out);
  int result = run_graph_tests();
  fprintf(out, "Synthetic graph tests result=%d\n", result);
  fclose(out);
  return result;
}
