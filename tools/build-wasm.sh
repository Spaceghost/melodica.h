#!/usr/bin/env bash
# Build the same single header native clients receive, with a caller-owned heap.
set -euo pipefail
cd "$(dirname -- "${BASH_SOURCE[0]}")/.."
: "${ZIG:=zig}"
mkdir -p build/wasm
exports=()
while read -r name; do
  exports+=("-Wl,--export=$name")
done < <(awk '/^MELODICA_API / {sub(/\(.*/, "", $3); print $3}' dist/melodica.h)

"$ZIG" cc -target wasm32-wasi -mexec-model=reactor -std=c99 -Os -flto -DNDEBUG -I. \
  -Wl,--strip-all -Wl,--export=__heap_base "${exports[@]}" \
  bindings/melodica.c -o build/wasm/melodica-core.wasm
node tests/wasm.mjs build/wasm/melodica-core.wasm
