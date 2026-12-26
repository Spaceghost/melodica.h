#include "abi.h"

#include <stdint.h>
#include <stdio.h>
#include <time.h>

#ifndef LAB_LOOPS
#define LAB_LOOPS 300000u
#endif

static const char payload[] =
#include "../bench/payload.inc"
;

static volatile uint64_t sink;

int main(void) {
    const size_t loops = (size_t)LAB_LOOPS;
    size_t off = 0, len = 0;
    clock_t begin = clock();
    for (size_t i = 0; i < loops; ++i) {
        sink += (uint64_t)lab_find_string(payload, sizeof payload - 1, "audioURL", 8, &off, &len) + len;
        sink += (uint64_t)lab_find_string(payload, sizeof payload - 1, "trackToken", 10, &off, &len) + len;
        sink += (uint64_t)lab_find_string(payload, sizeof payload - 1, "artistName", 10, &off, &len) + len;
        sink += (uint64_t)lab_find_string(payload, sizeof payload - 1, "songTitle", 9, &off, &len) + len;
    }
    clock_t end = clock();
    const double ns = ((double)(end - begin) / CLOCKS_PER_SEC) * 1e9 /
                      ((double)loops * 4.0);
    printf("%.0f\n", ns);
    return sink == UINT64_MAX ? 1 : 0;
}
