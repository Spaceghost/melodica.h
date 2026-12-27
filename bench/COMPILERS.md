# C compiler shootout

The [recorded results](../dist/COMPILERS.tsv) compare the same [C99 header](../dist/melodica.h) on an Intel Core i7-9700K in an Ubuntu 24.04 Incus container. Each target has six measures. Lower values win. Values within 3% of the best share a tie.

| Measure | FTLC Linux | Zig cc Linux | GCC Linux | Clang Linux | FTLC Wasm | Zig cc Wasm |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Compile and link, ms | **18.70** | 340.41 | 654.40 | 339.17 | **33.91** | 399.91 |
| File, bytes | **24,448** | 701,408 | 710,640 | 723,008 | 48,559 | **10,499** |
| Mixed lookup, ns | 88 | 71 | 82 | **68** | **239** | 557 |
| Parse track, ns | 449 | 382 | 445 | **364** | **1,088** | 1,390 |
| Parse login, ns | 128 | 118 | **86** | 116 | **263** | 377 |
| Escape JSON, ns | 619 | 391 | **250** | 380 | 732 | **576** |

On Linux, FTLC, GCC and Clang each took two first places. Against just the current Zig cc toolchain, FTLC won 2 of 6 on Linux and 4 of 6 on Wasm. Counting only runtime, Zig cc leads 5–3 across the two targets. These timings cover the protocol core. They exclude network activity, media decoding and playback.

## Run it

Use Linux x86-64 with Haswell instructions, Python 3, static C libraries, [FTLC 0.4.26](https://github.com/rysana-os/ftlc/tree/0.4.26), Zig 0.16.0, GCC 13.3 and Clang 20. The recorded Clang was LLVM revision `322eb1a92e6d4266184060346616fa0dbe39e731` from emsdk 3.1.74. Run from the repository root. Choose one available CPU in place of 3.

```sh
taskset -c 3 python3 tools/compare-compilers.py
taskset -c 3 python3 tools/compare-compilers.py --wasm
```

The second command uses Node 22.24.0 with `process.threadCpuUsage()` and the separate `ftlc-wasm32-wasi` compiler. Build that executable with the installed Linux FTLC in a clean [0.4.26 checkout](https://github.com/rysana-os/ftlc/blob/0.4.26/docs/build.md#other-targets).

```sh
set -e
gen=build/gen/wasm32-wasi
mkdir -p "$gen"
ftlc -std=c++23 -O3 src/tools/mkembed.cpp -o build/mkembed
build/mkembed src "$gen" wasm32-wasi
ftlc -std=c++23 -O3 -DFTL_ARCH_WASM32 -DFTL_OS_WASI -Isrc -I"$gen" src/tools/mkimage.cpp -o build/mkimage-wasm
build/mkimage-wasm "$gen/libimage.bin" "$gen/libimage_embed.cpp"
ftlc -std=c++23 -O3 -Wall -Wextra -Wno-unused-parameter -DFTL_ARCH_WASM32 -DFTL_OS_WASI -Isrc -I"$gen" src/unity.cpp -static -o build/ftlc-wasm32-wasi
export PATH="$PWD/build:$PATH"
```

## How to read the results

- Each median covers seven rounds after warmup. Compiler order rotates and workload order alternates. Build times include process startup, compilation and linking to a fresh output on tmpfs. Each round changes an unused define. FTLC uses one compiler thread with its result cache off. System libraries and toolchains are warm.
- Linux builds use C99, `-O3 -march=haswell -static -s` and dead code removal. Each compiler must pass [conformance](../tests/conformance.c) and produce matching workload checksums. File size includes the linked runtime and benchmark. FTLC supplies its own libc. Its relocatable object contains compiler data, so object bytes would misrepresent the cost.
- Native timings use process CPU time. Wasm timings use Node’s main-thread CPU time including calls into the module. Both use the [track fixture](payload.inc), five lookups per iteration and the same login and escape inputs. Compare columns within a target. Earlier Blood measurements ran on different machines.
- Both reactors use `-Os` and pass the [same layout and output checks](../tests/wasm-abi.mjs). FTLC’s [experimental wasm32 target](https://github.com/rysana-os/ftlc/blob/0.4.26/docs/targets/wasm.md) uses eight-byte lengths and i64 pointer arguments. A [C adapter](ftlc-wasm.c) preserves the four-byte Melodica fields. [Node supplies WASI](ftlc-wasm.mjs) for 28 imports and prepares pointer values before timing. Zig cc with LTO produced the exact import-free module used in the [live comparison](https://spacegho.st/use/melodica.h/#blood). The player has no WASI runtime.
