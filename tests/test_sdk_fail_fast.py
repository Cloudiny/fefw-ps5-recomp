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


def test_ffpkg_recovers_from_hyphen_shader_cache_dir(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    """Issue #12 (v0.1.8): passing non-existent shader-cache (hyphen) must fall back to title_dir/shader_cache."""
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
    (title_dir / "game" / "fefw.nup").write_bytes(b"NUP1" + b"\x00" * 512)
    (title_dir / "shader_cache" / "spirv.preload.pack").write_bytes(b"NXSPACK1")
    (title_dir / "shader_cache" / "spirv" / "results.tsv").write_text("ok\n", encoding="utf-8")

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
    out_pkg = tmp_path / "recovered.ffpkg"
    game_dir = tmp_path / "dump"
    game_dir.mkdir(parents=True)
    # Deliberately pass non-existent hyphen path as wsl_entry.py used to do
    ffpkg.build_ffpkg(
        title_dir,
        game_dir=game_dir,
        shader_cache_dir=title_dir / "shader-cache",
        out_ffpkg=out_pkg,
    )
    assert out_pkg.is_file()
    assert "shader_cache/spirv.preload.pack" in staged_files
    assert "shader_cache/spirv/results.tsv" in staged_files


def test_ffpkg_fails_fast_when_fefw_nup_has_no_shader_cache(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    """Issue #12 (v0.1.8): never silently pack a black-screen .ffpkg with missing shaders."""
    from builder import ffpkg

    title_dir = tmp_path / "PPSA99206-vulkan"
    (title_dir / "sce_module").mkdir(parents=True)
    (title_dir / "sce_sys").mkdir(parents=True)
    (title_dir / "game" / "exefs").mkdir(parents=True)
    (title_dir / "eboot.bin").write_bytes(b"eboot")
    (title_dir / "sce_module" / "libc.prx").write_bytes(b"libc")
    (title_dir / "sce_sys" / "param.json").write_text("{}", encoding="utf-8")
    (title_dir / "ObeliskChamber.ini").write_text("[fs]\nromfs = /mnt/ext1/fefw-ps5/game/fefw.nup\n", encoding="utf-8")
    (title_dir / "game" / "exefs" / "main").write_bytes(b"main")
    (title_dir / "game" / "fefw.nup").write_bytes(b"NUP1" + b"\x00" * 512)

    fake_dll = tmp_path / "UFS2Tool.dll"
    fake_dll.write_bytes(b"dll")
    monkeypatch.setattr(ffpkg, "resolve_ufs2tool_dll", lambda: fake_dll)
    monkeypatch.setattr(ffpkg.shutil, "which", lambda name: "/usr/bin/dotnet")

    game_dir = tmp_path / "dump"
    game_dir.mkdir(parents=True)
    with pytest.raises(FileNotFoundError, match="shader"):
        ffpkg.build_ffpkg(title_dir, game_dir=game_dir, out_ffpkg=tmp_path / "broken.ffpkg")


def test_ps5_overlay_utf8_swkbd_helpers(tmp_path: Path) -> None:
    """Issue #13 (v0.1.8): CJK protagonist default name '伊修玛尔' must not be truncated by UTF-8 byte length."""
    import re
    import shutil
    import subprocess

    gxx = shutil.which("g++") or shutil.which("clang++")
    assert gxx, "Host C++ compiler required to verify PS5 overlay UTF-8 helpers"

    src_text = (Path(__file__).resolve().parents[1] / "ps5" / "fefw_overlay_ps5.cpp").read_text(encoding="utf-8")
    m = re.search(
        r"(size_t utf8_char_bytes\(.*?void utf8_pop_back\(std::string &s\) \{.*?\n\})",
        src_text,
        re.DOTALL,
    )
    assert m is not None, "UTF-8 swkbd helpers missing from ps5/fefw_overlay_ps5.cpp"
    assert "utf8_truncate_utf16(kbd_text, kbd_req.max_len)" in src_text
    assert "utf8_pop_back(s.kbd_text)" in src_text
    assert "utf8_utf16_len(s.kbd_text) < lim" in src_text

    harness = tmp_path / "test_utf8_swkbd.cpp"
    harness.write_text(
        "#include <cassert>\n#include <cstddef>\n#include <string>\n"
        + m.group(1)
        + """
int main() {
    const std::string cn = "\\xE4\\xBC\\x8A\\xE4\\xBF\\xAE\\xE7\\x8E\\x9B\\xE5\\xB0\\x94"; // 伊修玛尔 (4 chars, 12 bytes)
    assert(cn.size() == 12);
    assert(utf8_utf16_len(cn) == 4);
    assert(utf8_truncate_utf16(cn, 8) == cn);
    assert(utf8_truncate_utf16(cn, 4) == cn);
    assert(utf8_truncate_utf16(cn, 2) == "\\xE4\\xBC\\x8A\\xE4\\xBF\\xAE"); // 伊修 (6 bytes)
    assert(utf8_truncate_utf16(cn, 0) == "");

    // Surrogate pair (4-byte UTF-8 = 2 UTF-16 code units)
    const std::string emoji = "\\xF0\\x9F\\x98\\x80""A";
    assert(utf8_utf16_len(emoji) == 3);
    assert(utf8_truncate_utf16(emoji, 1) == "");
    assert(utf8_truncate_utf16(emoji, 2) == "\\xF0\\x9F\\x98\\x80");
    assert(utf8_truncate_utf16(emoji, 3) == emoji);

    // Backspace deletes whole UTF-8 code points
    std::string s = cn;
    utf8_pop_back(s);
    assert(s == "\\xE4\\xBC\\x8A\\xE4\\xBF\\xAE\\xE7\\x8E\\x9B"); // 伊修玛
    utf8_pop_back(s);
    assert(s == "\\xE4\\xBC\\x8A\\xE4\\xBF\\xAE"); // 伊修
    utf8_pop_back(s);
    assert(s == "\\xE4\\xBC\\x8A"); // 伊
    utf8_pop_back(s);
    assert(s.empty());
    utf8_pop_back(s);
    assert(s.empty());
    return 0;
}
""",
        encoding="utf-8",
    )
    out_bin = tmp_path / "test_utf8_swkbd"
    res = subprocess.run([gxx, "-std=c++20", str(harness), "-o", str(out_bin)], capture_output=True, text=True)
    assert res.returncode == 0, f"Compile failed: {res.stderr}"
    run_res = subprocess.run([str(out_bin)], capture_output=True, text=True)
    assert run_res.returncode == 0, f"UTF-8 test failed: {run_res.stderr}"


def test_runtime_ini_and_mods_support(tmp_path: Path) -> None:
    """Issue #14 (v0.1.8): INI must declare [fs] mods and runtime must scan RomFS mods case-insensitively."""
    from builder import cli

    ini_path = tmp_path / "ObeliskChamber.ini"
    cli._write_fefw_runtime_ini(ini_path, storage_root="/mnt/ext1")
    text = ini_path.read_text(encoding="utf-8")
    assert "mods = /mnt/ext1/fefw-ps5/mods" in text

    repo = Path(__file__).resolve().parents[1]
    common_cpp = (repo / "third_party" / "upstream" / "runtime" / "src" / "services" / "common.cpp").read_text(
        encoding="utf-8"
    )
    assert "find_ci_subdir" in common_cpp
    stubs_cpp = (repo / "ps5" / "fefw_stubs_ps5.cpp").read_text(encoding="utf-8")
    assert "mods = " in stubs_cpp
    wsl_py = (repo / "builder" / "wsl_entry.py").read_text(encoding="utf-8")
    assert 'title_dir / "shader_cache"' in wsl_py


def test_ps5_win32_utf8_paths_and_ptbr_lang(tmp_path: Path) -> None:
    """Issue #14 (v0.1.9): non-ASCII mod paths (e.g. Tradução PT-BR) + PS5 pt-BR language ID 17."""
    import re
    import shutil
    import subprocess

    repo = Path(__file__).resolve().parents[1]
    win_h = (repo / "ps5" / "win32_compat" / "windows.h").read_text(encoding="utf-8")
    assert "case 17: return 0x0416u;" in win_h
    assert "case 22: return 0x0c0cu;" in win_h
    overlay_cpp = (repo / "ps5" / "fefw_overlay_ps5.cpp").read_text(encoding="utf-8")
    assert '"pt-BR"' in overlay_cpp
    assert "request_screenshot" in overlay_cpp
    build_py = (repo / "scripts" / "build_fefw_ps5.py").read_text(encoding="utf-8")
    assert "PS5_DIR" not in build_py
    assert 'PROJECT_ROOT / "ps5"' in build_py

    m = re.search(
        r"(static inline size_t _w32_utf8_decode_one\(.*?static inline void _w32_wide_to_norm\(.*?\n\})",
        win_h,
        re.DOTALL,
    )
    assert m is not None, "UTF-8/wide helpers missing from ps5/win32_compat/windows.h"

    gxx = shutil.which("g++") or shutil.which("clang++")
    assert gxx

    harness = tmp_path / "test_w32_utf8.cpp"
    harness.write_text(
        """#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
typedef WCHAR_TYPE WCHAR;
typedef WCHAR *LPWSTR;
typedef const WCHAR *LPCWSTR;
typedef const char *LPCSTR;
"""
        + m.group(1)
        + r"""
int main() {
    const std::string orig = "\\\\?\\/mnt/ext1/fefw-ps5/mods/Tradu\xC3\xA7\xC3\xA3o PT-BR/RomFS/\xE4\xBC\x8A\xE4\xBF\xAE.bin";
    const std::string expected = "/mnt/ext1/fefw-ps5/mods/Tradu\xC3\xA7\xC3\xA3o PT-BR/RomFS/\xE4\xBC\x8A\xE4\xBF\xAE.bin";

    size_t wneed = _w32_utf8_to_wide_core(orig.c_str(), orig.size() + 1, nullptr, 0);
    std::vector<WCHAR> wbuf(wneed, 0);
    size_t wgot = _w32_utf8_to_wide_core(orig.c_str(), orig.size() + 1, wbuf.data(), wbuf.size());
    assert(wgot == wneed);

    char norm[1024];
    _w32_wide_to_norm(wbuf.data(), norm, sizeof(norm));
    assert(expected == std::string(norm));

    // Surrogate-pair emoji round-trip (crucial when sizeof(WCHAR)==2 on PS5)
    const std::string emo = "/mods/\xF0\x9F\x87\xA7\xF0\x9F\x87\xB7/romfs";
    size_t ew = _w32_utf8_to_wide_core(emo.c_str(), emo.size() + 1, nullptr, 0);
    std::vector<WCHAR> ewbuf(ew, 0);
    _w32_utf8_to_wide_core(emo.c_str(), emo.size() + 1, ewbuf.data(), ewbuf.size());
    if (sizeof(WCHAR) == 2) assert(ew == 17); // 2 emojis * 2 UTF-16 units + 12 ASCII + NUL
    _w32_wide_to_norm(ewbuf.data(), norm, sizeof(norm));
    assert(emo == std::string(norm));
    return 0;
}
""",
        encoding="utf-8",
    )
    # Test BOTH 4-byte UTF-32 WCHAR and 2-byte UTF-16LE PS5 WCHAR!
    for label, wtype in (("utf32", "uint32_t"), ("utf16_ps5", "uint16_t")):
        out_bin = tmp_path / f"test_w32_{label}"
        res = subprocess.run(
            [gxx, "-std=c++20", f"-DWCHAR_TYPE={wtype}", str(harness), "-o", str(out_bin)],
            capture_output=True,
            text=True,
        )
        assert res.returncode == 0, f"Compile ({label}) failed: {res.stderr}"
        run_res = subprocess.run([str(out_bin)], capture_output=True, text=True)
        assert run_res.returncode == 0, f"Run ({label}) failed: {run_res.stderr}"


def test_fast_update_routes_to_wsl_on_windows() -> None:
    """Issue #14 (v0.1.11): Build & Push Update must route through wsl_backend on Windows and forward eboot_only."""
    repo = Path(__file__).resolve().parents[1]
    gui_py = (repo / "builder" / "gui.py").read_text(encoding="utf-8")
    idx = gui_py.index("def _on_build_and_push_update")
    fn_body = gui_py[idx : idx + 3200]
    assert 'if os.name == "nt" and wsl_backend is not None:' in fn_body
    assert "wsl_backend.run_wsl_build(" in fn_body
    assert "eboot_only=True" in fn_body
    assert "artwork_opts.cover_image if artwork_opts is not None else None" in gui_py

    wsl_entry_py = (repo / "builder" / "wsl_entry.py").read_text(encoding="utf-8")
    assert 'eboot_only=bool(options.get("eboot_only", False))' in wsl_entry_py


def test_ftp_detect_ignores_zero_byte_size_reply() -> None:
    """Issue #11 (v0.1.11): FTP servers returning '213 0' for missing files must not trigger false /mnt/ext1 detection."""
    from builder import ftp_deploy

    class _ZeroOnMissingFTP:
        def connect(self, *_a, **_k): pass
        def login(self, *_a, **_k): pass
        def set_pasv(self, *_a, **_k): pass
        def quit(self): pass
        def size(self, path: str):
            if path.startswith("/data/homebrew/PPSA99206/eboot.bin"):
                return 190764269
            if path.startswith("/data/homebrew/PPSA99206/sce_sys/param.json"):
                return 1070
            return 0  # Simulates PS5 FTP server replying "213 0" for missing /mnt/ext1 files

    info = ftp_deploy.detect_installed_title("10.0.0.195", 2121, ftp_factory=_ZeroOnMissingFTP)
    assert info is not None
    assert info.storage_root == "/data"
    assert info.has_eboot is True
    assert info.has_ffpkg is False


def test_memavailable_jobs_and_lpt_ordering(tmp_path: Path) -> None:
    """Post-codegen MemAvailable job budgeting and LPT (largest-first) scheduling."""
    import importlib.util

    repo = Path(__file__).resolve().parents[1]

    def _load(name: str, rel: str):
        spec = importlib.util.spec_from_file_location(name, repo / rel)
        assert spec and spec.loader
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        return mod

    lifted = _load("build_fefw_lifted_ps5", "scripts/build_fefw_lifted_ps5.py")
    runtime = _load("build_fefw_ps5", "scripts/build_fefw_ps5.py")

    # 9.7 GiB MemAvailable (~9932 MiB) on 6 vCPU -> (9932 - 1024) // 768 = 11 -> capped at 6 vCPU
    mem_9g = tmp_path / "mem_9g"
    mem_9g.write_text("MemTotal:       10170000 kB\nMemAvailable:   10170000 kB\n", encoding="ascii")
    assert lifted.default_jobs(meminfo_path=mem_9g, cpu_count=6) == 6
    assert runtime.default_jobs(meminfo_path=mem_9g, cpu_count=6) == 6

    # 4.0 GiB MemAvailable (4096 MiB) on 16 vCPU -> (4096 - 1024) // 768 = 4
    mem_4g = tmp_path / "mem_4g"
    mem_4g.write_text("MemTotal:        8388608 kB\nMemAvailable:    4194304 kB\n", encoding="ascii")
    assert lifted.default_jobs(meminfo_path=mem_4g, cpu_count=16) == 4
    assert runtime.default_jobs(meminfo_path=mem_4g, cpu_count=16) == 4

    # Low RAM (1.2 GiB) -> safely clamps to 1 worker
    mem_low = tmp_path / "mem_low"
    mem_low.write_text("MemAvailable:    1228800 kB\n", encoding="ascii")
    assert lifted.default_jobs(meminfo_path=mem_low, cpu_count=8) == 1

    # LPT ordering schedules largest .cpp shards first
    small = tmp_path / "c_001.cpp"
    big = tmp_path / "c_042.cpp"
    med = tmp_path / "c_010.cpp"
    small.write_bytes(b"a" * 100)
    med.write_bytes(b"b" * 5000)
    big.write_bytes(b"c" * 90000)
    ordered = lifted.order_sources_lpt([small, med, big])
    assert [p.name for p in ordered] == ["c_042.cpp", "c_010.cpp", "c_001.cpp"]

    # Scratch intermediates live in sibling .work-<TITLE_ID> outside title_dir
    cli_src = (repo / "builder" / "cli.py").read_text(encoding="utf-8")
    assert 'work_root = title_dir.parent / f".work-{TITLE_ID}"' in cli_src

    # PS5RecompHub headless contract & llvm-ar -> ar fallback
    import json
    cfg = json.loads((repo / "port_config.json").read_text(encoding="utf-8"))
    assert cfg["has_gui"] is False
    assert cfg["headless"] is True
    assert cfg["default_res"] == "2560x1440"
    assert cfg["default_fps_cap"] == 60
    assert cfg["default_framegen"] == "off"
    assert cfg["default_fps_hud"] is True
    assert cfg["default_hud_pos"] == "top_right"
    lifted_src = (repo / "scripts" / "build_fefw_lifted_ps5.py").read_text(encoding="utf-8")
    assert 'shutil.which("llvm-ar") or shutil.which("ar")' in lifted_src
