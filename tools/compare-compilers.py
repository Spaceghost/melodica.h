#!/usr/bin/env python3
"""Compare compilers on the shipping C99 header. Does not select a release."""
import csv
import io
import os
from pathlib import Path
import re
from statistics import median
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
OUT = Path("build/compilers")
JOBS = ("lookup", "track", "login", "escape")
TRIALS = 7


def run(args):
    return subprocess.check_output(args, text=True).strip()


def compare(wasm):
    target = "wasm32" if wasm else "linux-x64"
    names = ["zig-cc", "ftlc"] if wasm else ["zig-cc", "ftlc", "gcc", "clang"]
    files = {name: OUT / (name + (".wasm" if wasm else "")) for name in names}
    samples = {name: {job: [] for job in ("build", *JOBS)} for name in names}
    checks = {}
    if wasm:
        api = re.findall(r"^MELODICA_API \w+ (\w+)\(", Path("dist/melodica.h").read_text(), re.M)
        flags = ["-std=c99", "-Os", "-DNDEBUG", "-I.", "-mexec-model=reactor",
                 *["-Wl,--export=" + name for name in api]]
        commands = {
            "zig-cc": ["zig", "cc", "-target", "wasm32-wasi", "-flto", "-Wl,--strip-all",
                       "-Wl,--export=__heap_base", *flags, "bindings/melodica.c"],
            "ftlc": ["ftlc-wasm32-wasi", "-j", "1", "--cache=off", *flags, "bench/ftlc-wasm.c"],
        }
    else:
        flags = ["-std=c99", "-O3", "-march=haswell", "-static", "-s", "-DNDEBUG", "-I."]
        gc = ["-ffunction-sections", "-fdata-sections", "-Wl,--gc-sections"]
        commands = {"zig-cc": ["zig", "cc", *gc], "ftlc": ["ftlc", "-j", "1", "--cache=off"],
                    "gcc": ["gcc", *gc], "clang": ["clang", *gc]}
        for name in names:
            commands[name] += flags
            test = OUT / ("test-" + name)
            run([*commands[name], "tests/conformance.c", "-o", test])
            run([test])
            commands[name] += ["bench/bench.c", "bench/impl.c"]

    # One warmup. Rotate the first compiler and reverse workload order each round.
    for i in range(TRIALS + 1):
        offset = i % len(names)
        for name in names[offset:] + names[:offset]:
            path = files[name]
            path.unlink(missing_ok=True)
            # Vary an unused define so an unchanged TU cannot hit a compiler cache.
            args = [*commands[name], f"-DMELODICA_BENCH_ROUND={i}", "-o", path]
            start = time.perf_counter_ns()
            run(args)
            ms = (time.perf_counter_ns() - start) / 1e6
            if i:
                samples[name]["build"].append(ms)
            if wasm:
                continue
            for job in JOBS if i % 2 else reversed(JOBS):
                ns, digest = run([path, job, "--check"]).split()
                if checks.setdefault(job, digest) != digest or not float(ns) > 0:
                    raise RuntimeError(f"{name} returned inconsistent results for {job}")
                if i:
                    samples[name][job].append(float(ns))

    if wasm:
        # Check both layouts and run in one Node process, alternating modules per trial.
        results = run(["node", "bench/wasm.mjs", "--ftlc"])
        for row in csv.DictReader(io.StringIO(results), delimiter="\t"):
            for job in JOBS:
                samples[row["name"]][job].append(float(row[job + "_ns"]))

    for name in names:
        times = samples[name]
        yield [target, name, f'{median(times["build"]):.2f}', files[name].stat().st_size,
               *[round(median(times[job])) for job in JOBS]]


if __name__ == "__main__":
    if sys.argv[1:] not in ([], ["--wasm"]):
        sys.exit("usage: python3 tools/compare-compilers.py [--wasm]")
    os.chdir(ROOT)
    OUT.mkdir(parents=True, exist_ok=True)
    rows = list(compare("--wasm" in sys.argv))
    writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    writer.writerow(["target", "compiler", "build_ms", "file_bytes", *[j + "_ns" for j in JOBS]])
    writer.writerows(rows)
    wins = {row[1]: 0 for row in rows}
    ties = 0
    for col, label in enumerate(("build", "bytes", *JOBS), start=2):
        best = min(float(row[col]) for row in rows)
        # Keep close results separate from outright wins.
        winners = [row[1] for row in rows if float(row[col]) <= best * 1.03]
        if len(winners) == 1:
            wins[winners[0]] += 1
        else:
            ties += 1
        print(label, *winners, file=sys.stderr)
    print("wins", *[f"{name}={count}" for name, count in wins.items()], f"ties={ties}", file=sys.stderr)
