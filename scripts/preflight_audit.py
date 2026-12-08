#!/usr/bin/env python3
# ps5-switch-recomp-template — Self-contained Switch 1 / Switch 2 viability & FMEM preflight auditor.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Audit any unpacked Switch 1/2 dump OR .nup/.nx/.xci/.nsp container BEFORE writing port code.

Reports 64-bit status, Title ID, NSO0 decompressed .text size vs PS5 FMEM budget (720 MiB vs 1 GiB),
graphics API (NVN1 Maxwell vs NVN2 Ampere vs Vulkan), engine hints, and recommended Scenario (A/B/C).
Zero external repo scripts required for .nup/.nx inspection.
"""

from __future__ import annotations

import argparse
import json
import os
import struct
import sys
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
if str(PROJECT_ROOT) not in sys.path:
    sys.path.insert(0, str(PROJECT_ROOT))

from builder.game_source import resolve_game_source  # noqa: E402


def parse_npdm(npdm_path: Path) -> dict[str, object]:
    """Parse Nintendo Switch main.npdm META header (title name, 64-bit flag, ACI0 program ID)."""
    data = npdm_path.read_bytes()
    if len(data) < 0x80 or data[:4] != b"META":
        return {"valid": False, "error": "Invalid META magic"}
    flags = data[0x0C]
    is_64bit = bool(flags & 0x01)
    title_name = data[0x20:0x30].split(b"\x00", 1)[0].decode("utf-8", "replace")
    aci0_off, _ = struct.unpack_from("<II", data, 0x70)
    program_id = None
    if aci0_off + 0x18 <= len(data) and data[aci0_off : aci0_off + 4] == b"ACI0":
        program_id = f"{struct.unpack_from('<Q', data, aci0_off + 0x10)[0]:016x}"
    return {
        "valid": True,
        "is_64bit": is_64bit,
        "title_name": title_name,
        "program_id": program_id,
        "flags": f"0x{flags:02x}",
    }


def scan_nso_markers(exefs_dir: Path, romfs_dir: Path | None = None) -> dict[str, object]:
    """Inspect NSO0 headers, decompressed .text sizes, ZBIC, NVN1/NVN2, DLSS/CUDA, and engine signatures."""
    modules: list[dict[str, object]] = []
    markers = {
        "nvn2_switch2": False,
        "nvn1_switch1": False,
        "zbic_compressed": False,
        "dlss_subsdk": False,
        "cuda_subsdk": False,
        "nintendoware": False,
        "unity": False,
        "unreal": False,
        "nintendo_module_system": False,
        "ffmpeg_or_vpx_movie": False,
    }
    total_text_bytes = 0
    for p in sorted(exefs_dir.iterdir()):
        if not p.is_file() or p.name == "main.npdm":
            continue
        blob = p.read_bytes()
        is_nso = blob[:4] == b"NSO0" and len(blob) >= 0x64
        text_size = struct.unpack_from("<I", blob, 0x18)[0] if is_nso else 0
        flags = struct.unpack_from("<I", blob, 0x0C)[0] if is_nso else 0
        mod_name = ""
        is_zbic = False
        if is_nso:
            total_text_bytes += text_size
            mn_off = struct.unpack_from("<I", blob, 0x1C)[0]
            mn_sz = struct.unpack_from("<I", blob, 0x2C)[0]
            if mn_off + mn_sz <= len(blob) and mn_sz <= 128:
                mod_name = blob[mn_off : mn_off + mn_sz].decode("utf-8", "replace").strip("\x00")
            t_off = struct.unpack_from("<I", blob, 0x10)[0]
            if t_off + 4 <= len(blob) and blob[t_off : t_off + 4] == b"ZBIC":
                is_zbic = True
                markers["zbic_compressed"] = True
        modules.append(
            {
                "name": p.name,
                "module_name": mod_name,
                "size_bytes": len(blob),
                "text_bytes": text_size,
                "is_nso0": is_nso,
                "flags": f"0x{flags:x}" if is_nso else None,
                "zbic": is_zbic,
            }
        )
        low = blob.lower()
        is_dlss = mod_name.lower() == "dlss" or b"DLSS-" in blob
        is_cuda = mod_name.lower() == "cuda" or b"nvnCUDAInteropFunction" in blob
        if is_dlss:
            markers["dlss_subsdk"] = True
        if is_cuda:
            markers["cuda_subsdk"] = True
        if b"nvn2" in low or b"nin_ounce" in low or is_zbic or is_dlss:
            markers["nvn2_switch2"] = True
        if b"nvnBootstrapLoader" in blob or b"libnvn" in blob:
            markers["nvn1_switch1"] = True
        # Skip DLSS/CUDA weight blobs when scanning for engine markers (avoids false positives on 3-byte substrings).
        if not is_dlss and not is_cuda:
            if b"UnityEngine" in blob or b"il2cpp" in blob:
                markers["unity"] = True
            if b"UnrealEngine" in blob or b"UE4Game" in blob or b"UE5Game" in blob or b"FEngineLoop" in blob:
                markers["unreal"] = True
            if b"NintendoWare" in blob or b"nn::g3d" in blob or b"nn::ui2d" in blob or b"nn::atk" in blob:
                markers["nintendoware"] = True
            if b"nn::os::" in blob or b"sead::" in blob or b"agl::" in blob:
                markers["nintendo_module_system"] = True
        if mod_name.lower() == "movie" or b"movie::Decoder" in blob or b"VP9" in blob or b"opus_decode" in blob:
            markers["ffmpeg_or_vpx_movie"] = True

    romfs_stats: dict[str, object] = {"present": False}
    if romfs_dir is not None and romfs_dir.is_dir():
        romfs_stats["present"] = True
        file_count = 0
        bfsha_count = 0
        iostore_count = 0
        webm_count = 0
        opus_count = 0
        for _root, _dirs, files in os.walk(romfs_dir):
            file_count += len(files)
            for fname in files:
                name_low = fname.lower()
                if name_low.endswith((".bfsha", ".bfsha.zst", ".bfsar", ".bffnt", ".bffnt.zst")):
                    bfsha_count += 1
                elif name_low.endswith((".utoc", ".ucas", ".pak")):
                    iostore_count += 1
                elif name_low.endswith(".webm"):
                    webm_count += 1
                elif name_low.endswith(".opus"):
                    opus_count += 1
        if bfsha_count > 0:
            markers["nintendoware"] = True
        if iostore_count > 0:
            markers["unreal"] = True
        if webm_count > 0:
            markers["ffmpeg_or_vpx_movie"] = True
        romfs_stats.update(
            {
                "file_count": file_count,
                "nintendoware_assets": bfsha_count,
                "iostore_or_pak_assets": iostore_count,
                "webm_count": webm_count,
                "opus_count": opus_count,
            }
        )

    return {
        "modules": modules,
        "total_text_bytes": total_text_bytes,
        "total_text_mib": round(total_text_bytes / (1024 * 1024), 2),
        "markers": markers,
        "romfs": romfs_stats,
    }


def audit_source(
    source: Path,
    *,
    work_dir: Path,
    upstream_root: Path | None = None,
    keys_path: Path | None = None,
) -> dict[str, object]:
    dump_dir = resolve_game_source(
        source,
        work_dir=work_dir,
        upstream_root=upstream_root,
        keys_path=keys_path,
        log_cb=print,
    )
    exefs = dump_dir / "exefs"
    romfs = dump_dir / "romfs"
    if not exefs.is_dir():
        updates = dump_dir / "updates"
        if updates.is_dir():
            cands = sorted(
                (d for d in updates.iterdir() if d.is_dir() and (d / "exefs").is_dir()),
                key=lambda d: int(d.name) if d.name.isdigit() else -1,
            )
            if cands:
                exefs = cands[-1] / "exefs"
                romfs = cands[-1] / "romfs"
    npdm = parse_npdm(exefs / "main.npdm") if (exefs / "main.npdm").is_file() else {"valid": False}
    nso = scan_nso_markers(exefs, romfs_dir=romfs if romfs.is_dir() else None)

    verdict = "HIGH_VIABILITY"
    scenario = "Scenario A (Monolithic platform/platform.h)"
    notes: list[str] = []
    if not npdm.get("is_64bit"):
        verdict = "BLOCKED_32BIT"
        notes.append("Binary is 32-bit ARMv7; AArch64 static lifter requires 64-bit Switch binaries.")
    else:
        notes.append("64-bit AArch64 confirmed (compatible with AArch64->C/C++20 static lifter).")

    text_mib = float(nso.get("total_text_mib", 0.0))
    if text_mib > 80.0:
        notes.append(
            f"Large AArch64 .text ({text_mib} MiB): relocate CODE_BASE=0x40000000, set flexibleMemorySize=1 GiB, "
            "build lifted C with -Oz -fno-unwind-tables, and verify with a ~20 MiB smoke eboot first."
        )
    if nso["markers"]["unreal"]:
        verdict = "MEDIUM_COMPLEXITY_UNREAL"
        scenario = "Scenario B (SwitchRecomp UE4/UE5 static module + IoStore NXSPACK1)"
        notes.append("Unreal Engine detected; plan for IoStore shaders and FW 13.59 3-window <=16 GiB VA map.")
    elif nso["markers"]["unity"]:
        verdict = "MEDIUM_COMPLEXITY_UNITY"
        scenario = "Scenario C (Unity/IL2CPP — verify shader & GC/thread hooks before full build)"
        notes.append("Unity/IL2CPP detected; audit GC/thread hooks carefully.")
    elif nso["markers"]["nintendoware"]:
        scenario = "Scenario D (C++20 static lifter / NintendoWare BFSHA/BNSH offline shader pipeline)"
        notes.append("NintendoWare assets detected (BFSHA/BNSH/BFSAR); precompile shaders offline into shader-cache.pack.")
    if nso["markers"]["zbic_compressed"]:
        notes.append("Switch 2 ZBIC NSO compression detected — decompress NSO before lifting.")
    if nso["markers"]["dlss_subsdk"] or nso["markers"]["cuda_subsdk"]:
        notes.append("Switch 2 DLSS/CUDA subsdks detected — intercept via HLE (native/FSR1/FSR3 on PS5 RDNA2; never run CUDA).")
    if nso["markers"]["nvn2_switch2"]:
        notes.append("Switch 2 NVN2 detected — enable Ampere lowering -> SPIR-V pipeline.")
    elif nso["markers"]["nvn1_switch1"]:
        notes.append("Switch 1 NVN1 (Maxwell) detected — shaders feed directly without Ampere lowering.")
    romfs_count = int((nso.get("romfs") or {}).get("file_count", 0))
    if romfs_count >= 100_000:
        notes.append(
            f"Large loose-file RomFS ({romfs_count:,} files): use dynamic UFS2Tool BPI (compute_dynamic_bpi) or monolithic romfs.bin; avoid loose-file FTP."
        )

    return {
        "dump_dir": str(dump_dir),
        "npdm": npdm,
        "exefs": nso,
        "recommended_scenario": scenario,
        "verdict": verdict,
        "notes": notes,
    }


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Preflight viability audit for Switch 1/2 -> PS5 ports.")
    ap.add_argument("source", type=Path, help="Unpacked dump folder OR .nup/.nx/.xci/.nsp/.zip file")
    ap.add_argument("--work-dir", type=Path, default=Path("/tmp/ps5_preflight_work"))
    ap.add_argument("--upstream", type=Path, default=None, help="Optional upstream repo for .xci/.nsp extract.py")
    ap.add_argument("--keys", type=Path, default=None, help="Optional prod.keys for .xci/.nsp")
    args = ap.parse_args(argv)
    report = audit_source(args.source, work_dir=args.work_dir, upstream_root=args.upstream, keys_path=args.keys)
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
