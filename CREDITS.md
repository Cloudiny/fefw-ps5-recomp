# Credits, Third-Party Licenses & Legal Notice

---

## License & Author Attribution (GPLv3 Section 7(b))

`fefw-ps5-recomp` is distributed under the **GNU General Public License v3.0 or later (`GPL-3.0-or-later`)** — see [LICENSE](LICENSE) and [NOTICE](NOTICE).

Under **GPL-3.0-or-later Section 7(b)** ([NOTICE](NOTICE)), the brief PS5 startup boot toast (`PS5 PORT // GITHUB.COM/CLOUDINY`), the discreet in-game Control Deck credit (`GITHUB.COM/CLOUDINY`), and the Desktop Builder repository attribution are designated as *Appropriate Legal Notices* and **must not be removed** in redistributed, packaged, or modified builds.

Vendored upstream notices from [`ObeliskChamber`](https://github.com/xinthefreefallxai/ObeliskChamber) / [`fefw-recomp`](https://github.com/metrist38/fefw-recomp) are preserved verbatim under `third_party/upstream/`. This project grants **no rights** to any copyrighted game data, executable code, artwork, or trademarks belonging to Nintendo, Intelligent Systems, Sony Interactive Entertainment, or third-party studios.

---

## Upstream & Engineering Credits

- **[`Cloudiny`](https://github.com/Cloudiny/fefw-ps5-recomp)** — PlayStation 5 native platform layer (`ps5/`), `NXSPACK1` offline Ampere SPIR-V shader prewarm pipeline, Fire Emblem Slate-Teal & Gold Control Deck / 5-pos FPS & FSR 1/NIS HUD, native DualSense `swkbd` OSK, Desktop Builder (`PS5FEFWBuilder`), and Linux AppImage / Windows WSL2 packaging.
- **[`ObeliskChamber`](https://github.com/xinthefreefallxai/ObeliskChamber) & [`fefw-recomp`](https://github.com/metrist38/fefw-recomp)** — Static AArch64-to-C++ recompiler, Horizon OS / NVN2 HLE runtime (`nxrt`), and Ampere shader translation (`third_party/upstream/`, `GPL-3.0`).
- **[`ps5-payload-dev/sdk`](https://github.com/ps5-payload-dev/sdk)** & **PS5 Homebrew Community (`ps5-kit`, `ftpsrv`, `shadowmount`)** — Open-source PS5 payload SDK, `x86_64-sie-ps5` toolchain, passive FTP deploy, and ShadowMountPlus `.ffpkg` mounting.
- **[`PS5_Mesa`](https://gitlab.freedesktop.org/mesa/mesa)** (Mesa RADV & NAK for PS5) — Open-source AMD RDNA 2 (`NAVI21`) Vulkan driver (`libvulkan_radeon.ps5.a`, `MIT`).
- **[`SvenGDK/UFS2Tool`](https://github.com/SvenGDK/UFS2Tool)** — BSD-2-Clause `.NET` UFS2 `.ffpkg` image creator (`tools/ufs2tool/`).
- **[glslang](https://github.com/KhronosGroup/glslang), [SPIRV-Tools](https://github.com/KhronosGroup/SPIRV-Tools), [FFmpeg](https://ffmpeg.org/), [zstd](https://github.com/facebook/zstd)** — Offline shader compilation & validation, media decoding, and Zstandard decompression (`BSD-3-Clause` / `Apache-2.0` / `LGPL`).
- **[PyQt6](https://riverbankcomputing.com/software/pyqt/), [Pillow](https://python-pillow.org/), [LIEF](https://lief.re/)** — Cross-platform Desktop GUI, 4K `BC7_UNORM` DDS cover encoder, and Windows launcher packaging (`GPL-3.0` / `MIT-CMU` / `Apache-2.0`).

---

## Trademark & Non-Affiliation Disclaimer

`fefw-ps5-recomp` is an independent, non-commercial engineering project and is **not affiliated with, authorized by, or endorsed by Nintendo, Intelligent Systems, or Sony Interactive Entertainment**. No copyrighted game assets, ROM dumps, encryption keys, or third-party artwork are included.
