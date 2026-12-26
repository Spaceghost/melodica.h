# Competitive implementation lab

This is the common-ABI challenger league for `melodica.h` implementation ideas. It is not a compiler museum.

## Permanent entries

- C99
- Nelua -> C99
- Zig native
- Zig -> C
- Odin through the official native compiler
- Blood native

Codin is tracked separately under `lab/codin/`. It is an independent Odin-to-C compiler implementation, pinned and built in CI. Its current upstream CLI can parse our real lookup kernel but does not yet expose C emission, so it is not timed until it can produce the shared `lab_find_string` ABI artifact. At that point it joins as `odin-codin` rather than replacing official Odin.

## Active challengers

- Nim -> C
- Gambit Scheme -> C
- Spinel Ruby -> C (probation)
- Vala -> C (probation)

Every serious contender must implement the same `lab_find_string` ABI and pass the same malformed-JSON conformance cases. The shared C harness runs interleaved median-of-seven timing trials and records linked size and emitted-C size where applicable.

New implementations get one baseline attempt. They remain only if they are plausibly competitive on speed/size or reveal an optimization we can realistically transfer to a release candidate.

Run `./tools/language-bakeoff.sh` from the repository root with Zig 0.16.0, Odin, Clang, Nim, Gambit and its development headers installed. The script bootstraps the pinned Nelua and Blood compilers. The Blood archive exports `lab_find_string` through a small adapter over [the protocol lookup](../impl/blood/lookup.blood). Its linked size includes the native runtime and it emits zero bytes of C.

Native entries can win `lab/WINNER`. Only standalone C99 headers can win the release bake-off.

The Nelua entry shares its bounded key search with the `probe` header candidate. The handwritten C and Blood entries implement their own versions of that strategy. All three use the first capital of a camelCase field to narrow the search before checking the entire quoted key.
