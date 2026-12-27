#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifndef MELODICA_HEADER
#define MELODICA_HEADER "dist/melodica.h"
#endif
#include MELODICA_HEADER

static const char payload[] =
#include "payload.inc"
;

static volatile uint64_t sink;

static double lookup_benchmark(void) {
  const size_t loops = 250000;
  clock_t begin = clock();
  size_t off, len;
  int b;
  uint64_t u;

  for (size_t i = 0; i < loops; ++i) {
    sink += (uint64_t)melodica_find_string(payload, sizeof payload - 1, "audioURL", 8, &off, &len);
    sink += len;
    sink += (uint64_t)melodica_find_string(payload, sizeof payload - 1, "trackToken", 10, &off, &len);
    sink += len;
    sink += (uint64_t)melodica_find_string(payload, sizeof payload - 1, "artistName", 10, &off, &len);
    sink += len;
    sink += (uint64_t)melodica_find_u64(payload, sizeof payload - 1, "trackLength", 11, &u);
    sink += u;
    sink += (uint64_t)melodica_find_bool(payload, sizeof payload - 1, "allowSkip", 9, &b);
    sink += (uint64_t)b;
  }

  clock_t end = clock();
  return ((double)(end - begin) / CLOCKS_PER_SEC) * 1000000000.0 /
         ((double)loops * 5.0);
}

static double track_benchmark(void) {
  const size_t loops = 100000;
  clock_t begin = clock();
  melodica_track_view track;

  for (size_t i = 0; i < loops; ++i) {
    sink += (uint64_t)melodica_parse_track(payload, sizeof payload - 1, &track);
    sink += track.present;
    sink += track.track_length;
    sink += track.audio_url.length;
  }

  clock_t end = clock();
  return ((double)(end - begin) / CLOCKS_PER_SEC) * 1000000000.0 /
         (double)loops;
}

/* Match the login and escape fixtures in wasm.mjs. */
static double login_benchmark(void) {
  static const char account[] =
    "{\"authToken\":\"abcdefghij\",\"username\":\"a_b_c\",\"webName\":\"hello\",\"userId\":\"1234\"}";
  const size_t loops = 250000;
  melodica_login_view login;
  clock_t begin = clock();
  for (size_t i = 0; i < loops; ++i) {
    sink += (uint64_t)melodica_parse_login(account, sizeof account - 1, &login);
    sink += login.present + login.auth_token.length;
  }
  return (double)(clock() - begin) * 1e9 / CLOCKS_PER_SEC / loops;
}

static double escape_benchmark(void) {
  const size_t loops = 100000;
  char input[192], output[496];
  size_t written;
  for (size_t i = 0; i < sizeof input; i += 6) memcpy(input + i, "abcZ#\\", 6);
  clock_t begin = clock();
  for (size_t i = 0; i < loops; ++i) {
    sink += (uint64_t)melodica_json_escape(input, sizeof input, output, sizeof output, &written);
    sink += written + (unsigned char)output[i % 192];
  }
  return (double)(clock() - begin) * 1e9 / CLOCKS_PER_SEC / loops;
}

int main(int argc, char **argv) {
  const char *job = argc > 1 ? argv[1] : "lookup";
  double ns;
  if (!strcmp(job, "lookup")) ns = lookup_benchmark();
  else if (!strcmp(job, "track")) ns = track_benchmark();
  else if (!strcmp(job, "login")) ns = login_benchmark();
  else if (!strcmp(job, "escape")) ns = escape_benchmark();
  else return 2;
  if (argc > 2 && !strcmp(argv[2], "--check"))
    printf("%.3f %llu\n", ns, (unsigned long long)sink);
  else
    printf("%.0f\n", ns);
  return sink == UINT64_MAX ? 1 : 0;
}
