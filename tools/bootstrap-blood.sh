#!/usr/bin/env bash
set -euo pipefail

ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
VERSION=0.0.23
case "$(uname -sm)" in
  "Linux x86_64")
    host=linux-x86_64
    sha=22bc7b4896607dfc0d69dab91db54416b94367b81646e77d12054f682866ec9a ;;
  "Linux aarch64")
    host=linux-arm64
    sha=d91624e00ac7560d213b17b6e0e44bd147710971a15a4fbd6985bf6efb506d7e ;;
  "Darwin arm64")
    host=macos-arm64
    sha=f211878a859e2c230a952092a10b07979783afc18d68ab321f4ea927c3e34355 ;;
  *)
    echo "No pinned Blood archive for $(uname -sm). Set BLOOD to a local compiler." >&2
    exit 2 ;;
esac

cache="$ROOT/.cache/blood/$VERSION-$host"
if [[ ! -x "$cache/blood" || ! -s "$cache/std-store/sysroot.k2" ]]; then
  mkdir -p "$ROOT/.cache/blood"
  tmp=$(mktemp -d "$ROOT/.cache/blood/install.XXXXXX")
  trap 'chmod -R u+w "$tmp" && rm -rf "$tmp"' EXIT
  archive="blood-$VERSION-$host.tar.gz"
  url="https://github.com/anomalyco/blood/releases/download/v$VERSION/$archive"
  curl -fsSL --retry 3 "$url" -o "$tmp/$archive"
  (
    cd "$tmp"
    if command -v sha256sum >/dev/null; then
      printf '%s  %s\n' "$sha" "$archive" | sha256sum -c - >&2
    else
      printf '%s  %s\n' "$sha" "$archive" | shasum -a 256 -c - >&2
    fi
    mkdir compiler
    tar -xzf "$archive" -C compiler
    test -x compiler/blood
    test -s compiler/std-store/sysroot.k2
    mv compiler "$cache"
  )
fi
printf '%s\n' "$cache/blood"
