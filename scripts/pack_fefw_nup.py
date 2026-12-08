#!/usr/bin/env python3
"""
Pack an unpacked Switch / Switch 2 RomFS directory into a single uncompressed .nup
package readable natively by nxrt::nup::open() / fs_romfs.cpp (zero loose files on PS5).

Format matches third_party/upstream/runtime/src/loader/nup.cpp (NUP v1, TOC v1).
"""
from __future__ import annotations

import argparse
import os
import struct
import sys
import time
from pathlib import Path

ALIGN = 4096
NO_DIR = 0xFFFFFFFF


def pack_romfs_to_nup(romfs_dir: Path, out_nup: Path, version: int = 131072) -> None:
    t0 = time.time()
    romfs_dir = romfs_dir.resolve()
    if not romfs_dir.is_dir():
        raise SystemExit(f"RomFS directory not found: {romfs_dir}")

    # Collect directory tree in deterministic sorted order.
    # dirs[i] = {"name": str, "child_dirs": [dir_id], "child_files": [file_id]}
    dirs: list[dict] = [{"name": "romfs", "child_dirs": [], "child_files": []}]
    files: list[dict] = []  # {"name": str, "src_path": Path, "size": int, "offset": int}

    def scan_dir(path: Path, dir_id: int) -> None:
        entries = sorted(os.scandir(path), key=lambda e: e.name.encode("utf-8"))
        for e in entries:
            if e.is_dir(follow_symlinks=False):
                cid = len(dirs)
                dirs.append({"name": e.name, "child_dirs": [], "child_files": []})
                dirs[dir_id]["child_dirs"].append(cid)
                scan_dir(Path(e.path), cid)
            elif e.is_file(follow_symlinks=False):
                fid = len(files)
                st = e.stat(follow_symlinks=False)
                files.append({
                    "name": e.name,
                    "src_path": Path(e.path),
                    "size": st.st_size,
                    "offset": 0,
                })
                dirs[dir_id]["child_files"].append(fid)

    print(f"[nup] scanning {romfs_dir} ...", flush=True)
    scan_dir(romfs_dir, 0)
    total_bytes = sum(f["size"] for f in files)
    print(
        f"[nup] found {len(files)} files in {len(dirs)} dirs "
        f"({total_bytes / (1024**3):.2f} GiB) in {time.time() - t0:.1f}s",
        flush=True,
    )

    out_nup.parent.mkdir(parents=True, exist_ok=True)
    t_write = time.time()
    written_bytes = 0
    buf_size = 4 * 1024 * 1024
    last_log = t_write

    with out_nup.open("wb") as out:
        # Reserve 0x80 superblock
        out.write(b"\x00" * 0x80)
        cur = 0x80

        for idx, f in enumerate(files):
            sz = f["size"]
            if sz > 0:
                pad = (ALIGN - (cur % ALIGN)) % ALIGN
                if pad:
                    out.write(b"\x00" * pad)
                    cur += pad
                f["offset"] = cur
                with f["src_path"].open("rb") as src:
                    while True:
                        chunk = src.read(buf_size)
                        if not chunk:
                            break
                        out.write(chunk)
                cur += sz
                written_bytes += sz
            else:
                f["offset"] = 0

            now = time.time()
            if (idx + 1) % 25000 == 0 or (now - last_log) >= 10.0:
                rate = written_bytes / max(now - t_write, 1e-6) / (1024**2)
                print(
                    f"[nup] {idx + 1}/{len(files)} files "
                    f"({written_bytes / (1024**3):.2f}/{total_bytes / (1024**3):.2f} GiB, {rate:.0f} MiB/s)",
                    flush=True,
                )
                last_log = now

        # Align TOC to 4 KiB
        pad = (ALIGN - (cur % ALIGN)) % ALIGN
        if pad:
            out.write(b"\x00" * pad)
            cur += pad
        toc_off = cur

        # Build string pool + records
        pool = bytearray()
        name_cache: dict[str, tuple[int, int]] = {}

        def intern(name: str) -> tuple[int, int]:
            hit = name_cache.get(name)
            if hit is not None:
                return hit
            b = name.encode("utf-8")
            off = len(pool)
            pool.extend(b)
            res = (off, len(b))
            name_cache[name] = res
            return res

        num_pkgs = 1
        num_dirs = len(dirs)
        num_files = len(files)

        children: list[int] = []
        dir_recs = bytearray()
        for d in dirs:
            noff, nlen = intern(d["name"])
            first = len(children)
            for cid in d["child_dirs"]:
                children.append(cid)
            for fid in d["child_files"]:
                children.append(num_dirs + fid)
            count = len(children) - first
            # Dir record: 0x18 bytes (u32 name_off, u32 name_len, u32 first_child, u32 child_count, u64 reserved)
            dir_recs.extend(struct.pack("<IIIIQ", noff, nlen, first, count, 0))

        file_recs = bytearray()
        for f in files:
            noff, nlen = intern(f["name"])
            # File record: 0x50 bytes
            # 0x00: u32 name_off, u32 name_len
            # 0x08: u64 size
            # 0x10: u64 offset
            # 0x18: u64 stored_size
            # 0x20..0x3F: 32 bytes hash/reserved (zero)
            # 0x40: u8 codec (0 = stored) + 15 bytes padding
            file_recs.extend(struct.pack("<IIQQQ32sB15s", noff, nlen, f["size"], f["offset"], f["size"], b"\x00" * 32, 0, b"\x00" * 15))

        child_bytes = struct.pack(f"<{len(children)}I", *children) if children else b""

        # Package record: 0x40 bytes
        # 0x00..0x0B: reserved/id (12 bytes)
        # 0x0C: u32 exe_dir (NO_DIR)
        # 0x10: u32 rom_dir (0)
        # 0x14: u32 version
        # 0x18: u8 kind (1 = update)
        # 0x19..0x3F: reserved (39 bytes)
        pkg_rec = struct.pack("<12sIIIB39s", b"\x00" * 12, NO_DIR, 0, version, 1, b"\x00" * 39)

        pool_at = 0x30 + len(pkg_rec) + len(dir_recs) + len(file_recs) + len(child_bytes)
        pool_n = len(pool)

        # TOC header: 0x30 bytes
        # 0x00: "TOC\x01"
        # 0x04: u32 num_pkgs
        # 0x08: u64 num_dirs
        # 0x10: u64 num_files
        # 0x18: u64 pool_at
        # 0x20: u64 pool_n
        # 0x28: u64 reserved
        toc_hdr = struct.pack("<4sIQQQQQ", b"TOC\x01", num_pkgs, num_dirs, num_files, pool_at, pool_n, 0)

        out.write(toc_hdr)
        out.write(pkg_rec)
        out.write(dir_recs)
        out.write(file_recs)
        out.write(child_bytes)
        out.write(pool)

        toc_size = len(toc_hdr) + len(pkg_rec) + len(dir_recs) + len(file_recs) + len(child_bytes) + len(pool)
        file_size = toc_off + toc_size

        # Patch 0x80 superblock
        # 0x00: "NUP\x01", 0x04: u32 0
        # 0x08: u64 toc_off, 0x10: u64 toc_size
        # 0x18..0x3F: 40 bytes reserved
        # 0x40: u64 file_size
        # 0x48: u32 reserved, 0x4C: u32 flags (0)
        # 0x50..0x7F: 48 bytes reserved
        sb = struct.pack("<4sIQQ40sQII48s", b"NUP\x01", 0, toc_off, toc_size, b"\x00" * 40, file_size, 0, 0, b"\x00" * 48)
        assert len(sb) == 0x80
        out.seek(0)
        out.write(sb)

    print(
        f"[nup] DONE: {out_nup} ({file_size / (1024**3):.2f} GiB, "
        f"TOC={toc_size / (1024**2):.1f} MiB, {num_files} files) in {time.time() - t0:.1f}s",
        flush=True,
    )


def main() -> int:
    ap = argparse.ArgumentParser(description="Pack RomFS directory into a single uncompressed .nup for PS5.")
    ap.add_argument("--romfs", type=Path, required=True)
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--version", type=int, default=131072)
    args = ap.parse_args()
    pack_romfs_to_nup(args.romfs, args.out, args.version)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
