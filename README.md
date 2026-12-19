# Fire Emblem: Fortune's Weave — PS5 Native Static Recompilation (`fefw-ps5-recomp`)

Native PlayStation 5 (Fat / Slim / Pro) static recompilation port and desktop builder for ***Fire Emblem: Fortune's Weave*** (Nintendo Switch 2, update `v131072`, PS5 Title ID **`PPSA99206`**), powered by the open-source PS5 Homebrew SDK (`ps5-kit`), Mesa RADV Vulkan 1.4 (`NAVI21`), and the upstream C++20 `nxrecomp` / `nxrt` static recompiler ([ObeliskChamber](https://github.com/xinthefreefallxai/ObeliskChamber) / [fefw-recomp](https://github.com/metrist38/fefw-recomp)).

> **Real PS5 Hardware Gameplay (15 min):** [Watch on YouTube](https://youtu.be/cJYg5x87V6c)
> **Official Hub & Catalog:** [cloudiny.github.io](https://cloudiny.github.io) · **GitHub:** [github.com/Cloudiny](https://github.com/Cloudiny) · **Support (optional):** [![Buy Me a Coffee](https://img.shields.io/badge/Buy%20Me%20a%20Coffee-optional-FFDD00?logo=buy-me-a-coffee&logoColor=black)](https://buymeacoffee.com/Cloudiny)

> [!IMPORTANT]
> **Zero copyrighted content included.** This repository and its Builder releases contain **no** game files (`exefs/`, `romfs/`, `.nup`), encryption keys, compiled shader caches, or `eboot.bin` binaries. You must supply your own legally dumped, decrypted copy of the game to build locally.

---

## Verified PS5 Hardware Features (`v0.1.0`)

- **1440p → 4K TAAU Temporal & Native 4K Output:** Renders internally at `2560×1440` and reconstructs cleanly to `3840×2160 @ 60 Hz` HDMI (with optional live FSR 1 EASU+RCAS, NIS spatial upscaling, and Native 4K mode), running at **55–60 FPS** (`16.7 ms`) on real PS5 hardware.
- **Offline Ampere → SPIR-V Shader Pre-Translation (`12,009` shaders):** The Builder pre-translates the full Switch 2 shader corpus offline on your PC (~29 s) into `shader_cache/spirv.preload.pack` (`NXSPACK1`), eliminating runtime shader-translation stalls on PS5.
- **Automatic PS5 System Language Detection:** Reads the PS5 console language (`sceSystemServiceParamGetInt`) automatically at startup (Spanish LA/ES, English US/UK, French, German, Italian, Japanese, Korean, Chinese) with an optional override inside the PS5 Menu.
- **Fire Emblem-Themed PS5 Control Deck (`L1 + R1 + OPTIONS`):** Scoped strictly to PS5 controls (Resolution, 30/60/Uncapped FPS, FSR 1/NIS & Sharpness, Language, FPS HUD Position & Mode, Audio, Exit to PS5 Home).
- **3-State Adjustable FPS HUD (`L3 + R3`):** Press `L3 + R3` at any time to cycle **Full (`FPS | ms | Res`) → Compact (`FPS`) → Off**, with 5 screen positions configurable in the menu.
- **Native DualSense On-Screen Keyboard (`swkbd`):** Built-in DualSense QWERTY OSK for character naming and text prompts (no hang on `swkbd` screens).
- **RomFS Translation & Custom Mods (`v0.1.8+`):** Drop loose RomFS mods (such as fan translations like `pt-BR`) into `<data_root>/mods/<ModName>/romfs/...` on your PS5 (`/mnt/ext1/fefw-ps5/mods/<ModName>/romfs/...` for FTP/ext1 installs, or `/data/fefw-ps5/mods/<ModName>/romfs/...` for `.ffpkg`/USB ShadowMount installs). The runtime overlays them automatically on top of `game/fefw.nup` (case-insensitive `romfs`/`RomFS` folder names supported; mods must match Switch 2 `v131072`).
- **Per-User Save Game Manager & 1-Click Bug Reporter:** Import/export saves safely and collect sanitized PS5 logs straight into a GitHub Issue bundle from the Builder GUI.

---

## Loose Files vs `.ffpkg` (Recommended for Fast Updates)

> [!TIP]
> **Leave `.ffpkg` UNCHECKED during active updates!**
>
> Because this port is actively receiving fixes and polish, **we strongly recommend installing as Loose Files** (leave *"Package as All-in-One UFS2 `.ffpkg`"* **unchecked** in the Builder):
> - **Loose Files (`game/fefw.nup` + `eboot.bin`):** When a new update is released, connect your PS5 in the Builder — it **auto-detects `PPSA99206`** and opens the **Fast Update** panel in Section 3 (**Deploy to PS5**). From there you can click **`Build & Push Update (eboot.bin + INI)`** (or **`Send Selected Update to PS5`**) to patch only `eboot.bin` + `ObeliskChamber.ini` in **seconds** without ever re-uploading the 28 GiB RomFS or touching your `saves/`!
> - **All-in-One `.ffpkg` (ShadowMountPlus):** Creates a single immutable UFS2 image (~29 GiB). Best suited for final archival installs, because updating `eboot.bin` inside an `.ffpkg` requires repacking and re-uploading the entire image.

---

## Controls & Shortcuts on PS5

| Shortcut / Control | Action |
|---|---|
| **`L1 + R1 + OPTIONS`** (or `Create + OPTIONS`) | Open / Close **PS5 Control Deck** |
| **`L3 + R3`** | Cycle **FPS HUD** (`Full` → `Compact` → `Off`) |
| **`Circle`** | Close PS5 Control Deck / Cancel OSK |
| **`Cross` / `Square` / `Triangle` / `OPTIONS`** *(in OSK)* | Type / Backspace / Shift / Confirm Name |

---

## Quick Start

> [!TIP]
> **Windows 10/11 & Linux Universal Launcher:** Use **[PS5RecompHub](https://github.com/Cloudiny/ps5-recomp-windows/releases/latest)** — it pre-installs `.NET 10`, `ps5-kit-v1`, and the isolated WSL2 runtime automatically on Windows 10/11 (or runs natively on Linux with 1-click `~/ps5-kit` setup) and pulls the latest `PS5FefwBuilder` `.AppImage` for you.

### 1. Install the Open-Source PS5 Homebrew SDK (`ps5-kit`)

This project uses exclusively open-source PS5 homebrew toolchains (`ps5-payload-dev/sdk`, `pacbrew-repo`, `mihawk-99/PS5_PayloadSDK`, `PS5_Vulkan`, `PS5_Mesa`, LLVM/Clang). **No proprietary Sony SDK is required or supported.**

Download and extract **`ps5-kit-v1`** from the shared **[`Cloudiny/ps5-kit`](https://github.com/Cloudiny/ps5-kit/releases/tag/ps5-kit-v1)** repo into `~/ps5-kit` (the Linux AppImage auto-detects `~/ps5-kit` with zero environment variables required):

> [!NOTE]
> Extract **without** `--strip-components=1` — `ps5-kit-v1.tar.zst` contains `kit/`, `tools/`, and `ref/` directly at the archive root.

```bash
mkdir -p ~/ps5-kit
curl -L -o ps5-kit-v1.tar.zst \
  https://github.com/Cloudiny/ps5-kit/releases/download/ps5-kit-v1/ps5-kit-v1.tar.zst
curl -L -o ps5-kit-v1.tar.zst.sha256 \
  https://github.com/Cloudiny/ps5-kit/releases/download/ps5-kit-v1/ps5-kit-v1.tar.zst.sha256
sha256sum -c ps5-kit-v1.tar.zst.sha256
tar --zstd -xf ps5-kit-v1.tar.zst -C ~/ps5-kit
ls ~/ps5-kit   # Expected: kit/  ref/  tools/
```

Alternatively, from a git checkout you can auto-download & verify it with:

```bash
python3 scripts/setup_ps5_sdk.py --download
# Or point to a custom extraction path:
export FEFW_PS5_SDK_SRC=/path/to/ps5-kit
```

Expected layout in `~/ps5-kit`:
- `kit/kit.json`
- `kit/lib/libvulkan_radeon.ps5.a`
- `kit/sdk/target/lib/libps5platform.a`
- `tools/bin/{clang, ld.lld, llvm-nm, ps5-native-tool}`

### 2. Linux Host Dependencies (**`.NET 10.0 Runtime`** Required)

> [!IMPORTANT]
> The bundled offline SPIR-V shader translator (`spirv_harness.dll`) targets **`Microsoft.NETCore.App 10.0.0`**. `.NET 8` / `.NET 9` will not run it (`v0.1.6+` checks for `.NET 10.0` fail-fast before starting any build).

- **Arch / CachyOS / SteamOS:** `sudo pacman -S --needed python python-pyqt6 python-pillow python-zstandard dotnet-runtime zstd`
- **Ubuntu / Debian / Mint / WSL2:** `sudo apt install python3 python3-pyqt6 python3-pil python3-zstandard dotnet-runtime-10.0 zstd`
  *(If your distro's apt feed does not ship `dotnet-runtime-10.0` yet, install it cleanly via Microsoft's official script: `curl -sSL https://dot.net/v1/dotnet-install.sh | bash -s -- --channel 10.0 --runtime dotnet --install-dir /usr/local/share/dotnet && sudo ln -sf /usr/local/share/dotnet/dotnet /usr/local/bin/dotnet`.)*
- **Fedora:** `sudo dnf install python3 python3-pyqt6 python3-pillow python3-zstandard dotnet-runtime-10.0 zstd`

### 3. Run via PS5RecompHub (Recommended) or Headless CLI Engine (`PS5FefwBuilder`)

1. **Recommended (Windows 10/11 & Linux):** Launch **Fire Emblem: Fortune's Weave** directly from **[PS5RecompHub](https://github.com/Cloudiny/ps5-recomp-windows/releases/latest)** — it automatically downloads the latest headless **`PS5FefwBuilder-v0.1.12-linux-x64.AppImage`** engine and manages the desktop UI, WSL2/Linux toolchain, artwork, mods, saves, and FTP deploy.
2. **CLI / Direct Linux Engine:**
   ```bash
   chmod +x PS5FefwBuilder-v0.1.12-linux-x64.AppImage
   ./PS5FefwBuilder-v0.1.12-linux-x64.AppImage --check
   ```
3. **Recommended (FTP Deploy):** Connect to your PS5 (`ftpsrv` on port `2121`), select your decrypted Switch 2 dump folder (`exefs/` + `romfs/`), optionally choose a Cover image in **Section 2 (PS5 Layout & Art)**, keep **`.ffpkg` unchecked** for fast future updates, and click **Build + Deploy to PS5**.
4. **Manual USB / ShadowMount Copy (`v0.1.6+`):** The output folder `out/PPSA99206-vulkan/` contains zero build intermediates or symlinks (build intermediates live in the sibling `.work-PPSA99206/` folder). You can copy `PPSA99206-vulkan/` cleanly to USB and mount it with ShadowMount — `eboot.bin` automatically detects `/app0/game/fefw.nup` and stores writable `saves/`, `logs/`, and `ObeliskChamber.ini` under `/data/fefw-ps5/`.
5. **Updating later:** Launch the new AppImage, connect your PS5, and click **`Build & Push Update (eboot.bin + INI)`** in Section 3 (make sure the game is closed on PS5 first). Your `saves/` are never touched.

---

## Installing Translation & Custom RomFS Mods (`v0.1.10+`)

The PS5 runtime natively overlays loose RomFS mod files on top of the monolithic `game/fefw.nup` — **no need to unpack or repack `fefw.nup` or edit `Fs.bin.zst`**.

1. **Copy the mod's `romfs/` folder to your PS5 via FTP:**
   - **Loose Files / FTP install:**
     ```text
     /mnt/ext1/fefw-ps5/mods/<ModName>/romfs/...
     ```
     *(Replace `/mnt/ext1` with `/data` or `/mnt/usb0` if you installed to another storage root. Emulator-style Title ID folders such as `mods/04007EF01F8AE000/<ModName>/romfs/...`, uppercase `RomFS/`, and accented/UTF-8 names like `Tradução PT-BR` are all supported automatically.)*
   - **`.ffpkg` / USB ShadowMount install:**
     ```text
     /data/fefw-ps5/mods/<ModName>/romfs/...
     ```
   - Example for a `pt-BR` translation replacing English text (`Msg/USen/`):
     ```text
     /mnt/ext1/fefw-ps5/mods/Traducao PT-BR/romfs/Msg/USen/System.msbt.zst
     /mnt/ext1/fefw-ps5/mods/Traducao PT-BR/romfs/Msg/USen/Tutorial.msbt.zst
     /mnt/ext1/fefw-ps5/mods/Traducao PT-BR/romfs/Msg/USen/0_ISM_c01.msbt.zst
     ...
     ```
2. **Match the game's active language to the folder the translation replaces:**
   > [!IMPORTANT]
   > Most fan translations (including `pt-BR`) overwrite the **US English** files inside `romfs/Msg/USen/`. If your PS5 system language is set to Portuguese or another language, open the **PS5 Control Deck** (`L1 + R1 + OPTIONS`), set **Language (Restart)** to **`English (US)`**, and restart the game so it reads `Msg/USen/` (and your translated overlay files).
3. **Verify the mod loaded:**
   Check `<data_root>/logs/fefw_boot.log` after launching — you should see:
   ```text
   mods: Traducao PT-BR: RomFS from /mnt/ext1/fefw-ps5/mods/Traducao PT-BR/romfs
   fs: romfs overlay '/mnt/ext1/fefw-ps5/mods/Traducao PT-BR/romfs': <N> files
   mods: 1 RomFS mod(s), <N> files from mods
   ```
   *(To temporarily disable a mod without deleting it, rename its folder to start with `_` or `-`, e.g. `_Traducao PT-BR`.)*

---

## Building from Source (Clean Clone)

```bash
git clone https://github.com/Cloudiny/fefw-ps5-recomp.git
cd fefw-ps5-recomp
python3 scripts/make_appimage.py
./out/PS5FefwBuilder-v0.1.12-linux-x64.AppImage --check
```

---

## Windows 10/11 Setup (WSL2 Builder)

1. Enable WSL2 in an Administrator PowerShell and reboot:
   ```powershell
   wsl --install --no-distribution
   ```
2. Extract the offline `PS5FefwBuilder-v<VER>-windows-x64.zip` (when published) to a short path such as `C:\PS5FefwBuilder\` and run `PS5FefwBuilder.exe`.
3. **Troubleshooting:**
   - `"The offline WSL filesystem is missing"` → Make sure you extracted the complete offline Windows ZIP (containing `wsl\wsl-rootfs.tar`), not a source-only archive.
   - `0x80370102` → Enable hardware virtualization (Intel VT-x / AMD-V) in BIOS/UEFI and ensure *Virtual Machine Platform* is enabled.

---

## Architecture Highlights

- **Upstream immutable (`third_party/upstream/`):** Upstream C++20 `nxrecomp` + `nxrt` is kept unmodified; PS5 OS shims (`ps5/win32_compat/windows.h`, `ps5/fefw_ps5_va.h`, `ps5/fefw_overlay_ps5.cpp`, `ps5/fefw_platform_ps5.cpp`, `ps5/fefw_stubs_ps5.cpp`) isolate all PlayStation 5 platform code.
- **39-bit Guest VA Layout & 12 GiB Lazy Demand-Commit DMEM:** Keeps every contiguous reservation within PS5 kernel limits while preserving full Switch 2 virtual address space compatibility.
- **Monolithic RomFS (`game/fefw.nup`):** Packs all 252,686 loose RomFS files into a single indexed `.nup` archive for fast PS5 I/O and fast FTP transfer.
- **GPU ASTC→BC7 Transcoding (`[gfx] astc_gpu = on`):** Hardware-verified on PS5 RADV `NAVI21` integrated GPU so all character/UI ASTC textures render crisply at full speed.

---

## Licensing & Attribution

- PS5 platform layer, Fire Emblem Control Deck & HUD, DualSense `swkbd` OSK, Builder GUI, and packaging scripts are licensed under **GPL-3.0-or-later** ([LICENSE](LICENSE)) with **GPLv3 Section 7(b) Author Attribution** ([NOTICE](NOTICE)): the brief PS5 startup boot toast (`PS5 PORT // GITHUB.COM/CLOUDINY`), in-game Control Deck credit (`GITHUB.COM/CLOUDINY`), and Builder repo attribution are designated as *Appropriate Legal Notices* and **must be preserved (do not remove)** in redistributed or modified builds.
- Upstream PC static recompilation: [ObeliskChamber](https://github.com/xinthefreefallxai/ObeliskChamber) & [fefw-recomp](https://github.com/metrist38/fefw-recomp) (`GPL-3.0`, preserved under `third_party/upstream/`); see [CREDITS.md](CREDITS.md) for full third-party attribution.
- PS5 Homebrew Toolchain & Vulkan: `ps5-payload-dev/sdk`, `PS5_Vulkan`, `PS5_Mesa`, `SvenGDK/UFS2Tool` (`BSD-2-Clause`).

---

*This port is free and open source. If you'd like to support ongoing PS5 recompilation work (completely optional): [Buy Me a Coffee](https://buymeacoffee.com/Cloudiny).*
