#!/usr/bin/env bash
set -euo pipefail
ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT"

package=${1:-melodica}
mode=${2:-release}
target=(--emit staticlib --lto off)
case "$package" in
  melodica|lab) ;;
  *) echo "expected melodica or lab" >&2; exit 2 ;;
esac
case "$mode" in
  release)
    flags=(--release --opt 3 --rt-prefix "${package}_rt")
    out="build/blood/$package.a" ;;
  asan|ubsan)
    # Leave sanitizer runtime symbols untouched by the static library prefixer.
    flags=(--opt 1 "--$mode")
    out="build/blood/$package-$mode.a" ;;
  wasm)
    target=(--emit cdylib --target wasm32-unknown-unknown --lto thin)
    flags=(--release --opt 3)
    out="build/blood/$package.wasm" ;;
  *) echo "expected release, asan, ubsan or wasm" >&2; exit 2 ;;
esac

BLOOD=${BLOOD:-$(./tools/bootstrap-blood.sh)}
mkdir -p build/blood
"$BLOOD" build "$package" "${target[@]}" "${flags[@]}" -o "$out"
