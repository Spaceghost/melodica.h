#!/usr/bin/env bash
set -euo pipefail
ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT"

BLOOD=${BLOOD:-$(./tools/bootstrap-blood.sh)}
export BLOOD
clang=${BLOOD_CC:-clang}
common=(-std=c99 -I. -DMELODICA_EXTERNAL_IMPLEMENTATION '-DMELODICA_HEADER="build/blood/api.h"' tests/conformance.c)
libs=(-lm -ldl -pthread)

"$BLOOD" test
./tools/build-blood.sh melodica
./tools/amalgamate.sh /dev/null build/blood/api.h
"$clang" -O2 -Wall -Wextra -Werror -pedantic "${common[@]}" build/blood/melodica.a \
  "${libs[@]}" -o build/blood/test
build/blood/test

# Blood allows one sanitizer per archive. Instrument the C caller in both runs.
for mode in asan ubsan; do
  ./tools/build-blood.sh melodica "$mode"
  "$clang" -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer \
    "${common[@]}" "build/blood/melodica-$mode.a" "${libs[@]}" -o "build/blood/test-$mode"
  ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 "build/blood/test-$mode"
done

./tools/build-blood.sh lab
"$clang" -std=c99 -O2 -Wall -Wextra -Werror -pedantic -Ilab lab/conformance.c \
  build/blood/lab.a "${libs[@]}" -o build/blood/test-lab
build/blood/test-lab
