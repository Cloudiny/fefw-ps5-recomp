"""Tests for cover-first PS5 artwork (opt-in logo) and Title-ID incremental FTP updates."""

from __future__ import annotations

import ftplib
import io
from pathlib import Path

import pytest
from PIL import Image

from builder import INI_NAME, TITLE_ID
from builder.artwork import ArtworkOptions, compose_custom_artwork
from builder.ftp_deploy import (
    APPMETA_TITLE_ROOT,
    assert_safe_remote,
    deploy_title_update,
    detect_installed_title,
)


class _FakeFTP:
    def __init__(self, existing_sizes: dict[str, int] | None = None) -> None:
        self.existing: dict[str, int] = dict(existing_sizes or {})
        self.uploaded: list[str] = []
        self.deleted: list[str] = []
        self.dirs: set[str] = set()
        self.pasv = False

    def connect(self, host: str, port: int, timeout: float = 10.0) -> None:
        pass

    def login(self) -> None:
        pass

    def set_pasv(self, val: bool) -> None:
        self.pasv = val

    def size(self, path: str) -> int:
        if path in self.existing:
            return self.existing[path]
        raise ftplib.error_perm(f"550 {path} not found")

    def cwd(self, path: str) -> None:
        if path not in self.dirs and not any(k.startswith(path.rstrip("/") + "/") for k in self.existing):
            raise ftplib.error_perm("550 no dir")

    def mkd(self, path: str) -> None:
        self.dirs.add(path)

    def sendcmd(self, cmd: str) -> str:
        return "200 OK"

    def delete(self, path: str) -> None:
        self.deleted.append(path)
        self.existing.pop(path, None)

    def storbinary(self, cmd: str, fp: io.BufferedReader, blocksize: int = 8192) -> str:
        remote = cmd.split(" ", 1)[1]
        data = fp.read()
        self.uploaded.append(remote)
        self.existing[remote] = len(data)
        return "226 OK"

    def quit(self) -> None:
        pass

    def close(self) -> None:
        pass


def test_cover_first_opt_in_logo(tmp_path: Path) -> None:
    cover = tmp_path / "cover.png"
    logo = tmp_path / "logo.png"
    Image.new("RGBA", (640, 360), (20, 60, 120, 255)).save(cover)
    Image.new("RGBA", (200, 80), (255, 220, 0, 255)).save(logo)

    out_clean = tmp_path / "clean"
    compose_custom_artwork(out_clean, ArtworkOptions(cover_image=cover, logo_image=logo))
    im_clean = Image.open(out_clean / "icon0.png").convert("RGB")
    # Default must NOT stamp bright yellow logo over cover art
    assert im_clean.getpixel((256, 410))[0] < 80

    out_with_logo = tmp_path / "with_logo"
    compose_custom_artwork(
        out_with_logo,
        ArtworkOptions(cover_image=cover, logo_image=logo, overlay_logo_on_icon=True),
    )
    im_logo = Image.open(out_with_logo / "icon0.png").convert("RGB")
    assert im_logo.getpixel((256, 410))[0] > 180


def test_detect_installed_title_by_id() -> None:
    fake = _FakeFTP(
        {
            f"/mnt/ext1/homebrew/{TITLE_ID}/eboot.bin": 180 * 1024 * 1024,
            f"/mnt/ext1/homebrew/{TITLE_ID}/sce_sys/param.json": 1024,
            f"/user/appmeta/{TITLE_ID}/param.json": 1024,
        }
    )
    info = detect_installed_title("10.0.0.195", 2121, ftp_factory=lambda: fake)
    assert info is not None
    assert info.title_id == TITLE_ID
    assert info.storage_root == "/mnt/ext1"
    assert info.has_eboot is True
    assert info.has_param_json is True
    assert info.has_appmeta is True
    assert info.eboot_size == 180 * 1024 * 1024

    missing = detect_installed_title("10.0.0.195", 2121, ftp_factory=lambda: _FakeFTP({}))
    assert missing is None


def test_deploy_title_update_and_appmeta_safety(tmp_path: Path) -> None:
    # Other title IDs in /user/appmeta MUST remain forbidden
    with pytest.raises(ValueError):
        assert_safe_remote("/user/appmeta/PPSA00001/icon0.png")
    assert assert_safe_remote(f"{APPMETA_TITLE_ROOT}/icon0.png") == f"{APPMETA_TITLE_ROOT}/icon0.png"

    title_dir = tmp_path / TITLE_ID
    sce_sys = title_dir / "sce_sys"
    sce_sys.mkdir(parents=True)
    (title_dir / "eboot.bin").write_bytes(b"ELF" + b"\x00" * 64)
    (title_dir / INI_NAME).write_text("[video]\n", encoding="utf-8")
    (sce_sys / "icon0.png").write_bytes(b"PNG")
    (sce_sys / "pic0.dds").write_bytes(b"DDS ")
    (sce_sys / "pic1.dds").write_bytes(b"DDS ")
    (sce_sys / "param.json").write_text("{}", encoding="utf-8")

    fake = _FakeFTP()
    res = deploy_title_update(
        "10.0.0.195",
        2121,
        title_dir,
        storage_root="/mnt/ext1",
        update_eboot=True,
        update_artwork=True,
        update_ini=True,
        sync_appmeta=True,
        ftp_factory=lambda: fake,
    )
    assert f"/mnt/ext1/homebrew/{TITLE_ID}/eboot.bin" in res.uploaded
    assert f"/mnt/ext1/homebrew/{TITLE_ID}/sce_sys/pic0.dds" in res.uploaded
    assert f"{APPMETA_TITLE_ROOT}/pic0.dds" in res.uploaded
    assert f"{APPMETA_TITLE_ROOT}/param.json" in res.uploaded
    assert f"/mnt/ext1/homebrew/{TITLE_ID}/sce_sys/pic0.png" in fake.deleted
    assert f"{APPMETA_TITLE_ROOT}/pic0.png" in fake.deleted


def test_fefw_loose_file_deploy_plan(tmp_path: Path) -> None:
    """Verify loose-file FTP deploy stages ObeliskChamber.ini, fefw.nup, exefs, and spirv.preload.pack."""
    from builder.ftp_deploy import deploy_full_title

    title_dir = tmp_path / TITLE_ID
    (title_dir / "sce_sys").mkdir(parents=True)
    (title_dir / "sce_module").mkdir(parents=True)
    (title_dir / "game" / "exefs").mkdir(parents=True)
    (title_dir / "shader_cache" / "spirv").mkdir(parents=True)
    (title_dir / "eboot.bin").write_bytes(b"ELF" + b"\x00" * 64)
    (title_dir / "sce_module" / "libc.prx").write_bytes(b"PRX")
    (title_dir / "sce_sys" / "icon0.png").write_bytes(b"PNG")
    (title_dir / "sce_sys" / "pic0.dds").write_bytes(b"DDS ")
    (title_dir / "sce_sys" / "pic1.dds").write_bytes(b"DDS ")
    (title_dir / "sce_sys" / "param.json").write_text("{}", encoding="utf-8")
    (title_dir / "ObeliskChamber.ini").write_text("[fs]\nromfs = /mnt/ext1/fefw-ps5/game/fefw.nup\n", encoding="utf-8")
    (title_dir / "game" / "exefs" / "main").write_bytes(b"NSO0")
    (title_dir / "game" / "fefw.nup").write_bytes(b"NUP1")
    (title_dir / "shader_cache" / "spirv.preload.pack").write_bytes(b"NXSPACK1")
    (title_dir / "shader_cache" / "spirv" / "results.tsv").write_text("hash\tok\n", encoding="utf-8")

    res = deploy_full_title(
        "",
        2121,
        title_dir,
        storage_root="/mnt/ext1",
        include_shaders=True,
        include_prompts=False,
        include_game=True,
        dry_run=True,
    )
    assert f"/mnt/ext1/homebrew/{TITLE_ID}/eboot.bin" in res.uploaded
    assert "/mnt/ext1/fefw-ps5/ObeliskChamber.ini" in res.uploaded
    assert "/mnt/ext1/fefw-ps5/game/exefs/main" in res.uploaded
    assert "/mnt/ext1/fefw-ps5/game/fefw.nup" in res.uploaded
    assert "/mnt/ext1/fefw-ps5/shader_cache/spirv.preload.pack" in res.uploaded
    assert "/mnt/ext1/fefw-ps5/shader_cache/spirv/results.tsv" in res.uploaded


def test_fefw_runtime_ini_zero_drift_keys(tmp_path: Path) -> None:
    """Verify ObeliskChamber.ini writes exact [fefw]/[gfx]/[upscale]/[ps5]/[fs] keys."""
    from builder.cli import _write_fefw_runtime_ini

    ini = _write_fefw_runtime_ini(
        tmp_path / "ObeliskChamber.ini",
        storage_root="/mnt/ext1",
        res="2560x1440",
        hz=60,
        fps_hud=True,
        fps_hud_pos="top_center",
    )
    txt = ini.read_text(encoding="utf-8")
    assert "save_dir = /mnt/ext1/fefw-ps5/saves" in txt
    assert "[fefw]\noutput = 3840x2160\nrender = 2560x1440\nfps60 = true\nfps120 = false" in txt
    assert "[gfx]\nastc_gpu = on\ngpu_checkpoints = false" in txt
    assert "[upscale]\nmode = fsr1\nsharpness = 0.80" in txt
    assert "[ps5]\nfps_hud_pos = 2" in txt
