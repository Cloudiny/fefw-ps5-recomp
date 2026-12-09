# Fire Emblem: Fortune's Weave — PS5 Native Static Recompilation (`fefw-ps5-recomp`)

Native PlayStation 5 (Fat / Slim / Pro) static recompilation port scaffold and builder for ***Fire Emblem: Fortune's Weave*** (Nintendo Switch 2, Title ID `PPSA99206`), powered by the open-source PS5 Homebrew SDK (`ps5-kit`), Vulkan RADV (`NAVI21`), and the upstream C++20 `nxrecomp` / `nxrt` static recompiler ([ObeliskChamber](https://github.com/xinthefreefallxai/ObeliskChamber) / [fefw-recomp](https://github.com/metrist38/fefw-recomp)).

> [!IMPORTANT]
> **Zero copyrighted content included.** This repository contains **no** game files (`exefs/`, `romfs/`), encryption keys, compiled shader caches, or `eboot.bin` binaries. You must supply your own legally dumped copy of the game to build locally.

---

## Architecture Highlights

- **Upstream immutable (`third_party/upstream/`):** Upstream C++20 `nxrecomp` + `nxrt` is kept unmodified; PS5 OS shims (`ps5/win32_compat/windows.h`, `ps5/fefw_ps5_va.h`, `ps5/port_mem_ps5.c`, `ps5/port_video_ps5.c`) isolate all PlayStation 5 platform code.
- **Compact AArch64 `.text` (`38.54 MiB` total):** `main` (`ZBIC`) is `26.27 MiB`; `subsdk0` (`dlss`) and `subsdk1` (`cuda`) are intercepted via HLE (native resolution / AMD FSR 1 / FSR 3.1 on PS5 RDNA2 — CUDA never runs on PS5).
- **39-bit Guest VA Layout (`W3 [144 GiB, 256 GiB)`):** Every contiguous reservation stays `<= 16 GiB` (PS5 FW 13.59 safe) using CPU-cached Onion DMEM (`PS5_KERNEL_DIRECT_TYPE_CPU = 12`).
- **Offline Shader Pipeline:** All 15 NintendoWare `.bfsha.zst` archives (`200 BNSH` containers) are precompiled offline via Ampere → SPIR-V lowering into an indexed `shader-cache.pack` (`O(log N)` `pread`).
- **ShadowMountPlus `.ffpkg` Packaging:** Dynamic UFS2 bytes-per-inode (`compute_dynamic_bpi`) handles the 28 GiB / 252,686-file RomFS cleanly with mandatory `fsck_ufs -nf` verification.

---

## Install & Configure the PS5 Homebrew SDK (`ps5-kit`)

This project uses exclusively open-source PS5 homebrew toolchains (`ps5-payload-dev/sdk`, `pacbrew-repo`, `mihawk-99/PS5_PayloadSDK`, `PS5_Vulkan`, `PS5_Mesa`, LLVM/Clang). **No proprietary Sony SDK is required or supported.**

### 1. Download & Extract `ps5-kit-v1`

> [!NOTE]
> Extract **without** `--strip-components=1` — `ps5-kit-v1.tar.zst` contains `kit/`, `tools/`, and `ref/` directly at the archive root.

```bash
mkdir -p ~/ps5-kit
curl -L -o ps5-kit-v1.tar.zst \
  https://github.com/Cloudiny/fefw-ps5-recomp/releases/download/ps5-kit-v1/ps5-kit-v1.tar.zst
curl -L -o ps5-kit-v1.tar.zst.sha256 \
  https://github.com/Cloudiny/fefw-ps5-recomp/releases/download/ps5-kit-v1/ps5-kit-v1.tar.zst.sha256
sha256sum -c ps5-kit-v1.tar.zst.sha256
tar --zstd -xf ps5-kit-v1.tar.zst -C ~/ps5-kit
ls ~/ps5-kit   # Expected: kit/  ref/  tools/
```

Expected layout:
- `kit/kit.json`
- `kit/lib/libvulkan_radeon.ps5.a`
- `kit/sdk/target/lib/libps5platform.a`
- `tools/bin/{clang, ld.lld, llvm-nm, ps5-native-tool}`

### 2. Configure the SDK Path

Choose any of the three supported methods:
1. **Desktop Builder GUI:** Click **Browse** in the SDK path selector and choose `~/ps5-kit`.
2. **Environment Variable:** `export FEFW_PS5_SDK_SRC=~/ps5-kit`
3. **Git Checkout:** `python3 scripts/setup_ps5_sdk.py --sdk-src ~/ps5-kit`

### 3. Linux Host Dependencies

- **Arch / CachyOS / SteamOS:** `sudo pacman -S --needed python python-pyqt6 python-pillow python-zstandard dotnet-runtime zstd`
- **Ubuntu / Debian / Mint:** `sudo apt install python3 python3-pyqt6 python3-pil python3-zstandard dotnet-runtime-8.0 zstd`
- **Fedora:** `sudo dnf install python3 python3-pyqt6 python3-pillow python3-zstandard dotnet-runtime-8.0 zstd`

Click **Verify Kit** on first launch; it should report `kit.json`, `clang`, `ld.lld`, `ps5-native-tool`, and `libvulkan_radeon.ps5.a` as **OK**.

---

## Windows 10/11 Setup & Usage

1. Enable WSL2 in an Administrator PowerShell and reboot:
   ```powershell
   wsl --install --no-distribution
   ```
2. Download the full offline `PS5FefwBuilder-v<VER>-windows-x64.zip` release archive (includes the private offline WSL2 rootfs and `ps5-kit-v1.tar.zst`) and extract it to a short path such as `C:\PS5FefwBuilder\`.
3. Launch `PS5FefwBuilder.exe`. On first build/verify, the builder automatically provisions an isolated private WSL2 distro under `%LOCALAPPDATA%` without touching any existing personal WSL distros.
4. **Troubleshooting:**
   - `"The offline WSL filesystem is missing"` → Make sure you extracted the complete offline Windows ZIP (containing `wsl\wsl-rootfs.tar`), not a source-only archive.
   - `0x80370102` → Enable hardware virtualization (Intel VT-x / AMD-V) in BIOS/UEFI and ensure the Windows *Virtual Machine Platform* feature is enabled.

---

## Licensing & Attribution

- PS5 platform layer, Fire Emblem Control Deck & HUD, DualSense `swkbd` OSK, Builder GUI, and packaging scripts are licensed under **GPL-3.0-or-later** ([LICENSE](LICENSE)) with **GPLv3 Section 7(b) Author Attribution** ([NOTICE](NOTICE)): the brief PS5 startup boot toast (`PS5 PORT // GITHUB.COM/CLOUDINY`), in-game Control Deck credit (`GITHUB.COM/CLOUDINY`), and Builder repo attribution are designated as *Appropriate Legal Notices* and **must be preserved (do not remove)** in redistributed or modified builds.
- Upstream PC static recompilation: [ObeliskChamber](https://github.com/xinthefreefallxai/ObeliskChamber) & [fefw-recomp](https://github.com/metrist38/fefw-recomp) (`GPL-3.0`, preserved under `third_party/upstream/`); see [CREDITS.md](CREDITS.md) for full third-party attribution.
- PS5 Homebrew Toolchain & Vulkan: `ps5-payload-dev/sdk`, `PS5_Vulkan`, `PS5_Mesa`, `SvenGDK/UFS2Tool` (`BSD-2-Clause`).
