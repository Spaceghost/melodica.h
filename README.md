# melodica.h

A small, allocation-free C99 protocol library for Pandora-style JSON/REST clients, authored primarily in Nelua and shipped as one generated header.

```c
#define MELODICA_IMPLEMENTATION
#include "melodica.h"
```

The host owns HTTPS, CSRF cookies, auth-token persistence, storage, scheduling, and audio. `melodica.h` owns request bodies and response parsing machinery useful across hosts.

## Competitive implementation league

Permanent first-class competitors behind the same hot-path ABI:

- C99
- Nelua -> C99
- Zig native
- Zig -> C
- Odin through the official native compiler
- [Blood](https://github.com/anomalyco/blood) native

Tracked Odin compiler implementation:

- Codin (`graphitemaster/codin`) -> intended Odin-to-C backend. The pinned upstream compiler currently builds and parses our full lookup kernel in CI, but its public CLI does not yet expose C emission, so it does not receive a fabricated benchmark row. When C output exists, it becomes `odin-codin` beside official `odin` in the shared conformance/timing league.

Active challengers:

- Nim -> C
- Gambit Scheme -> C
- Spinel Ruby -> C (one-shot probation until it posts a real common-ABI result)
- Vala -> C (same probation rule)

A compiler does not stay merely because it can emit C. New backends get one serious common-ABI baseline and remain only if they are plausibly competitive on speed/size or expose an optimization we can realistically port.

Native winners set performance targets for the C99 implementations.

## Zero-copy protocol core

Tracks, stations, and login responses are offsets and lengths into the caller's original JSON buffer. Collection iterators walk playlist/station arrays without allocating a JSON tree. Request writers cover login, stations, playlist fragments, feedback, tired-song, narrative, track-started, playback-paused/sync, station details, and station feedback.

## Release bake-off

Five Nelua-authored C99 implementations compete on `master` behind one ABI. `tools/bakeoff.sh` runs `scan`, `hash`, `tiny`, `dispatch`, `probe` and native Blood through conformance, sanitizers and interleaved lookup and track benchmarks. The release score balances speed, object bytes and header bytes for the single-header candidates. The script cross-compiles the winner and promotes it to [dist/melodica.h](dist/melodica.h).

The [probe candidate](impl/probe/melodica.nelua) brings Blood's bounded key search and single-pass track parser to C99. The Nelua lookup lab uses [the same search](src/probe.nelua). The handwritten C entry implements the same strategy independently.

The release remains one dependency-free C99 header. Consumers do not need any of the benchmark toolchains.

### Which compiler wins?

The [compiler shootout](https://spacegho.st/use/melodica.h/#ftlc) builds that same header with FTLC, Zig cc, GCC and Clang. [Download the results](dist/COMPILERS.tsv) or [reproduce the comparison](bench/COMPILERS.md).

Zig cc won all four native operations against FTLC. FTLC built faster and produced the smallest static program. In WebAssembly, FTLC won three operations and built faster. Zig cc produced a smaller, import-free module and escaped JSON faster. The two compilers split the twelve measures 6–6.

### WebAssembly from the release header

The [live comparison](https://spacegho.st/use/melodica.h/#blood) runs the [C99 module](https://spacegho.st/melodica/app/melodica-core.wasm) and both Blood modules on editable JSON. It shows Wasm sizes and timings separately from the native shootouts. The [player](https://spacegho.st/melodica/app/) compiles the header's JSON writer into its own libpiano module and reads outgoing request fields directly from that module's memory.

Run `./tools/build-wasm.sh` with Zig 0.16.0 and Node.js to build and test `build/wasm/melodica-core.wasm`. CI publishes the module as `melodica-core-wasm`. It has no host imports. Call `_initialize()` once, reserve space starting at `__heap_base.value` and grow the exported memory as needed. See [the loader](tools/wasm.mjs) and [ABI tests](tests/wasm-abi.mjs) for examples.

After building both protocol modules, run `node bench/wasm.mjs` to compare their file sizes and median call times. The [Wasm results](dist/WASM.tsv) and [native results](dist/BENCHMARK.tsv) use the same track fixture.

## Blood implementation

[`impl/blood`](impl/blood/) implements the full protocol ABI. The [lookup lab](lab/blood/) calls the same string lookup through its own entry point.

```sh
./tools/test-blood.sh        # Blood tests and C conformance, including ASan and UBSan
./tools/build-blood.sh       # build/blood/melodica.a
./tools/build-blood.sh lab   # build/blood/lab.a
./tools/language-bakeoff.sh  # lab/BENCHMARK.tsv and lab/WINNER
./tools/bakeoff.sh           # dist/BENCHMARK.tsv and the C99 release
```

The Blood scripts require Clang 16+ and a 64-bit host. They download and verify Blood 0.0.23 into `.cache/blood` on Linux x86-64-v3, Linux arm64, or macOS arm64. Set `BLOOD` to use an existing compiler and `BLOOD_CC` to select Clang. On Ubuntu, install `clang lld libclang-rt-dev` for the focused tests. Both bake-offs also need their other language toolchains.

To link the native implementation on Linux, include `dist/melodica.h` with `MELODICA_IMPLEMENTATION` **undefined** and link `build/blood/melodica.a -lm -ldl -pthread`. The archive includes Blood's runtime. The JSON views and request writers use caller-owned memory.

### WebAssembly

Download the hosted [Blood protocol module](https://spacegho.st/melodica/app/melodica-blood.wasm) and [Blood lookup module](https://spacegho.st/melodica/app/melodica-blood-lab.wasm). The protocol and C99 modules implement the same 20 functions. Their initialization and memory allocation differ.

With `wasm-ld` on your path, build and test both freestanding modules with Node.js.

```sh
./tools/build-blood.sh melodica wasm   # build/blood/melodica.wasm
./tools/build-blood.sh lab wasm        # build/blood/lab.wasm
node tests/blood-wasm.mjs
```

The [bake-off workflow](.github/workflows/bakeoff.yml) publishes these files together as `melodica-blood-wasm`. Each exports its own memory and has no host imports. After instantiation call `__wasm_call_ctors()` once. Allocate with `blood_alloc(bytes, 16)`, obtain a fresh view of `memory.buffer` after allocation, and release with `blood_free(pointer, bytes)`. Keep the input alive while reading slices.

The [protocol declarations](include/melodica.h.head) use the wasm32 C layout. Pointers, `size_t` outputs, and cursors are 4 bytes. The track, station, and login views occupy 80, 44, and 36 bytes respectively. Track length remains a 64-bit unsigned integer at byte 64. Strings are raw JSON slices with UTF-8 byte offsets and lengths. See [the Node tests](tests/wasm-abi.mjs) for working calls to every export.

## Development rule

`master` is the integration branch. Comparative implementations coexist in-tree. The implementation lab is competitive-only: no backend survives indefinitely as a language-demo exhibit.

See [`DESIGN.md`](DESIGN.md), [`C99_EMITTERS.md`](C99_EMITTERS.md), and [`lab/`](lab/README.md).
