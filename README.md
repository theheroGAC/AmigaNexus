# AmigaNexus

**AmigaNexus** is an exclusive PlayStation Vita Amiga emulator and game launcher featuring an **Amiga Vision-inspired dual-pane interface without tabs**, built on the UAE4ALL2 HD Vita core.

---

## Overview

AmigaNexus replaces multi-tab emulator menus with a unified, zero-tab **Amiga Vision** wireframe UI designed for smooth 60 FPS browsing on PlayStation Vita (`960x544`), while keeping 100% of UAE4ALL2 HD's emulation and media capabilities accessible through `[ System & Drives ]` and `< Back` navigation.

### Key Highlights

- **No-Tab Amiga Vision UI**: `#02040A` dark backdrop, `2px` `#28C4FF` chamfered wireframe panels, silver-to-cyan gradient highlight bar, pre-scaled cover preview, live **AMIGA HW** telemetry & hardware LED sidebar, and structured bottom-right `INFO` panel.
- **Smooth Performance**:
  - Pre-rendered wireframe background and highlight surfaces
  - One-shot pre-scaled cover art & savestate thumbnails (`SDL_BlitSurface` per frame)
  - RAM-cached Kickstart availability, WHDLoad lists, favorites/recents, and HDF geometry checks
  - `1024`-entry TTF glyph/string cache with smooth D-Pad & analog auto-repeat + touch support
- **Dual-Path Compatibility (`amiganexus` + `uae4all`)**:
  - Stores AmigaNexus configs, cache, savestates, screenshots, covers, and backups in `ux0:/data/amiganexus/` so existing UAE4ALL2 HD setups are preserved.
  - Automatically falls back to `ux0:/data/uae4all/` and `uma0:/` for Kickstart ROMs, Game Libraries, WHDLoad installs, Covers, Sounds, and Custom Fonts.
- **Color-Coded Format Badges**:
  - Distinct visual badges across Library and Browser rows for `CD32`/`CHD`/`ISO`/`CUE`/`M3U`, `ADF`/`ADZ`/`DMS`/`IPF`/`FDI`, `WHD`, `HDF`, `LHA`/`LZH`/`ZIP`, `ROM`/`KICK`, and `ASF`/`BOXART`/`PNG`/`JPG`.
- **Upgraded Hardware LEDs**:
  - In-game OSD status bar featuring rounded 3-tone gradient LED capsules with transparent drop-shadow track digits (`PWR`, `DF0-DF3`, `HD`/`CD`, `FPS`) plus glowing hardware diodes in the UI.
- **Screenshot-to-Boxart Capture**:
  - Snap aspect-corrected gameplay frames directly as boxart from the in-game Quick Menu (`Save Screen as Boxart`) or browse any screenshot in `ux0:/data/amiganexus/screenshots/` via Library `Circle` -> `Boxart Cover` -> `Use Screenshot (PNG/JPG)`.

---

## Supported Formats & Hardware

| Category | Supported Features |
| --- | --- |
| **Amiga Models** | Amiga 500 (KS 1.2 / 1.3), A500+, A600, A1200 (KS 3.0 / 3.1 / Fast RAM), A4000, CD32, CDTV, Custom ROM |
| **Chipset & CPU** | `68000` / `68020` (`7`, `14`, `28`, `56 MHz`), `OCS` / `ECS` / `AGA`, Normal / Immediate / Improved Blitter, Cycle-Exact |
| **Memory** | Chip RAM (`512 KB` – `2 MB`), Slow RAM (`512 KB` – `1.5 MB`), Fast RAM (`1 MB` – `8 MB`) |
| **Floppy Images** | `.adf`, `.adz`, `.dms`, `.ipf` (CapsLib), `.fdi`, `.zip` across 4 drives (`DF0:` – `DF3:`), write-protect & drive click audio |
| **Hard Disks (HDF)** | Up to 4 `.hdf` slots, RDB/OFS/FFS geometry analyzer, backup creator, blank `.hdf` generator (`10` – `512 MB`), HD Directory boot |
| **WHDLoad** | Native `.lha` / `.lzh` installer, pre-bundled `whdload_base` binaries (`WHDLoad`, `CD32`, `DIC`, `Patcher`, `RawDIC`, `WArc`) & `RTB`/`PAT`, custom slave args |
| **Amiga CD32** | Akiko CD controller, `.chd`, `.iso`, `.cue`+`.bin`, `.m3u` multi-disc playlists, `.nrg`, `.mds`, `.ccd`, 1KB EEPROM NVRAM, CD32 button remap |
| **Video & Shaders** | `Point`, `Bilinear`, `Sharp Bilinear`, `CRT Lottes`, `CRT Hyllian`, `CRT Scanlines`, `CRT Aperture`, `Composite TV`, `LCD3x`, `Scale2x`, CRT Curvature, PAL/NTSC, Auto Display/Crop |
| **Audio & MIDI** | `22050` / `44100` / `48000 Hz`, Mono/Stereo, Stereo Separation, Serial MIDI Synth capture |
| **Controls** | 4-pad custom remap + named `.cfg` per-game profiles, touch & analog mouse, Right Stick quick actions, Autofire, Pinball mode, 3D Virtual Keyboard |
| **Savestates & Tools** | 11 slots (Slots 1–10 + Auto) with thumbnails & `.asf` export/import, `444 MHz` / `333 MHz` Vita clocks, wireless FTP server (`ftpvita`, port `1337`), LiveArea graphics |

---

## Controls

### Launcher & Library

| Input | Action |
| --- | --- |
| **D-Pad Up / Down / Left Analog** | Navigate game list / adjust active option |
| **D-Pad Left / Right** | Jump alphabetically (Library/Browser) or cycle option values |
| **L / R Triggers** | Fast page scroll (`18` rows) |
| **Cross (`X`)** | Launch game / open folder / execute item |
| **Circle (`O`)** | Library Actions (`Search`, `Boxart Cover`, `Mount Only`, `System Hub`) / Back in submenus |
| **Triangle (`/\`)** | Toggle Favourite (Library) / A-Z Jump (Browser) / Quick Actions in submenus |
| **Square (`[]`)** | Rebuild Library Index / Eject slot / Install LHA (WHDLoad) |
| **Select** | Cycle Library Filter (`ALL`, `FAV`, `REC`, `DF0`, `HDF`, `WHD`, `LHA`, `CD32`) / Switch Storage Partition (`ux0:`, `uma0:`, `imc0:`, `xmc0:`) |
| **Start** | Boot / Resume Amiga |
| **Front Touchscreen** | Tap to highlight, tap selected row again to launch/open |

### In-Game Quick Access

| Input | Action |
| --- | --- |
| **Select** | Open main AmigaNexus menu |
| **Select + L** | Open In-Game Quick Menu (Save/Load, VKBD, Swap Disks, Shaders, Take Screenshot, Save Screen as Boxart) |
| **Select + R** | Toggle Virtual Keyboard (`VKBD`) |
| **Select + Start** | Toggle Turbo Mode |

---

## PS Vita Installation & Folder Layout

1. Install [`AmigaNexus.vpk`](AmigaNexus.vpk) via VitaShell on your PlayStation Vita.
2. Copy legally acquired Kickstart ROMs into:
   ```text
   ux0:/data/amiganexus/kickstarts/
   ```
   *(If you already use UAE4ALL2 HD, AmigaNexus also detects ROMs, games, WHDLoad installs, and covers inside `ux0:/data/uae4all/` and `uma0:/data/uae4all/` automatically.)*
3. Copy game images (`.adf`, `.ipf`, `.hdf`, `.lha`, `.chd`, `.iso`, `.cue`) into `ux0:/data/amiganexus/roms/` (or customize scanned folders via `ux0:/data/amiganexus/library_roots.txt`).
4. Launch **AmigaNexus** from LiveArea.

### Data Directory Structure

```text
ux0:/data/amiganexus/
├── conf/           Per-game .conf and controller remap_*.cfg profiles
├── covers/         Game boxart (.png / .jpg) saved or downloaded
├── kickstarts/     Kickstart BIOS ROM images
├── roms/           Floppy, HDF, LHA, and CD32 game images
├── saves/          Savestate .asf files, thumbnails, and cd32.nvram
├── screenshots/    Full-resolution captured screenshots
├── sounds/         Optional floppy_drive.ogg / hard_drive.ogg overrides
├── whdload/        Installed WHDLoad game packages
└── backups/        HDF backup copies
```

---

## Kickstart ROM Options, Functions & MD5 Checksums

In **System Hub -> Hardware -> Kickstart ROM**, you can cycle through **18 Kickstart profiles** (`Left / Right`) or press **`Square ([])`** to browse any custom `.rom` / `.bin` file manually.  
AmigaNexus scans `ux0:/data/amiganexus/`, `ux0:/data/uae4all/`, `uma0:/data/amiganexus/`, and `uma0:/data/uae4all/` (checking `kickstarts/`, `kick/`, `kickstart/`, `bios/`, `roms/`, and root) using both primary filenames and common Amiga Forever / TOSEC / WHDLoad aliases.

### How Each ROM Option Works

- **Auto-Selection (Presets & Game Launch)**: When launching a Floppy, HDF, WHDLoad package, or CD32 image from the Library or choosing a machine in **Quick Amiga Presets**, AmigaNexus automatically selects the best matching Kickstart available on your Vita:
  - **Floppy / Classic OCS**: prefers **KS 1.3** (`kick13.rom` / `kick34005.A500`), falling back to CDTV 1.3, KS 1.2, KS 2.04, KS 2.05, or KS 3.1.
  - **Hard Disk / WHDLoad**: prefers **KS 3.1 A1200** (`kick31.rom` / `kick40068.A1200`), falling back to A600 3.1, A4000 3.1, KS 3.0, or KS 2.04.
  - **Amiga CD32**: requires **CD32 Kickstart 3.1** (`kick40060.CD32`) together with **CD32 Extended ROM** (`kick40060.CD32.ext`, or a combined 1 MB CD32 ROM).
- **WHDLoad Kickemu Relocation (`RTB`/`PAT`)**: AmigaNexus bundles the official `.RTB` and `.PAT` relocation files inside `app0:/data/whdload_base/Devs/Kickstarts/` and deploys compatible Kickstarts alongside them so WHDLoad games requiring `kick33180.A500`, `kick34005.A500`, `kick39106.A1200`, `kick40068.A1200`, or `kick40068.A4000` work automatically.
- **Cloanto Amiga Forever (`rom.key`)**: Encrypted ROMs from Amiga Forever are supported automatically when `rom.key` is placed in the same `kickstarts/` folder. *(MD5 hashes below refer to standard unencrypted / decrypted raw ROM dumps.)*
- **Custom ROM (`[]` Browse)**: Point Slot 4 to AmigaOS `3.2` / `3.2.2` (`kick47102.A1200`, `kick32.rom`), `DiagROM`, or any homebrew Kickstart.
- **AROS (`aros-amiga-m68k-rom.bin`)**: Free open-source Kickstart replacement (requires both main + `aros-amiga-m68k-ext.bin`); lets you boot compatible software without copyrighted Commodore ROMs.

### Complete ROM Slots & MD5 Reference

| Slot | UI Option | Primary File | Accepted Aliases | Size | MD5 Checksum (Standard Unencrypted) | Purpose |
| --- | --- | --- | --- | --- | --- | --- |
| `0` | **KS 1.2 (A500)** | `kick12.rom` | `kick33180.A500`, `amiga-os-120.rom`, `kick1.2.rom` | 256 KB | `85ad74194e87c08904327de1a9443b7a` | Early 1987–1989 A500 floppies picky about 1.2 |
| `1` | **KS 1.3 (A500)** | `kick13.rom` | `kick34005.A500`, `amiga-os-130.rom`, `kick1.3.rom` | 256 KB | `82a21c1890cae844b3df741f2762d48d` | Classic A500 default; runs most OCS/ECS floppies |
| `2` | **KS 2.04 (A500+)** | `kick20.rom` | `kick37175.A500`, `amiga-os-204.rom`, `kick204.rom`, `kick2.04.rom` | 512 KB | `dc10d7bdd1b6f450773dfb558477c230` | A500+ ECS titles & Workbench 2.0 apps |
| `3` | **KS 3.1 (A1200)** | `kick31.rom` | `kick40068.A1200`, `amiga-os-310-a1200.rom`, `kick3.1.rom` | 512 KB | `646773759326fbac3b2311fd8c8793ee` | Main A1200 AGA, WHDLoad, and HDF Workbench 3.1 |
| `4` | **CUSTOM** | `kickcustom.rom` | `custom.rom`, `kick32.rom`, `kick322.rom`, `kick47102.*`, `diagrom.rom` | Varies | *User-supplied* | AmigaOS 3.2/3.2.2, DiagROM, or browsed `.rom`/`.bin` |
| `5` | **AROS** | `aros-amiga-m68k-rom.bin` | `aros.rom` (+ `aros-amiga-m68k-ext.bin` / `aros-ext.bin`) | Varies | *Depends on AROS build* | Open-source Kickstart + Ext replacement |
| `6` | **CD32** | `kick40060.CD32` | `amiga-os-310-cd32.rom`, `kick31cd32.rom`, `cd32.rom` | 512 KB | `5f8924d013dd57a89cf349f4cdedc6b1` | CD32 main ROM (required for CD32 Akiko/ISO/CHD) |
| `6` | *(CD32 Ext)* | `kick40060.CD32.ext` | `amiga-os-310-cd32-ext.rom`, `cd32ext.rom`, `cd32.ext` | 512 KB | `bb72565701b1b6faece07d68ea5da639` | Mandatory CD32 Extended ROM paired with slot `6` |
| `7` | **1.1 NTSC (A1000)** | `kick31034.A1000` | `amiga-os-110-ntsc.rom` | 256 KB | `0b8442c311caa54fb12ec88eaaa9facf` | Early 1985 NTSC Amiga 1000 compatibility |
| `8` | **1.1 PAL (A1000)** | `kick32034.A1000` | `amiga-os-110-pal.rom` | 256 KB | `1fa1f93d3d7b51271dd1356b8b2b45a9` | Early 1986 PAL Amiga 1000 compatibility |
| `9` | **A500 1.2** | `kick33180.A500` | `amiga-os-120.rom`, `kick12.rom`, `kick1.2.rom` | 256 KB | `85ad74194e87c08904327de1a9443b7a` | Explicit A500 rev 33.180 dump (also WHDLoad kickemu) |
| `10` | **A500 2.0** | `kick37175.A500` | `amiga-os-204.rom`, `kick20.rom`, `kick204.rom` | 512 KB | `dc10d7bdd1b6f450773dfb558477c230` | Explicit A500+ rev 37.175 dump |
| `11` | **A600 2.05** | `kick37350.A600` | `amiga-os-205-a600.rom`, `kick205.rom`, `kick600.rom` | 512 KB | `465646c9b6729f77eea5314d1f057951` | Amiga 600 IDE / ECS preset |
| `12` | **A600 3.1** | `kick40063.A600` | `amiga-os-310-a600.rom`, `kick31.rom`, `kick40068.A1200` | 512 KB | `e40a5dfb3d017ba8779faba30cbd1c8e` | 68000 ECS Kickstart 3.1 for A500+/A600 |
| `13` | **A1200 3.0** | `kick39106.A1200` | `amiga-os-300-a1200.rom`, `kick30.rom`, `kick3.0.rom` | 512 KB | `b7cc148386aa631136f510cd29e42fc3` | Stock A1200 AGA 3.0 (demos/games needing 39.106) |
| `14` | **A1200 3.1** | `kick40068.A1200` | `amiga-os-310-a1200.rom`, `kick31.rom`, `kick3.1.rom` | 512 KB | `646773759326fbac3b2311fd8c8793ee` | Explicit A1200 rev 40.068 (AGA & WHDLoad) |
| `15` | **A4000 3.0** | `kick39106.A4000` | `amiga-os-300-a4000.rom`, `kick30.rom` | 512 KB | `9b8bdd5a3fd32c2a5a6f5b1aefc799a5` | Amiga 4000 desktop OS 3.0 ROM |
| `16` | **A4000 3.1** | `kick40068.A4000` | `amiga-os-310-a4000.rom`, `kick31.rom` | 512 KB | `9bdedde6a4f33555b4a270c8ca53297d` | Used by A4000 preset & WHDLoad A4000 kickemu |
| `17` | **CDTV 1.3** | `kick13.rom` + `kick34005.CDTV` | `amiga-os-130-cdtv-ext.rom`, `cdtv.rom` | 256 KB + 256 KB | `82a21c1890cae844b3df741f2762d48d` + `89da1838a24460e4b93f4f0c5d92d48d` | Commodore CDTV (KS 1.3 + CDTV Extended ROM) |

---

## Building from Source

Requires **VitaSDK**, **CMake**, **Ninja**, and Vita libraries (`SDL`, `SDL_image`, `SDL_ttf`, `vita2d`, `vitashaders`, `ftpvita`, `curl`, `ssl`, `crypto`, `libarchive`, `vorbisfile`, `zlib`).

```bash
export VITASDK=/usr/local/vitasdk
export PATH=$VITASDK/bin:$PATH

cmake -S . -B build_vita -G Ninja -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake
ninja -C build_vita amiganexus.vpk
```

The compiled package is written to `build_vita/AmigaNexus.vpk` and copied to `AmigaNexus.vpk` at the repository root.

---

## Credits & Acknowledgements

AmigaNexus builds upon the work of the UAE4ALL, UAE4ALL2 HD Vita, and VitaSDK communities:

- **Chui**, **john4p**, **TomB**, **notaz**, **Bernd Schmidt**, **Toni Wilen**, **Pickle**, **smoku**, **AnotherGuest**, **Lubomyr**, **pelya** — UAE & UAE4ALL / UAE4ALL2 core
- **Cpasjuste**, **rsn8887** — PlayStation Vita & SDL ports, shaders, and emulator improvements
- **theheroGAC** — UAE4ALL2 HD Vita (`UAE4ALL2-HD-VITA`), WHDLoad, CD32, HDF Manager, Library & UI architecture
- **Xerpi**, **frangarCJ**, **Timothy Lottes** — `vita2d`, `vita-shader-collection`, and CRT shaders
- **ScHlAuChi**, **wronghands**, **CrashMidnick** — Virtual Keyboard assets and themes

---

## License & Legal Notice

Licensed under the **GNU General Public License** (see [`LICENSE`](LICENSE) and [`copying`](copying)).
This project does **not** include copyrighted Kickstart ROMs, commercial games, or WHDLoad keys/games. Use only legally owned Amiga software and ROM images.
