#!/usr/bin/env python3
"""
Pack a SpirvHarness shader cache directory (results.tsv + <hash>.spv) into a single
nxrt NXSPACK1 preload pack (<dir>.preload.pack) for instant single-file PS5 loading.

Layout matches third_party/upstream/runtime/src/gfx/nvn/nvn_shaders.cpp:1055-1153.
"""
from __future__ import annotations

import argparse
import struct
import time
from pathlib import Path

try:
    from compression import zstd as _py_zstd  # Python 3.14+ stdlib
    def zstd_compress(data: bytes, level: int = 6) -> bytes:
        return _py_zstd.compress(data, level=level)
except ImportError:
    import zstandard as _zstd
    _cctx = _zstd.ZstdCompressor(level=6)
    def zstd_compress(data: bytes, level: int = 6) -> bytes:
        return _cctx.compress(data)


def fnv1a64(data: bytes) -> int:
    h = 0xCBF29CE484222325
    for b in data:
        h ^= b
        h = (h * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


def pack_shaders(cache_dir: Path, out_pack: Path, level: int = 6) -> None:
    t0 = time.time()
    tsv_path = cache_dir / "results.tsv"
    if not tsv_path.is_file():
        raise SystemExit(f"results.tsv not found in {cache_dir}")

    raw = tsv_path.read_bytes()
    entries: list[tuple[bytes, int, int, int, int]] = []  # (hash16, line_hash, offset, csize, usize)
    total_raw = 0
    total_comp = 0
    missing = 0

    out_pack.parent.mkdir(parents=True, exist_ok=True)
    with out_pack.open("wb") as out:
        out.write(b"\x00" * 32)  # PackHeader placeholder
        cur = 32

        pos = 0
        n = len(raw)
        while pos < n:
            nl = raw.find(b"\n", pos)
            if nl == -1:
                nl = n
            line = raw[pos:nl]
            if line.endswith(b"\r"):
                line = line[:-1]
            pos = nl + 1
            if not line or line.startswith(b"hash\t"):
                continue
            tab = line.find(b"\t")
            if tab != 16:
                continue
            h16 = line[:16]
            spv_path = cache_dir / f"{h16.decode('ascii')}.spv"
            if not spv_path.is_file():
                missing += 1
                continue
            spv = spv_path.read_bytes()
            if not spv or (len(spv) % 4) != 0:
                missing += 1
                continue
            comp = zstd_compress(spv, level=level)
            out.write(comp)
            entries.append((h16, fnv1a64(line), cur, len(comp), len(spv)))
            cur += len(comp)
            total_raw += len(spv)
            total_comp += len(comp)

        index_offset = cur
        for h16, lh, off, csz, usz in entries:
            out.write(struct.pack("<16sQQII", h16, lh, off, csz, usz))

        hdr = struct.pack("<8sIIQQ", b"NXSPACK1", 1, len(entries), index_offset, 0)
        assert len(hdr) == 32
        out.seek(0)
        out.write(hdr)

    print(
        f"[shader_pack] DONE: {out_pack} ({len(entries)} shaders, missing={missing}, "
        f"{total_raw / 1048576:.1f} MiB -> {total_comp / 1048576:.1f} MiB) in {time.time() - t0:.1f}s",
        flush=True,
    )


def main() -> int:
    ap = argparse.ArgumentParser(description="Pack SpirvHarness cache into NXSPACK1 preload pack.")
    ap.add_argument("--cache-dir", type=Path, required=True)
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--level", type=int, default=6)
    args = ap.parse_args()
    pack_shaders(args.cache_dir, args.out, args.level)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
