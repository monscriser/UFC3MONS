#!/usr/bin/env python3
"""1.13 AVX2: the PGO recompiled chunks again for x86-64-v3 (AVX2, FMA, BMI1/2, F16C, LZCNT, MOVBE).

Reads /mnt/e/ufc3mons-pgo/use/<variant>/commands.json (pgo_recomp.py), swaps any -march for -march=x86-64-v3 and
writes the objects to /mnt/e/ufc3mons-pgo/use-avx2/<variant>/. -ffp-model=strict stays: no FMA contraction, so the
guest's floating point results are the same as the compatibility build's. The switch-fix subfolders (win/, linux/)
are copied as they are (compatibility code in an AVX2 executable is safe).

Usage (WSL): python3 pgo_avx2.py linux-reborn linux-original [--jobs 8]
"""
import argparse
import json
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

USE = Path("/mnt/e/ufc3mons-pgo/use")
OUT = Path("/mnt/e/ufc3mons-pgo/use-avx2")


def command(entry, source_dir: Path, target_dir: Path):
    argv = [a for a in entry["argv"] if not a.startswith("-march=")]
    argv.insert(1, "-march=x86-64-v3")
    out = argv.index("-o") + 1
    argv[out] = str(target_dir / Path(argv[out]).relative_to(source_dir))
    return argv, entry.get("cwd") or "/"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("variants", nargs="+")
    parser.add_argument("--jobs", type=int, default=8)
    options = parser.parse_args()
    for variant in options.variants:
        source_dir, target_dir = USE / variant, OUT / variant
        target_dir.mkdir(parents=True, exist_ok=True)
        for sub in ("win", "linux"):
            if (source_dir / sub).is_dir():
                shutil.copytree(source_dir / sub, target_dir / sub, dirs_exist_ok=True)
        entries = json.loads((source_dir / "commands.json").read_text())
        jobs = [command(e, source_dir, target_dir) for e in entries]
        (target_dir / "commands.json").write_text(json.dumps(
            [{"obj": e["obj"], "argv": a, "cwd": c} for e, (a, c) in zip(entries, jobs)], indent=1))
        failed = []

        def run(job):
            argv, cwd = job
            obj = Path(argv[argv.index("-o") + 1])
            if obj.is_file() and obj.stat().st_size:
                return
            result = subprocess.run(argv, cwd=cwd, capture_output=True, text=True)
            if result.returncode:
                failed.append((obj.name, result.stderr[-2000:]))
                obj.unlink(missing_ok=True)
            else:
                print(f"{variant}: {obj.name}", flush=True)

        with ThreadPoolExecutor(options.jobs) as pool:
            list(pool.map(run, jobs))
        for name, error in failed:
            print(f"FAILED {variant} {name}:\n{error}", file=sys.stderr)
        print(f"{variant}: {len(jobs) - len(failed)}/{len(jobs)} objects in {target_dir}", flush=True)
        if failed:
            sys.exit(1)


if __name__ == "__main__":
    main()
