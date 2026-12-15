"""Regression tests for GitHub Issue #1: fail-fast ps5-kit validation & public SDK URL."""

from __future__ import annotations

from pathlib import Path
import pytest

from builder import cli
from scripts import setup_ps5_sdk


def test_default_sdk_url_points_to_public_github_release() -> None:
    assert setup_ps5_sdk.DEFAULT_SDK_URL == (
        "https://github.com/Cloudiny/fefw-ps5-recomp/"
        "releases/download/ps5-kit-v1/ps5-kit-v1.tar.zst"
    )
    assert "gitea" not in setup_ps5_sdk.DEFAULT_SDK_URL.lower()


def test_run_build_pipeline_fails_fast_without_ps5_kit(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    clean_home = tmp_path / "clean_home"
    clean_home.mkdir()
    monkeypatch.setenv("HOME", str(clean_home))
    monkeypatch.delenv("FEFW_PS5_SDK_SRC", raising=False)
    monkeypatch.delenv("PS5_SDK_SRC", raising=False)
    monkeypatch.setattr(cli, "SDK_DIR", tmp_path / "missing_sdk")

    # Even with a non-existent dummy game path, SDK validation must fail FIRST
    dummy_game = tmp_path / "dummy.nup"
    out_dir = tmp_path / "out"

    with pytest.raises(FileNotFoundError) as exc_info:
        cli.run_build_pipeline(game_dir=dummy_game, title_dir=out_dir)

    msg = str(exc_info.value)
    assert "ps5-kit" in msg
    assert "https://github.com/Cloudiny/fefw-ps5-recomp/releases/download/ps5-kit-v1/ps5-kit-v1.tar.zst" in msg
    assert "tar --zstd -xf ps5-kit-v1.tar.zst -C ~/ps5-kit" in msg


def test_require_dotnet10_fails_fast_when_only_dotnet8_installed(monkeypatch: pytest.MonkeyPatch) -> None:
    import subprocess as _sp

    monkeypatch.setattr(cli.shutil, "which", lambda name: "/usr/bin/dotnet" if name == "dotnet" else None)

    def _fake_run(cmd, **_kw):
        return _sp.CompletedProcess(
            cmd,
            0,
            stdout="Microsoft.NETCore.App 8.0.34 [/usr/lib/dotnet/shared/Microsoft.NETCore.App]\n",
            stderr="",
        )

    monkeypatch.setattr(cli.subprocess, "run", _fake_run)
    with pytest.raises(RuntimeError) as exc_info:
        cli._require_dotnet10_runtime()
    msg = str(exc_info.value)
    assert "10.0" in msg
    assert "8.0.34" in msg


def test_require_dotnet10_accepts_dotnet10_runtime(monkeypatch: pytest.MonkeyPatch) -> None:
    import subprocess as _sp

    monkeypatch.setattr(cli.shutil, "which", lambda name: "/usr/bin/dotnet" if name == "dotnet" else None)

    def _fake_run(cmd, **_kw):
        return _sp.CompletedProcess(
            cmd,
            0,
            stdout=(
                "Microsoft.NETCore.App 8.0.34 [/usr/lib/dotnet/shared/Microsoft.NETCore.App]\n"
                "Microsoft.NETCore.App 10.0.16 [/usr/lib/dotnet/shared/Microsoft.NETCore.App]\n"
            ),
            stderr="",
        )

    monkeypatch.setattr(cli.subprocess, "run", _fake_run)
    assert cli._require_dotnet10_runtime() == "/usr/bin/dotnet"


def test_stage_headers_copies_real_vulkan_dirs_without_symlinks(tmp_path: Path) -> None:
    from scripts import build_fefw_ps5

    stage_inc, _, _ = build_fefw_ps5.stage_headers(tmp_path)
    for sub in ("vulkan", "vk_video"):
        d = stage_inc / sub
        assert d.is_dir(), f"Missing {d}"
        assert not d.is_symlink(), f"{d} must be a real directory copy, never a symlink (Issue #11)"


def test_readme_documents_dotnet10() -> None:
    readme = (Path(__file__).resolve().parents[1] / "README.md").read_text(encoding="utf-8")
    assert "dotnet-runtime-10.0" in readme
    assert "dotnet-runtime-8.0" not in readme


def test_ffpkg_prioritizes_monolithic_fefw_nup_over_switch2_loose_romfs(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    """Issue #12 follow-up: never copy 252k loose RomFS files when title_dir/game/fefw.nup exists."""
    from builder import ffpkg

    title_dir = tmp_path / "PPSA99206-vulkan"
    (title_dir / "sce_module").mkdir(parents=True)
    (title_dir / "sce_sys").mkdir(parents=True)
    (title_dir / "game" / "exefs").mkdir(parents=True)
    (title_dir / "shader_cache" / "spirv").mkdir(parents=True)
    (title_dir / "eboot.bin").write_bytes(b"eboot")
    (title_dir / "sce_module" / "libc.prx").write_bytes(b"libc")
    (title_dir / "sce_sys" / "param.json").write_text("{}", encoding="utf-8")
    (title_dir / "ObeliskChamber.ini").write_text("[fs]\nromfs = /mnt/ext1/fefw-ps5/game/fefw.nup\n", encoding="utf-8")
    (title_dir / "game" / "exefs" / "main").write_bytes(b"main")
    (title_dir / "game" / "fefw.nup").write_bytes(b"NUP1" + b"\x00" * 1024)
    (title_dir / "shader_cache" / "spirv.preload.pack").write_bytes(b"NXSPACK1")
    (title_dir / "shader_cache" / "spirv" / "results.tsv").write_text("ok\n", encoding="utf-8")

    # Simulate BOTH Switch 2 program/1/ AND updates/131072/ layouts (neither should be walked!)
    for layout in ("program1", "updates"):
        game_dir = tmp_path / f"dump_{layout}"
        if layout == "program1":
            (game_dir / "program" / "1" / "exefs").mkdir(parents=True)
            (game_dir / "program" / "1" / "romfs").mkdir(parents=True)
            (game_dir / "program" / "1" / "romfs" / "loose_should_not_be_copied.bin").write_bytes(b"x")
        else:
            (game_dir / "updates" / "131072" / "exefs").mkdir(parents=True)
            (game_dir / "updates" / "131072" / "romfs").mkdir(parents=True)

        staged_files: list[str] = []
        fake_dll = tmp_path / "UFS2Tool.dll"
        fake_dll.write_bytes(b"dll")
        monkeypatch.setattr(ffpkg, "resolve_ufs2tool_dll", lambda: fake_dll)
        monkeypatch.setattr(ffpkg.shutil, "which", lambda name: "/usr/bin/dotnet")

        def _fake_run(cmd, **_kw):
            import subprocess as _sp

            if "newfs" in cmd:
                stage_root = Path(cmd[-2])
                out_img = Path(cmd[-1])
                staged_files.extend(
                    sorted(p.relative_to(stage_root).as_posix() for p in stage_root.rglob("*") if p.is_file())
                )
                out_img.write_bytes(b"FFPKG")
                return _sp.CompletedProcess(cmd, 0, stdout="", stderr="")
            return _sp.CompletedProcess(cmd, 0, stdout="filesystem is clean\n", stderr="")

        monkeypatch.setattr(ffpkg.subprocess, "run", _fake_run)
        out_pkg = tmp_path / f"out_{layout}.ffpkg"
        ffpkg.build_ffpkg(title_dir, game_dir=game_dir, out_ffpkg=out_pkg)
        assert out_pkg.is_file()
        assert "game/fefw.nup" in staged_files
        assert "game/exefs/main" in staged_files
        assert "shader_cache/spirv.preload.pack" in staged_files
        assert "shader_cache/spirv/results.tsv" in staged_files
        assert not any("loose_should_not_be_copied" in f for f in staged_files)
