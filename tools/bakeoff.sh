#!/usr/bin/env bash
set -euo pipefail

ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT"

: "${ZIG:=zig}"
command -v "$ZIG" >/dev/null || { echo "zig is required" >&2; exit 2; }
NELUA=${NELUA:-$(./tools/bootstrap-nelua.sh)}

mkdir -p build/c build/headers build/bin build/metrics dist
: > build/metrics/raw.tsv
: > build/metrics/sizes.tsv

candidates=(scan hash tiny dispatch probe)
benchmarks=("${candidates[@]}" blood)
for name in "${candidates[@]}"; do
  echo "==> generating $name"
  NELUA_INIT="require('nelua.compactc').enable{static_asserts=false,export_declarations=false}" \
    "$NELUA" -r -c -o "build/c/$name.c" "impl/$name/melodica.nelua"
  ./tools/amalgamate.sh "build/c/$name.c" "build/headers/$name.h"

  header_define="-DMELODICA_HEADER=\"build/headers/$name.h\""
  echo "==> conformance $name"
  "$ZIG" cc -std=c99 -O2 -Wall -Wextra -Werror -pedantic -I. \
    "$header_define" \
    tests/conformance.c -o "build/bin/test-$name"
  "build/bin/test-$name" >/dev/null

  "$ZIG" cc -std=c99 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -I. \
    "$header_define" \
    tests/conformance.c -o "build/bin/sanitize-$name"
  ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 \
    "build/bin/sanitize-$name" >/dev/null

  echo "==> preparing benchmark $name"
  "$ZIG" cc -std=c99 -O3 -DNDEBUG -I. \
    "$header_define" \
    bench/bench.c bench/impl.c -o "build/bin/bench-$name"

  "$ZIG" cc -std=c99 -Os -DNDEBUG -I. \
    "$header_define" \
    -c tests/size.c -o "build/metrics/$name.o"
  obj_bytes=$(wc -c < "build/metrics/$name.o" | tr -d ' ')
  header_bytes=$(wc -c < "build/headers/$name.h" | tr -d ' ')
  printf '%s\t%s\t%s\n' "$name" "$obj_bytes" "$header_bytes" >> build/metrics/sizes.tsv
done

echo "==> conformance and sanitizers blood"
./tools/test-blood.sh
"$ZIG" cc -std=c99 -O3 -DNDEBUG -I. '-DMELODICA_HEADER="build/blood/api.h"' \
  bench/bench.c build/blood/melodica.a -lm -ldl -pthread -o build/bin/bench-blood

# Warm every binary before collecting numbers. More importantly, time candidates
# round-robin instead of finishing all seven trials for one candidate first.
# The starting candidate rotates each round, and lookup/track order alternates,
# spreading runner frequency and transient load across all implementations.
for name in "${benchmarks[@]}"; do
  : > "build/metrics/times-lookup-$name.txt"
  : > "build/metrics/times-track-$name.txt"
  "build/bin/bench-$name" lookup >/dev/null
  "build/bin/bench-$name" track >/dev/null
done

trials=7
count=${#benchmarks[@]}
for ((round=0; round<trials; round++)); do
  echo "==> benchmark round $((round+1))/$trials"
  for ((step=0; step<count; step++)); do
    idx=$(((round + step) % count))
    name=${benchmarks[$idx]}
    if ((round % 2 == 0)); then
      "build/bin/bench-$name" lookup >> "build/metrics/times-lookup-$name.txt"
      "build/bin/bench-$name" track >> "build/metrics/times-track-$name.txt"
    else
      "build/bin/bench-$name" track >> "build/metrics/times-track-$name.txt"
      "build/bin/bench-$name" lookup >> "build/metrics/times-lookup-$name.txt"
    fi
  done
done

median() { sort -n "build/metrics/times-$1-$2.txt" | sed -n '4p'; }

# Only C99 headers participate in the release score and its normalization.
for name in "${candidates[@]}"; do
  lookup_ns=$(median lookup "$name")
  track_ns=$(median track "$name")
  read -r _ obj_bytes header_bytes < <(awk -F '\t' -v n="$name" '$1==n {print $1, $2, $3}' build/metrics/sizes.tsv)
  printf '%s\t%s\t%s\t%s\t%s\n' "$name" "$lookup_ns" "$track_ns" "$obj_bytes" "$header_bytes" >> build/metrics/raw.tsv
done

# Performance remains 65% of the score, split between generic lookup and the
# higher-level whole-track operation users actually want.
awk -F '\t' '
  NR==1 { min_l=$2; min_t=$3; min_o=$4; min_h=$5 }
  { if($2<min_l)min_l=$2; if($3<min_t)min_t=$3; if($4<min_o)min_o=$4; if($5<min_h)min_h=$5; row[NR]=$0 }
  END {
    print "name\tlookup_ns\ttrack_ns\tobject_bytes\theader_bytes\tscore"
    for(i=1;i<=NR;i++) {
      split(row[i],a,"\t")
      score=.35*(a[2]/min_l)+.30*(a[3]/min_t)+.20*(a[4]/min_o)+.15*(a[5]/min_h)
      printf "%s\t%s\t%s\t%s\t%s\t%.6f\n",a[1],a[2],a[3],a[4],a[5],score
    }
  }
' build/metrics/raw.tsv > build/metrics/results.tsv

best=$(tail -n +2 build/metrics/results.tsv | sort -t $'\t' -k6,6n | head -n1 | cut -f1)
best_score=$(awk -F '\t' -v n="$best" '$1==n {print $6}' build/metrics/results.tsv)
winner=$best

if [[ -f dist/WINNER ]]; then
  current=$(head -n1 dist/WINNER | tr -d '[:space:]')
  current_score=$(awk -F '\t' -v n="$current" '$1==n {print $6}' build/metrics/results.tsv)
  if [[ -n "$current_score" && "$current" != "$best" ]]; then
    promote=$(awk -v b="$best_score" -v c="$current_score" 'BEGIN {print (b <= c*0.97) ? "yes" : "no"}')
    if [[ "$promote" != yes ]]; then winner=$current; fi
  fi
fi

# Report the native archive's object payload after the winner is final.
blood_bytes=$(ar p build/blood/melodica.a | wc -c | tr -d ' ')
printf 'blood\t%s\t%s\t%s\t-\t-\n' "$(median lookup blood)" "$(median track blood)" \
  "$blood_bytes" >> build/metrics/results.tsv

cp "build/headers/$winner.h" dist/melodica.h
printf '%s\n' "$winner" > dist/WINNER
cp build/metrics/results.tsv dist/BENCHMARK.tsv

for target in x86_64-linux-musl aarch64-linux-musl x86_64-windows-gnu wasm32-wasi; do
  "$ZIG" cc -target "$target" -std=c99 -Os -I. \
    -DMELODICA_HEADER=\"dist/melodica.h\" \
    -c tests/size.c -o "build/metrics/cross-${target//\//_}.o"
done

cat build/metrics/results.tsv
echo "winner: $winner"
