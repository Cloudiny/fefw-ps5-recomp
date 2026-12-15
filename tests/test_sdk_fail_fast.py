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
