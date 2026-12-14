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
