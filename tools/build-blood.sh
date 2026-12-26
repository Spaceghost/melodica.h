#!/usr/bin/env bash
set -euo pipefail
ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT"

package=${1:-melodica}
mode=${2:-release}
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
  *) echo "expected release, asan or ubsan" >&2; exit 2 ;;
esac

BLOOD=${BLOOD:-$(./tools/bootstrap-blood.sh)}
mkdir -p build/blood
"$BLOOD" build "$package" --emit staticlib --lto off "${flags[@]}" -o "$out"
