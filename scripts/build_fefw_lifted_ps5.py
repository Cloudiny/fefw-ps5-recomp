#!/usr/bin/env python3
# fefw-ps5-recomp — Cross-compile lifted FEFW C++20 module shards for PS5 (x86_64-sie-ps5).
# SPDX-License-Identifier: GPL-3.0-or-later
"""Compile lifted C++20 shards into resumable PS5 static archives (libfefw_<mod>.a)."""

from __future__ import annotations

import argparse
import concurrent.futures
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
SDK_ROOT = (PROJECT_ROOT / "third_party" / "ps5-sdk").resolve()
UPSTREAM = PROJECT_ROOT / "third_party" / "upstream"
MODULES = ("rtld", "subsdk2", "subsdk0", "subsdk1", "sdk", "main")


def compile_one(
    clang: Path,
    sysroot: Path,
    src: Path,
    obj: Path,
    mod_dir: Path,
    recomp_inc: Path,
) -> tuple[Path, bool, str]:
    if obj.is_file() and obj.stat().st_mtime >= src.stat().st_mtime and obj.stat().st_size > 0:
        return (src, True, "cached")
    obj.parent.mkdir(parents=True, exist_ok=True)
    tmp = obj.with_suffix(".o.tmp")
    cmd = [
        str(clang),
        "-x", "c++",
        "-std=c++20",
        "-target", "x86_64-sie-ps5",
        "-isysroot", str(sysroot),
        "-I", str(sysroot / "target" / "include" / "c++" / "v1"),
        "-I", str(sysroot / "target" / "include"),
        "-I", str(recomp_inc),
        "-I", str(mod_dir),
        "-DNX_NOESCAPE_CTX",
        "-DNX_INLINE_INDIRECT",
        "-DNDEBUG",
        "-Os",
        "-mfma",
        "-mcx16",
        "-fno-strict-aliasing",
        "-ffp-contract=off",
        "-fno-exceptions",
        "-fno-rtti",
        "-fno-asynchronous-unwind-tables",
        "-fno-unwind-tables",
        "-fvisibility=hidden",
        "-femulated-tls",
        "-Wno-everything",
        "-c", str(src),
        "-o", str(tmp),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        if tmp.exists():
            tmp.unlink()
        return (src, False, (res.stderr or res.stdout)[-800:])
    os.replace(tmp, obj)
    return (src, True, "built")


def _read_mem_available_mib(meminfo_path: Path = Path("/proc/meminfo")) -> int | None:
    """Return live Linux MemAvailable in MiB (or MemFree+Buffers+Cached fallback)."""
    try:
        text = meminfo_path.read_text(encoding="ascii", errors="ignore")
    except OSError:
        return None
    vals: dict[str, int] = {}
    for line in text.splitlines():
        parts = line.split()
        if len(parts) >= 2 and parts[0].endswith(":"):
            try:
                vals[parts[0][:-1]] = int(parts[1])
            except ValueError:
                pass
    if "MemAvailable" in vals:
        return vals["MemAvailable"] // 1024
    if "MemFree" in vals:
        kib = vals["MemFree"] + vals.get("Buffers", 0) + vals.get("Cached", 0)
        return kib // 1024
    return None


def default_jobs(
    budget_mib: int = 768,
    reserve_mib: int = 1024,
    *,
    meminfo_path: Path = Path("/proc/meminfo"),
    cpu_count: int | None = None,
) -> int:
    """Compute parallel clang worker count from live post-codegen MemAvailable (Rule 12c)."""
    cpus = max(1, cpu_count if cpu_count is not None else (os.cpu_count() or 4))
    avail_mib = _read_mem_available_mib(meminfo_path)
    if avail_mib is None:
        return max(1, cpus - 2) if cpus > 2 else cpus
    usable_mib = max(0, avail_mib - reserve_mib)
    mem_cap = max(1, usable_mib // max(1, budget_mib))
    return max(1, min(cpus, mem_cap))


def order_sources_lpt(srcs: list[Path]) -> list[Path]:
    """Longest-Processing-Time-first ordering: schedule largest .cpp shards first (Rule 12c)."""
    return sorted(
        srcs,
        key=lambda p: (-(p.stat().st_size if p.is_file() else 0), p.name),
    )


def _resolve_sdk(cli_sdk: Path | None) -> Path:
    if cli_sdk is not None and (cli_sdk.expanduser() / "kit" / "kit.json").is_file():
        return cli_sdk.expanduser().resolve()
    for env_key in ("FEFW_PS5_SDK_SRC", "PS5_SDK_SRC"):
        val = os.environ.get(env_key, "").strip()
        if val and (Path(val).expanduser() / "kit" / "kit.json").is_file():
            return Path(val).expanduser().resolve()
    if (SDK_ROOT / "kit" / "kit.json").is_file():
        return SDK_ROOT
    home_kit = Path.home() / "ps5-kit"
    if (home_kit / "kit" / "kit.json").is_file():
        return home_kit.resolve()
    return cli_sdk.expanduser().resolve() if cli_sdk is not None else SDK_ROOT


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--lift-dir", type=Path, required=True, help="Directory with rtld/, sdk/, main/, ...")
    ap.add_argument("--out-dir", type=Path, required=True, help="Directory for .o and libfefw_<mod>.a")
    ap.add_argument("--sdk-dir", type=Path, default=None, help="PS5 Homebrew SDK root (ps5-kit)")
    ap.add_argument(
        "--jobs",
        type=int,
        default=0,
        help="Parallel clang jobs (0 = auto from live MemAvailable per Rule 12c)",
    )
    args = ap.parse_args()
    jobs = args.jobs if args.jobs and args.jobs > 0 else default_jobs()

    sdk_root = _resolve_sdk(args.sdk_dir)
    clang = sdk_root / "tools" / "bin" / "clang"
    ar_bin = sdk_root / "tools" / "bin" / "llvm-ar"
    ar = str(ar_bin) if ar_bin.is_file() else (shutil.which("llvm-ar") or shutil.which("ar") or "ar")
    sysroot = sdk_root / "kit" / "sdk"
    recomp_inc = UPSTREAM / "recomp" / "include"

    t0 = time.monotonic()
    for mod in MODULES:
        mod_dir = args.lift_dir / mod
        srcs = sorted(mod_dir.glob("c_*.cpp")) + sorted(mod_dir.glob("module_*.cpp"))
        if not srcs:
            print(f"ERROR: no lifted sources in {mod_dir}", file=sys.stderr)
            return 1
        obj_dir = args.out_dir / "obj" / mod
        objs = [obj_dir / (s.stem + ".o") for s in srcs]
        # Schedule largest shards first (LPT) while keeping deterministic archive member order in `objs`.
        lpt_pairs = [(s, obj_dir / (s.stem + ".o")) for s in order_sources_lpt(srcs)]
        mt0 = time.monotonic()
        built = cached = failed = 0
        with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as ex:
            futs = [
                ex.submit(compile_one, clang, sysroot, s, o, mod_dir, recomp_inc)
                for s, o in lpt_pairs
            ]
            for fut in concurrent.futures.as_completed(futs):
                src, ok, state = fut.result()
                if not ok:
                    failed += 1
                    print(f"[FAIL] {mod}/{src.name}: {state}", file=sys.stderr, flush=True)
                elif state == "cached":
                    cached += 1
                else:
                    built += 1
        if failed:
            print(f"ERROR: {failed} compile failures in {mod}", file=sys.stderr)
            return 1
        lib_path = args.out_dir / f"libfefw_{mod}.a"
        tmp_lib = lib_path.with_suffix(".a.tmp")
        if tmp_lib.exists():
            tmp_lib.unlink()
        subprocess.run([str(ar), "rcs", str(tmp_lib), *[str(o) for o in objs]], check=True)
        os.replace(tmp_lib, lib_path)
        mb = lib_path.stat().st_size / (1024 * 1024)
        print(
            f"[ok] {mod:7s}: {len(srcs):3d} TUs (built={built}, cached={cached}) -> {lib_path.name} ({mb:.1f} MiB) in {time.monotonic() - mt0:.1f}s",
            flush=True,
        )
    print(f"[DONE] All 6 PS5 lifted archives built in {time.monotonic() - t0:.1f}s", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
