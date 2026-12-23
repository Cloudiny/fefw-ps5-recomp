#!/usr/bin/env python3
# fefw-ps5-recomp — Master PS5 Runtime Compiler & FSELF Linker (PPSA99206)
# SPDX-License-Identifier: GPL-3.0-or-later
"""Compile nxrt + nxrt_gfx + ObeliskChamber + native PS5 backends and link signed eboot.bin."""

from __future__ import annotations

import argparse
import concurrent.futures
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
SDK_ROOT = (PROJECT_ROOT / "third_party" / "ps5-sdk").resolve()
UPSTREAM = PROJECT_ROOT / "third_party" / "upstream"
THIRD_PARTY = PROJECT_ROOT / "third_party"
WORK_DEFAULT = PROJECT_ROOT / "build" / "fefw_work"

VMA_INC = THIRD_PARTY / "vma"
IMGUI_DIR = THIRD_PARTY / "imgui"
ZSTD_DIR = THIRD_PARTY / "zstd" / "lib"
VOLK_SRC_DIR = THIRD_PARTY / "volk"
VK_HEADERS_INC = THIRD_PARTY / "vulkan-headers" / "include"

# TUs replaced by native ps5/ backends or excluded as PC/Windows/NVIDIA/Intel-only
SKIP_RUNTIME_SRC = {
    "mem/memory.cpp",
    "gfx/overlay.cpp",
    "media/movie_mf.cpp",
    "services/audio_xaudio2.cpp",
    "services/audio_devices.cpp",
    "services/mods_dll.cpp",
    "services/album.cpp",
    "gfx/platform.cpp",
    "gfx/gpu_capture.cpp",
    "gfx/extras/win_display.cpp",
    "gfx/extras/temporal_dlss.cpp",
    "gfx/extras/temporal_xess.cpp",
    "gfx/extras/framegen_ffx.cpp",
    "gfx/extras/framegen.cpp",
    "gfx/nvn/nvn_gpu_stub.cpp",
    "gfx/play/play_selftest.cpp",
    "diag/cpu_info.cpp",
    "diag/crash.cpp",
    "diag/stackwalk.cpp",
    "diag/symbols.cpp",
    "gfx/haptic.cpp",
    "gfx/pad_diag.cpp",
    "kernel/starvation_guard.cpp",
    "mem/unmapped.cpp",
}


# Low-level PS5 linker wrap flags (clock_gettime, RADV slab cap, Piecewise DM, CCX pinning)
PS5_LOWLEVEL_WRAP_FLAGS: tuple[str, ...] = (
    "--wrap=clock_gettime",
    "--wrap=linear_context_with_opts",
    "--wrap=ps5_heap_malloc",
    "--wrap=ps5_heap_calloc",
    "--wrap=ps5_heap_memalign",
    "--wrap=ps5_heap_realloc",
    "--wrap=ps5_heap_free",
    "--wrap=ps5_heap_usable_size",
    "--wrap=ps5_heap_owns",
    "--wrap=_ZN4nxrt19log_set_thread_nameEPKc",
)


def _read_mem_available_mib(meminfo_path: Path = Path("/proc/meminfo")) -> int | None:
    try:
        text = meminfo_path.read_text(encoding="ascii", errors="ignore")
    except OSError:
        return None
    vals: dict[str, int] = {}
    for line in text.splitlines():
        parts = line.split()
        if len(parts) >= 2 and parts[0].endswith(":"):
            try:
                vals[parts[0][:-1]] = int(parts[1])
            except ValueError:
                pass
    if "MemAvailable" in vals:
        return vals["MemAvailable"] // 1024
    if "MemFree" in vals:
        kib = vals["MemFree"] + vals.get("Buffers", 0) + vals.get("Cached", 0)
        return kib // 1024
    return None


def default_jobs(
    budget_mib: int = 768,
    reserve_mib: int = 1024,
    *,
    meminfo_path: Path = Path("/proc/meminfo"),
    cpu_count: int | None = None,
) -> int:
    """Compute parallel clang worker count from live MemAvailable."""
    cpus = max(1, cpu_count if cpu_count is not None else (os.cpu_count() or 4))
    avail_mib = _read_mem_available_mib(meminfo_path)
    if avail_mib is None:
        return max(1, cpus - 2) if cpus > 2 else cpus
    usable_mib = max(0, avail_mib - reserve_mib)
    mem_cap = max(1, usable_mib // max(1, budget_mib))
    return max(1, min(cpus, mem_cap))


def _resolve_sdk(cli_sdk: Path | None) -> Path:
    if cli_sdk is not None and (cli_sdk.expanduser() / "kit" / "kit.json").is_file():
        return cli_sdk.expanduser().resolve()
    for env_key in ("FEFW_PS5_SDK_SRC", "PS5_SDK_SRC"):
        val = os.environ.get(env_key, "").strip()
        if val and (Path(val).expanduser() / "kit" / "kit.json").is_file():
            return Path(val).expanduser().resolve()
    if (SDK_ROOT / "kit" / "kit.json").is_file():
        return SDK_ROOT
    home_kit = Path.home() / "ps5-kit"
    if (home_kit / "kit" / "kit.json").is_file():
        return home_kit.resolve()
    return cli_sdk.expanduser().resolve() if cli_sdk is not None else SDK_ROOT


def stage_headers(work_dir: Path, storage_root: str = "/mnt/ext1") -> tuple[Path, Path, Path]:
    stage_inc = work_dir / "ps5_stage_inc"
    gen_dir = work_dir / "ps5_gen"
    stage_inc.mkdir(parents=True, exist_ok=True)
    gen_dir.mkdir(parents=True, exist_ok=True)

    # Prefer bundled third_party/vulkan-headers/include, fallback to /usr/include/{vulkan,vk_video}
    # Always copy real files (never Linux symlinks) so Windows/WSL2 DrvFS & USB copies never hit 0x80070780 (Issue #11).
    vk_inc_root = VK_HEADERS_INC if (VK_HEADERS_INC / "vulkan").is_dir() else Path("/usr/include")
    for sub in ("vulkan", "vk_video"):
        dst = stage_inc / sub
        src = vk_inc_root / sub
        if src.is_dir():
            if dst.is_symlink():
                dst.unlink()
            if not dst.exists():
                shutil.copytree(src, dst, symlinks=False, copy_function=shutil.copyfile)

    # Generate config_keys.inc in pure Python (no external cmake dependency on Windows WSL2 / Linux)
    cfg_keys = gen_dir / "config_keys.inc"
    if not cfg_keys.is_file():
        import re as _re
        keys: set[str] = set()
        code_re = _re.compile(r'config_(?:get_(?:str|int|bool|double)|has|source)\("([a-z0-9_]*)", *"([a-z0-9_]+)"')
        doc_re = _re.compile(r'^\| `([a-z0-9_]+)` \| `([a-z0-9_]+)` \|', _re.MULTILINE)
        for root in (UPSTREAM / "runtime" / "src", UPSTREAM / "runtime" / "games", UPSTREAM / "game-build" / "fefw" / "src"):
            if not root.is_dir():
                continue
            for fp in list(root.rglob("*.cpp")) + list(root.rglob("*.h")):
                txt = fp.read_text(encoding="utf-8", errors="ignore")
                for sec, k in code_re.findall(txt):
                    keys.add(f"{sec}/{k}")
        for doc in (UPSTREAM / "runtime" / "docs" / "CONFIG.md", UPSTREAM / "runtime" / "docs" / "CONFIG_DEV.md"):
            if doc.is_file():
                txt = doc.read_text(encoding="utf-8", errors="ignore")
                for sec, k in doc_re.findall(txt):
                    keys.add(f"{sec}/{k}")
        lines = [
            '// Generated by build_fefw_ps5.py (pure-Python port of cmake/config_keys.cmake): "section/key".\n'
        ] + [f'"{k}",\n' for k in sorted(keys)]
        cfg_keys.write_text("".join(lines), encoding="utf-8")

    # Generate fefw_paths.h & fefw_build_id.h for configured PS5 storage layout
    norm_storage = storage_root.rstrip("/") or "/mnt/ext1"
    (gen_dir / "fefw_paths.h").write_text(
        '#pragma once\n'
        f'#define FEFW_EXEFS_DEFAULT "{norm_storage}/fefw-ps5/game/exefs"\n'
        f'#define FEFW_ROMFS_DEFAULT "{norm_storage}/fefw-ps5/game/romfs"\n'
        '#define FEFW_MAIN_DEFAULT ""\n',
        encoding="utf-8",
    )
    (gen_dir / "fefw_build_id.h").write_text(
        '#pragma once\n'
        '#define FEFW_BUILD_ID "ps5-rel"\n'
        '#define FEFW_VERSION "0.1.0-ps5"\n',
        encoding="utf-8",
    )

    # Stage writable copy of bundled third_party/volk into work_dir so AppImage stays read-only
    volk_dir = work_dir / "deps" / "volk"
    volk_dir.mkdir(parents=True, exist_ok=True)
    for fn in ("volk.h", "volk.c"):
        src_v = VOLK_SRC_DIR / fn
        dst_v = volk_dir / fn
        if src_v.is_file() and not dst_v.is_file():
            shutil.copyfile(src_v, dst_v)
    volk_c = volk_dir / "volk.c"
    if volk_c.is_file():
        vc_txt = volk_c.read_text(encoding="utf-8")
        if "vk_icdGetInstanceProcAddr" not in vc_txt and "VkResult volkInitialize(void)" in vc_txt:
            vc_txt = vc_txt.replace(
                "VkResult volkInitialize(void)\n{",
                "extern PFN_vkVoidFunction vk_icdGetInstanceProcAddr(VkInstance, const char*);\n"
                "VkResult volkInitialize(void)\n{\n"
                "#ifdef __PROSPERO__\n"
                "\tvolkInitializeCustom(vk_icdGetInstanceProcAddr);\n"
                "\treturn VK_SUCCESS;\n"
                "#endif",
                1,
            )
            volk_c.write_text(vc_txt, encoding="utf-8")
    return stage_inc, gen_dir, volk_dir


def compile_tu(
    clang: Path,
    common_flags: list[str],
    src: Path,
    obj: Path,
    extra: list[str] | None = None,
) -> tuple[Path, bool, str]:
    if obj.is_file() and obj.stat().st_mtime >= src.stat().st_mtime and obj.stat().st_size > 0:
        return (src, True, "cached")
    obj.parent.mkdir(parents=True, exist_ok=True)
    tmp = obj.with_suffix(".o.tmp")
    is_c = src.suffix == ".c"
    lang = ["-x", "c", "-std=c11"] if is_c else ["-x", "c++", "-std=c++20", "-fexceptions", "-frtti"]
    cmd = [str(clang), *lang, *common_flags, *(extra or []), "-c", str(src), "-o", str(tmp)]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        if tmp.exists():
            tmp.unlink()
        errs = [l for l in (res.stderr or res.stdout).splitlines() if "error:" in l or "fatal error:" in l]
        return (src, False, " | ".join(errs[:2]) if errs else (res.stderr or res.stdout)[-400:])
    os.replace(tmp, obj)
    return (src, True, "built")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--work-dir", type=Path, default=WORK_DEFAULT)
    ap.add_argument("--sdk-dir", type=Path, default=None, help="PS5 Homebrew SDK root (ps5-kit)")
    ap.add_argument("--out-dir", type=Path, default=PROJECT_ROOT / "out" / "PPSA99206", help="Output PS5 title directory")
    ap.add_argument("--storage", default="/mnt/ext1", help="Target PS5 storage root (default: /mnt/ext1)")
    ap.add_argument(
        "--jobs",
        type=int,
        default=0,
        help="Parallel clang jobs (0 = auto from live MemAvailable)",
    )
    ap.add_argument("--compile-only", action="store_true", help="Compile runtime TUs and report status without linking")
    args = ap.parse_args()

    sdk_root = _resolve_sdk(args.sdk_dir)
    clang = sdk_root / "tools" / "bin" / "clang"
    sysroot = sdk_root / "kit" / "sdk"
    stage_inc, gen_dir, volk_dir = stage_headers(args.work_dir, storage_root=args.storage)
    nvn_inc = UPSTREAM / "runtime" / "src" / "gfx" / "nvn" / "third_party"

    common_flags = [
        "-target", "x86_64-sie-ps5",
        "-isysroot", str(sysroot),
        "-I", str(sysroot / "target" / "include" / "c++" / "v1"),
        "-I", str(sysroot / "target" / "include"),
        "-I", str(stage_inc),
        "-I", str(volk_dir),
        "-I", str(PROJECT_ROOT / "ps5"),
        "-I", str(PROJECT_ROOT / "ps5" / "include"),
        "-I", str(PROJECT_ROOT / "ps5" / "win32_compat"),
        "-I", str(gen_dir),
        "-I", str(UPSTREAM / "runtime" / "include"),
        "-I", str(UPSTREAM / "runtime" / "src"),
        "-I", str(UPSTREAM / "runtime" / "src" / "gfx"),
        "-I", str(UPSTREAM / "runtime" / "src" / "gfx" / "play"),
        "-I", str(nvn_inc),
        "-I", str(UPSTREAM / "runtime" / "games"),
        "-I", str(UPSTREAM / "recomp" / "include"),
        "-I", str(UPSTREAM / "tools" / "tiling" / "include"),
        "-I", str(UPSTREAM / "tools" / "textures" / "include"),
        "-I", str(UPSTREAM / "game-build" / "fefw" / "src"),
        "-I", str(VMA_INC),
        "-I", str(VMA_INC / "include"),
        "-I", str(IMGUI_DIR),
        "-I", str(IMGUI_DIR / "backends"),
        "-I", str(ZSTD_DIR),
        "-I", str(UPSTREAM / "runtime" / "third_party" / "dav1d" / "include"),
        "-include", str(PROJECT_ROOT / "ps5" / "fefw_ps5_compat.h"),
        "-D__PROSPERO__",
        "-DNOMINMAX",
        "-DWIN32_LEAN_AND_MEAN",
        "-DNDEBUG",
        "-DVK_NO_PROTOTYPES",
        "-DIMGUI_IMPL_VULKAN_USE_VOLK",
        "-DZSTD_DISABLE_ASM",
        "-DNXRT_HAVE_DAV1D=1",
        "-O2",
        "-march=znver2",
        "-mfma",
        "-mcx16",
        "-femulated-tls",
        "-Wno-everything",
    ]

    # Collect all runtime, gfx, game, PS5, and third-party sources
    tus: list[tuple[Path, Path, list[str]]] = []
    obj_root = args.work_dir / "ps5_rt_obj"

    def add(src: Path, tag: str, extra: list[str] | None = None) -> None:
        rel = tag.replace("/", "__").replace("\\", "__") + ".o"
        tus.append((src, obj_root / rel, extra or []))

    # 1. Upstream runtime/src (excluding testtools and replaced/PC-only TUs)
    rt_src = UPSTREAM / "runtime" / "src"
    for p in sorted(rt_src.rglob("*.cpp")):
        rel = str(p.relative_to(rt_src)).replace("\\", "/")
        if rel.startswith("testtools/") or rel in SKIP_RUNTIME_SRC:
            continue
        if rel == "gfx/nvn/nvn_gpu.cpp":
            # Co-pin guest submitter (queue_submit) to 4-core L3 CCX with nvn-render
            # with nvn-render (atomic TID cache, zero thread_local) and default present_ahead = 2
            # under __PROSPERO__ when mirror_capture = off (leaving third_party/upstream/ immutable).
            raw_gpu = p.read_text(encoding="utf-8")
            old_submit = (
                "uint64_t queue_submit(std::function<void(Frame&)> record, bool wait, bool gpu_done) {\n"
                "    if (on_render_thread()) {"
            )
            new_submit = (
                'extern "C" void fefw_ps5_pin_replay_ccx_once(void);\n'
                "uint64_t queue_submit(std::function<void(Frame&)> record, bool wait, bool gpu_done) {\n"
                "    if (on_render_thread()) {"
            )
            old_submit_after = "    struct Done { std::mutex m; std::condition_variable cv; bool done = false; };"
            new_submit_after = (
                "#ifdef __PROSPERO__\n"
                "    fefw_ps5_pin_replay_ccx_once();\n"
                "#endif\n"
                "    struct Done { std::mutex m; std::condition_variable cv; bool done = false; };"
            )
            old_ahead = '    static const int ahead = static_cast<int>(std::clamp<int64_t>(nxrt::config_get_int("nvn", "present_ahead", 1), 0, 3));'
            new_ahead = (
                "#ifdef __PROSPERO__\n"
                '    static const int64_t kDefaultAhead = (nxrt::config_get_str("nvn", "mirror_capture", "off") == "off") ? 2 : 1;\n'
                '    static const int ahead = static_cast<int>(std::clamp<int64_t>(nxrt::config_get_int("nvn", "present_ahead", kDefaultAhead), 0, 3));\n'
                "#else\n"
                '    static const int ahead = static_cast<int>(std::clamp<int64_t>(nxrt::config_get_int("nvn", "present_ahead", 1), 0, 3));\n'
                "#endif"
            )
            if old_submit not in raw_gpu or old_submit_after not in raw_gpu or old_ahead not in raw_gpu:
                raise RuntimeError("Failed to match nvn_gpu.cpp PS5 patch blocks")
            patched_gpu = (
                raw_gpu.replace(old_submit, new_submit, 1)
                .replace(old_submit_after, new_submit_after, 1)
                .replace(old_ahead, new_ahead, 1)
            )
            staged_gpu = gen_dir / "nvn_gpu_ps5.cpp"
            if not staged_gpu.is_file() or staged_gpu.read_text(encoding="utf-8") != patched_gpu:
                staged_gpu.write_text(patched_gpu, encoding="utf-8")
            add(staged_gpu, f"rt/{rel}", ["-I", str(p.parent)])
            continue
        if rel == "services/fs_volume.cpp":
            # PS5 FreeBSD libc++: BOTH std::filesystem::recursive_directory_iterator and
            # std::filesystem::relative() return "." artifacts on save commit, causing
            # "fs: commit: moving . failed: Invalid argument" and dropping saves (#4).
            # Stage a PS5-patched copy using iterative directory_iterator + filename()
            # (proven working on PS5) without touching third_party/upstream/.
            raw = p.read_text(encoding="utf-8")
            old_move = """    if (stdfs::exists(wf, ec)) {
        for (stdfs::recursive_directory_iterator it(wf, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code e2;
            (it->is_directory(e2) ? dirs : files).push_back(stdfs::relative(it->path(), wf, e2));
        }
        if (ec) return -1;
    }"""
            new_move = """    if (stdfs::exists(wf, ec)) {
        std::vector<std::pair<stdfs::path, stdfs::path>> stack;
        stack.emplace_back(wf, stdfs::path());
        while (!stack.empty() && !ec) {
            auto cur_pair = std::move(stack.back());
            stack.pop_back();
            for (stdfs::directory_iterator it(cur_pair.first, ec), end; !ec && it != end; it.increment(ec)) {
                const stdfs::path fn = it->path().filename();
                const std::string fn_s = to_u8(fn);
                if (fn_s.empty() || fn_s == "." || fn_s == "..") continue;
                const stdfs::path rel_p = cur_pair.second.empty() ? fn : (cur_pair.second / fn);
                std::error_code e2;
                if (it->is_directory(e2)) {
                    dirs.push_back(rel_p);
                    stack.emplace_back(cur_pair.first / fn, rel_p);
                } else {
                    files.push_back(rel_p);
                }
            }
        }
        if (ec) return -1;
    }"""
            old_commit = """    for (stdfs::recursive_directory_iterator it = have_work ? stdfs::recursive_directory_iterator(s.work, ec) : stdfs::recursive_directory_iterator(), end;
         !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        const std::string rel = to_u8(stdfs::relative(it->path(), s.work, e2));
        if (e2 || rel.empty()) {
            ec = e2 ? e2 : std::make_error_code(std::errc::invalid_argument);
            break;
        }
        std::string g = rel;
        std::replace(g.begin(), g.end(), '\\\\', '/');
        if (it->is_directory(e2)) {
            dirs.push_back(g);
        } else {
            files.push_back(g);
            HANDLE h = CreateFileW(it->path().c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h != INVALID_HANDLE_VALUE) {
                FlushFileBuffers(h);
                CloseHandle(h);
            }
        }
    }"""
            new_commit = """    if (have_work && !ec) {
        std::vector<std::pair<stdfs::path, std::string>> stack;
        stack.emplace_back(s.work, std::string());
        while (!stack.empty() && !ec) {
            auto cur_pair = std::move(stack.back());
            stack.pop_back();
            for (stdfs::directory_iterator it(cur_pair.first, ec), end; !ec && it != end; it.increment(ec)) {
                const stdfs::path fn = it->path().filename();
                const std::string fn_s = to_u8(fn);
                if (fn_s.empty() || fn_s == "." || fn_s == "..") continue;
                std::string g = cur_pair.second.empty() ? fn_s : (cur_pair.second + "/" + fn_s);
                std::replace(g.begin(), g.end(), '\\\\', '/');
                std::error_code e2;
                const stdfs::path full = cur_pair.first / fn;
                if (it->is_directory(e2)) {
                    dirs.push_back(g);
                    stack.emplace_back(full, g);
                } else {
                    files.push_back(g);
                    HANDLE h = CreateFileW(full.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
                    if (h != INVALID_HANDLE_VALUE) {
                        FlushFileBuffers(h);
                        CloseHandle(h);
                    }
                }
            }
        }
    }"""
            old_replay = "        if (line[0] == 'W' || line[0] == 'R' || work.empty() || root.empty()) continue;"
            new_replay = (
                "        if (line[0] == 'W' || line[0] == 'R' || work.empty() || root.empty()) continue;\n"
                "        if (arg.empty() || arg == \".\" || arg == \"..\") continue;"
            )
            if old_move not in raw or old_commit not in raw or old_replay not in raw:
                raise RuntimeError("Failed to match fs_volume.cpp PS5 patch blocks")
            patched = (
                raw.replace(old_replay, new_replay, 1)
                .replace(old_move, new_move, 1)
                .replace(old_commit, new_commit, 1)
            )
            staged_fs = gen_dir / "fs_volume_ps5.cpp"
            if not staged_fs.is_file() or staged_fs.read_text(encoding="utf-8") != patched:
                staged_fs.write_text(patched, encoding="utf-8")
            add(staged_fs, f"rt/{rel}", ["-I", str(p.parent)])
            continue
        extra = ["-include", "windows.h"] if rel == "gfx/nvn/nvn_gpl.cpp" else []
        add(p, f"rt/{rel}", extra)

    # 2. Upstream ObeliskChamber game module
    for p in sorted((UPSTREAM / "runtime" / "games" / "ObeliskChamber").glob("*.cpp")):
        add(p, f"game/{p.name}")

    # 3. Upstream game-build/fefw/src
    gb_src = UPSTREAM / "game-build" / "fefw" / "src"
    for name in ("fefw_main.cpp", "fefw_hle.cpp", "fefw_fma.c"):
        p = gb_src / name
        if p.is_file():
            add(p, f"gb/{name}")

    # 4. Upstream tiling (nvn_a2b_off.cpp is already collected via runtime/src/gfx/nvn/)
    add(UPSTREAM / "tools" / "tiling" / "src" / "tegra_tiling.cpp", "tiling/tegra_tiling")

    # 5. Native PS5 backends + low-level PS5 optimizations
    for name in (
        "fefw_memory_ps5.cpp",
        "fefw_audio_ps5.cpp",
        "fefw_movie_ps5.cpp",
        "fefw_platform_ps5.cpp",
        "fefw_overlay_ps5.cpp",
        "fefw_stubs_ps5.cpp",
        "fefw_ccx_pin_ps5.cpp",
        "port_fast_mem_ps5.c",
        "port_clock_wrap_ps5.c",
        "port_heap_guard_ps5.c",
    ):
        p = PROJECT_ROOT / "ps5" / name
        if p.is_file():
            extra = ["-mavx2", "-fno-builtin-memcmp", "-fno-builtin-bcmp"] if name == "port_fast_mem_ps5.c" else []
            add(p, f"ps5/{name}", extra)

    # 6. volk, imgui (+ Vulkan backend), zstd
    if (volk_dir / "volk.c").is_file():
        add(volk_dir / "volk.c", "deps/volk")
    for name in ("imgui.cpp", "imgui_draw.cpp", "imgui_tables.cpp", "imgui_widgets.cpp"):
        p = IMGUI_DIR / name
        if p.is_file():
            add(p, f"imgui/{name}")
    imgui_vk = IMGUI_DIR / "backends" / "imgui_impl_vulkan.cpp"
    if imgui_vk.is_file():
        add(imgui_vk, "imgui/imgui_impl_vulkan")
    for sub in ("common", "compress", "decompress"):
        for p in sorted((ZSTD_DIR / sub).glob("*.c")):
            add(p, f"zstd/{sub}_{p.name}")

    # Invalidate stale runtime .o cache whenever common_flags or PS5 shim headers change
    import hashlib as _hashlib
    obj_root.mkdir(parents=True, exist_ok=True)
    sig_h = _hashlib.sha256("\0".join(common_flags).encode("utf-8"))
    ps5_hdr_root = PROJECT_ROOT / "ps5"
    for hdr in sorted(ps5_hdr_root.rglob("*.h")):
        sig_h.update(hdr.relative_to(ps5_hdr_root).as_posix().encode("utf-8"))
        sig_h.update(hdr.read_bytes())
    flags_sig = sig_h.hexdigest()
    flags_stamp = obj_root / ".flags.sha256"
    if not flags_stamp.is_file() or flags_stamp.read_text(encoding="ascii", errors="ignore").strip() != flags_sig:
        for old_o in obj_root.rglob("*.o"):
            old_o.unlink(missing_ok=True)
        flags_stamp.write_text(flags_sig + "\n", encoding="ascii")

    jobs = args.jobs if args.jobs and args.jobs > 0 else default_jobs()
    # Schedule largest runtime TUs first (LPT) while keeping deterministic link order in `tus`.
    lpt_tus = sorted(
        tus,
        key=lambda item: (-(item[0].stat().st_size if item[0].is_file() else 0), item[0].name),
    )
    t0 = time.monotonic()
    built = cached = 0
    failures: list[tuple[Path, str]] = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as ex:
        futs = [ex.submit(compile_tu, clang, common_flags, s, o, e) for s, o, e in lpt_tus]
        for fut in concurrent.futures.as_completed(futs):
            src, ok, msg = fut.result()
            if not ok:
                failures.append((src, msg))
            elif msg == "cached":
                cached += 1
            else:
                built += 1

    dt = time.monotonic() - t0
    print(f"[runtime] {len(tus) - len(failures)}/{len(tus)} PASS (built={built}, cached={cached}, fail={len(failures)}) in {dt:.1f}s", flush=True)
    for src, msg in sorted(failures):
        print(f"  FAIL {src.name}: {msg[:180]}")
    if failures or args.compile_only:
        return 1 if failures else 0

    # ---- Link llvm-pie.elf + ps5-native-tool link + self --sign ----
    kit = sdk_root / "kit"
    tools = sdk_root / "tools" / "bin"
    info = json.loads((kit / "kit.json").read_text(encoding="utf-8"))
    place = lambda s: s.replace("{kit}", str(kit))
    lk = info["link"]
    sdk_lib = kit / "sdk" / "target" / "lib"

    lifted_dir = args.work_dir / "ps5_libs"
    lifted_libs = [
        str(lifted_dir / f"libfefw_{m}.a")
        for m in ("main", "sdk", "subsdk0", "subsdk1", "subsdk2", "rtld")
    ]
    rt_objs = [str(o) for _, o, _ in tus]
    opus_objs = sorted(str(p) for p in (kit / "obj").glob("opus_*.o"))
    cxx_libs = [
        str(sdk_lib / "libc++.a"),
        str(sdk_lib / "libc++abi.a"),
    ]
    builtins = next((sdk_root / "tools" / "lib").rglob("libclang_rt.builtins-x86_64.a"), None)
    if builtins:
        cxx_libs.append(str(builtins))

    stubs = [str(kit / "lib" / "stubs" / n) for n in ("libSceAgc.so", "libSceAgcDriver.so")]
    build_dir = args.work_dir / "ps5_link"
    out_dir = args.out_dir.expanduser().resolve()
    build_dir.mkdir(parents=True, exist_ok=True)
    out_dir.mkdir(parents=True, exist_ok=True)

    elf = build_dir / "llvm-pie.elf"
    link_map = build_dir / "fefw.map"
    rsp_path = build_dir / "link.rsp"

    link_args = (
        [
            "-m", "elf_x86_64", "-pie", "--eh-frame-hdr",
            "--no-dependent-libraries",
            "--wrap=fopen",
            "--wrap=_ZN4nxrt3gfx21set_device_lost_extraEPFNSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEEvE",
            "-z", "max-page-size=0x4000",
            "-mllvm", "-emulated-tls",
            "-T", str(PROJECT_ROOT / "ps5" / "ps5-port.ld"),
            "-L", str(kit / "link" / "native"),
        ]
        + [place(a) for a in lk["flags"]]
        + list(PS5_LOWLEVEL_WRAP_FLAGS)
        + [
            "--version-script", str(kit / "link" / "native" / "app-symbols.map"),
            "--exclude-libs=ALL",
            "--gc-sections",
            "-e", "_start",
            f"-Map={link_map}",
            "-o", str(elf),
            str(kit / "obj" / "app_crt.o"),
            *rt_objs,
            *opus_objs,
            *lifted_libs,
            *cxx_libs,
            str(kit / "lib" / "libdav1d.a"),
        ]
        + stubs
        + [place(a) for a in lk["inputs"]]
        + ["--as-needed"]
        + sorted(str(sdk_lib / f) for f in os.listdir(sdk_lib) if f.endswith(".so"))
        + ["--hash-style=gnu"]
    )

    def write_rsp(path: Path, items: list[str]) -> str:
        path.write_text("".join(f'"{a.replace(chr(92), "/")}"\n' for a in items), encoding="utf-8")
        return f"@{path}"

    print(f"[link] linking {len(rt_objs)} runtime objs + 6 lifted archives -> {elf.name} ...", flush=True)
    res = subprocess.run([str(tools / "ld.lld"), write_rsp(rsp_path, link_args)], capture_output=True, text=True)
    if res.returncode != 0:
        err_lines = (res.stderr or res.stdout).splitlines()
        undef = [l for l in err_lines if "undefined symbol:" in l]
        print(f"[link] FAILED (rc={res.returncode}), {len(undef)} undefined symbols:", file=sys.stderr)
        for l in undef[:40]:
            print(" ", l, file=sys.stderr)
        if not undef:
            print("\n".join(err_lines[-40:]), file=sys.stderr)
        return res.returncode

    # Resolve any unexported weak symbols to 0 (matching build_smoke_ps5.py)
    exported = set((kit / "link" / "exported.txt").read_text(encoding="utf-8").split())
    nm = str(tools / "llvm-nm")

    def undefined(kinds: tuple[str, ...]) -> list[str]:
        out = subprocess.check_output([nm, "-D", "--undefined-only", str(elf)], text=True)
        syms: set[str] = set()
        for line in out.splitlines():
            parts = line.split()
            if len(parts) == 2 and parts[0] in kinds:
                syms.add(parts[1].split("@")[0])
        return sorted(syms)

    weak_unexported = [s for s in undefined(("w", "v")) if s not in exported]
    if weak_unexported:
        link_args_weak = link_args + [f"--defsym={s}=0" for s in weak_unexported]
        subprocess.run([str(tools / "ld.lld"), write_rsp(rsp_path, link_args_weak)], check=True)

    unresolved = [s for s in undefined(("U",)) if s not in exported]
    if unresolved:
        print(f"[link] WARNING: {len(unresolved)} dynamic imports not in exported.txt: {unresolved[:20]}", file=sys.stderr)

    eboot_elf = build_dir / "eboot.elf.new"
    eboot_bin = out_dir / "eboot.bin"
    subprocess.run(
        [
            str(tools / "ps5-native-tool"), "link",
            "--in", str(elf),
            "--out", str(eboot_elf),
            "--stub-dir", str(sdk_lib),
            "--stub", str(kit / "lib" / "stubs" / "libSceAgc.so"),
            "--stub", str(kit / "lib" / "stubs" / "libSceAgcDriver.so"),
            "--module-sdk", "0x02000009",
            "--companion-sdk", "0x08050001",
            "--file-name", "eboot.elf",
        ],
        check=True,
    )
    subprocess.run(
        [
            str(tools / "ps5-native-tool"), "self", "--sign",
            "--in", str(eboot_elf),
            "--out", str(eboot_bin),
            "--magic", "0x1D3D154F",
        ],
        check=True,
    )
    subprocess.run(
        [str(tools / "ps5-native-tool"), "self", "--inspect", "--file", str(eboot_bin)],
        check=True,
    )

    # Stage sce_module/libc.prx & clean sce_sys/param.json into out_dir
    sce_mod_out = out_dir / "sce_module"
    sce_sys_out = out_dir / "sce_sys"
    sce_mod_out.mkdir(parents=True, exist_ok=True)
    sce_sys_out.mkdir(parents=True, exist_ok=True)
    libc_src = kit / "title" / "sce_module" / "libc.prx"
    if libc_src.is_file():
        shutil.copy2(libc_src, sce_mod_out / "libc.prx")
    param_tpl = kit / "title" / "sce_sys" / "param.json"
    if param_tpl.is_file():
        param = json.loads(param_tpl.read_text(encoding="utf-8-sig"))
        param["titleId"] = "PPSA99206"
        param["conceptId"] = "99206"
        param["contentId"] = "UP9000-PPSA99206_00-PS5FEFW000000001"
        param["attribute3"] = 0x140040
        kernel_cfg = param.setdefault("kernel", {})
        kernel_cfg["flexibleMemorySize"] = 1073741824
        kernel_cfg["cpuPageTableSize"] = 134217728
        kernel_cfg["gpuPageTableSize"] = 67108864
        param["localizedParameters"] = {
            "defaultLanguage": "en-US",
            "en-US": {"titleName": "Fire Emblem: Fortune's Weave"},
            "es-MX": {"titleName": "Fire Emblem: Fortune's Weave"},
            "es-ES": {"titleName": "Fire Emblem: Fortune's Weave"},
        }
        (sce_sys_out / "param.json").write_text(json.dumps(param, indent=2) + "\n", encoding="utf-8")

    print(f"[OK] Built signed FEFW PS5 FSELF: {eboot_bin} ({eboot_bin.stat().st_size / (1024*1024):.2f} MiB)", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
