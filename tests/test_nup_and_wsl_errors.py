"""Regression tests for Issue #7: backports.zstd in nup_unpack and explicit WSL error output."""

from __future__ import annotations

import builtins
import io
import json
import subprocess
import sys
import types
from pathlib import Path

import pytest

from builder import nup_unpack


def test_nup_unpack_uses_backports_zstd_when_compression_and_zstandard_absent(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    class FakeDecompressor:
        def decompress(self, chunk: bytes) -> bytes:
            return b"DECOMPRESSED:" + chunk

    fake_backports = types.ModuleType("backports")
    fake_zstd = types.ModuleType("backports.zstd")
    fake_zstd.ZstdDecompressor = FakeDecompressor  # type: ignore[attr-defined]
    fake_backports.zstd = fake_zstd  # type: ignore[attr-defined]

    real_import = builtins.__import__

    def fake_import(name, globals=None, locals=None, fromlist=(), level=0):
        if name in ("compression", "compression.zstd", "zstandard"):
            raise ImportError(name)
        if name == "backports" and "zstd" in (fromlist or ()):
            return fake_backports
        if name == "backports.zstd":
            return fake_zstd
        return real_import(name, globals, locals, fromlist, level)

    monkeypatch.setattr(builtins, "__import__", fake_import)
    z = nup_unpack.Zstd()
    assert z.kind == "backports.zstd"
    out = b"".join(z.stream(io.BytesIO(b"abc"), 3))
    assert out == b"DECOMPRESSED:abc"


def test_wsl_entry_prints_exception_message_to_stdout() -> None:
    project_root = Path(__file__).resolve().parent.parent
    proc = subprocess.run(
        [sys.executable, "-u", "-m", "builder.wsl_entry", "unknown_action"],
        input=json.dumps({}) + "\n",
        text=True,
        capture_output=True,
        cwd=project_root,
    )
    assert proc.returncode == 1
    assert "[err] ValueError: Unknown WSL operation: unknown_action" in proc.stdout
