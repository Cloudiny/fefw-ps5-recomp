# ps5-switch-recomp-template — Unit tests for scripts/preflight_audit.py.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Verify Switch 2 ZBIC, DLSS/CUDA subsdk filtering, and NintendoWare detection."""

from __future__ import annotations

import struct
from pathlib import Path

from scripts import preflight_audit


def _make_nso(mod_name: str, payload: bytes, *, text_size: int = 0x1000, flags: int = 0x3F) -> bytes:
    hdr = bytearray(0x100)
    hdr[0:4] = b"NSO0"
    struct.pack_into("<I", hdr, 0x0C, flags)
    mn_bytes = mod_name.encode("utf-8") + b"\x00"
    mn_off = 0x100
    t_off = mn_off + len(mn_bytes)
    struct.pack_into("<III", hdr, 0x10, t_off, 0, text_size)
    struct.pack_into("<I", hdr, 0x1C, mn_off)
    struct.pack_into("<I", hdr, 0x2C, len(mn_bytes))
    return bytes(hdr) + mn_bytes + payload


def test_preflight_filters_dlss_false_positive_and_detects_zbic_nintendoware(tmp_path: Path) -> None:
    exefs = tmp_path / "exefs"
    romfs = tmp_path / "romfs"
    (romfs / "Shaders").mkdir(parents=True)
    exefs.mkdir(parents=True)

    # main with ZBIC header
    (exefs / "main").write_bytes(_make_nso("app", b"ZBIC" + b"\x00" * 64, text_size=0x200000, flags=0xBF))
    # subsdk0 DLSS blob containing incidental "UE5" bytes in weights
    (exefs / "subsdk0").write_bytes(_make_nso("dlss", b"DLSS-22_2_0-Release\x00xxUE5xx", text_size=0x10000))
    # subsdk1 CUDA blob
    (exefs / "subsdk1").write_bytes(_make_nso("cuda", b"nvnCUDAInteropFunction\x00", text_size=0x20000))
    # NintendoWare shader file in RomFS
    (romfs / "Shaders" / "ui.bfsha.zst").write_bytes(b"stub")

    res = preflight_audit.scan_nso_markers(exefs, romfs_dir=romfs)
    markers = res["markers"]
    assert markers["zbic_compressed"] is True
    assert markers["dlss_subsdk"] is True
    assert markers["cuda_subsdk"] is True
    assert markers["nvn2_switch2"] is True
    assert markers["nintendoware"] is True
    assert markers["unreal"] is False
    assert res["romfs"]["nintendoware_assets"] == 1
