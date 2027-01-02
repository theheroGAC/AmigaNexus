# AmigaNexus 1.07 (PS Vita)

**AmigaNexus 1.07** (`AMGNXS001`) is a Commodore Amiga emulator for **PlayStation Vita** combining a **MAMEUI 3-pane desktop interface** with the **uae4arm-rpi / libretro** ARM JIT core (GPLv2) and the **VitaUAE-HD** PS Vita runtime backend, featuring full **OpenKick** clean-room Kickstart support + built-in downloader, per-game keyboard remapping & **`Pinball (L/R Alt+Tilt)`** preset, **4-finger multi-touch & Click/Hold Virtual Keyboard**, static **SPS CAPSImg (`.ipf`)** support, **WHDLoad / LHA** with HTTPS downloader, **HDF / VHD / RDB**, **CD32 / CDTV**, crisp **Auto-Screen**, **UAE4ALL2-HD floppy-only drive audio**, selectable **TTF/OTF Fonts**, customizable **LiveArea Game Bubbles**, and **Kickstart ROM Audit**.

> **Important:** No copyrighted Amiga Kickstart ROMs or games are included with AmigaNexus. You may provide your own legally dumped Kickstart ROMs (or Amiga Forever ROMs + `rom.key`), or download the open-source clean-room **OpenKick** ROMs directly inside the app via **WHDLoad / ROMs → Download OpenKick**.

---

## Key Features

- **MAMEUI 3-Pane Desktop UI (`960x544`)**
  - **Customizable Fonts & Adaptive UI Layout**: Choose between **`Vita System (PGF)`**, **`FreeSans (Arial)`**, **`Nimbus Bold`**, **`DejaVu Sans`**, **`DejaVu Mono`**, **`DejaVu Serif`**, or load custom `.ttf` / `.otf` fonts from `ux0:data/amiganexus/fonts/`, with **4 font sizes** (`8 pt`, `10 pt`, `12 pt`, `14 pt`) that automatically reflow list rows, modal rows, and auto-fit all labels and button bars so text never overlaps.
  - **Live-switchable themes**: `MAMEUI Dark Pro`, `MAMEUI Classic Light`, `Amiga Workbench`, and **`OLED Arcade`** (pitch-black OLED 2-pane split layout with borderless list, teal highlight bar, and full-height cover showcase).
  - **6 languages + Auto** (maps PS Vita system language): Italiano, English, Deutsch, Français, Español, Português.
  - **Crisp PS Vita vector button icons** (`Cross`, `Circle`, `Square`, `Triangle`, `L`, `R`, `SELECT`, `START`, `D-PAD`) across the bottom hint bar, modals, pause menu, and virtual keyboard.
  - Quick toolbar (`Library`, `Amiga/JIT`, `WHDLoad`, `Options`, `FTP`, `Theme`, `About/Credits`), live clock, battery percentage, and `JIT` status pill.
  - Category tree with live counters (`All`, `Favorites`, `Recent`, **`Most Played`**, `WHDLoad`, `LHA`, `Floppy`, `Hard Disk`, `CD32 / CDTV`, `Config (.uae)`, `Amiga Systems`, plus up to **8 Custom Categories / Tabs**).
  - **Custom Categories / Tabs**: Create, rename, delete, and assign games to up to 8 custom collections persisted in `ux0:data/amiganexus/custom_cats.cfg` via `+Tab` (standard themes), `TAB+` (`OLED Arcade`), `Amiga/JIT`, or `Options`.
  - Game list with **A–Z alphabet filter bar** (`ALL`, `#`, `A`–`Z`), **Library Sort modes** (`Name A–Z`, `Format`, `Most Played`, `Recent`), **`L + R` Random Game Picker**, format pills, multi-disk counter, favorites (`*`), OSK Search (`SELECT`), and scrollbar.
  - Preview & hardware audit inspector with **automatic covers/boxart** (online download via `libretro-thumbnails` plus in-game **Screenshot-to-Boxart PNG** capture), clickable **SYSTEM AUDIT** panel (**Kickstart & OpenKick ROMs Audit** showing detected filenames, target Amiga model, size, and MD5 prefix), WHDLoad status, and **per-game Playtime & Launch counter**.

- **Amiga Core & ARM JIT**
  - Built on **uae4arm / uae4arm-rpi** (`Chips-fr/uae4arm-rpi`, GPLv2) and the **libretro** core interface with the **VitaUAE-HD** Vita runtime backend (`threads`, `ARM JIT` memory, Picasso96 `RTG`, `bsdsocket`, dynamic `VHD`/`HDF` blockfile, and `WHDLoad` runtime).
  - Supports **68000 / 68010 / 68020 / 68030 / 68040** CPU, FPU (`68881 / 68882 / 68040`), and configurable **ARM JIT** (`1–16 MB` cache, e.g. `8192 KB`).
  - Memory up to **8 MB Chip / 8 MB Zorro II / 64 MB Zorro III / 16 MB Picasso96 RTG**.
  - Supports `bsdsocket.library`, `Fast Copper`, `Immediate Blits`, `Line Doubling`, and `PAL/NTSC`.
  - **5 ready-to-boot presets**: `Amiga 500 (OCS)`, `Amiga 500+ (ECS 4MB)`, `Amiga 1200 (AGA 8MB)`, `A1200 Turbo JIT (68030+FPU 64MB)`, `A4000 JIT+RTG (68040+FPU 16MB)`, plus full **Per-Game Hardware Profiles** (`CPU/JIT`, `JIT Cache`, `DF0–DF3` drives, `HDF 1–4` slots, `Z3/RTG`, `CD32/CDTV`, and custom Kickstart ROMs including 1 MB / Cloanto encrypted ROMs).

- **Full Amiga Format Support**
  - **Floppy**: `.adf`, `.adz`, `.ipf` (**statically linked SPS CAPSImg / CTRaw**), `.dms`, `.fdi`, `.wrp`, `.zip`, with configurable **4 Floppy Drives (`DF0`–`DF3`)**, automatic multi-disk grouping, and live disk swap/eject/browse across all 4 drives from the pause menu (supporting 5+ disk games).
  - **Blank Disk Creators (`.adf` & `.hdf`)**: built-in generator under **Options → Create Blank Disk** to format bootable `880 KB` AmigaDOS `.adf` save disks and `10–40 MB` `.hdf` hard disks directly into the library.
  - **Floppy-Only Drive Audio**: authentic `UAE4ALL2-HD` OGG floppy drive audio (`floppy_drive.ogg`: motor spin-up, head step, read/write) **enabled exclusively for floppy media** (`ADF/ADZ/IPF/DMS/FDI/WRP`) and automatically disabled for WHDLoad, HDF, CD32, and CDTV, with **independent Master & Floppy volume sliders (`0–100%`)** in Options and Pause Menu.
  - **WHDLoad / LHA**: direct launching of `.lha`, WHDLoad `.zip` archives, and unpacked `.slave` folders with extraction cache, persistent `WHDSaves:`, and a **built-in HTTPS downloader** for `WHDLoad_usr.lha` and `skick346.lha`.
  - **Hard Disk**: up to **4 HDF / VHD slots (`DH0`–`DH3`)** configurable per game or globally, with automatic **RDB (`RDSK`)** detection or single-partition geometry (`32/1/2/512`) and seamless extra-HDF mounting alongside WHDLoad, HDF, or Floppy boots.
  - **CD32 / CDTV**: `.cue` (recommended for CDDA music tracks), `.iso`, `.ccd`, `.nrg`, `.mds` with automatic Kickstart/extended ROM selection and **7-button CD32 pad** mapping.
  - **Configs**: `.uae`.

- **Video, Auto-Screen & HUD**
  - **Crisp Auto-Screen**: combines active display bounds from the core with uniform-border edge scanning (automatically bypassed in Picasso96 RTG modes).
  - **4 screen modes**: `Auto Height 4:3`, `Auto 16:9`, `Full 4:3`, `Pixel Perfect 1:1`.
  - **Scaling filter**: `Sharp (Point)` (default) or `Bilinear`.
  - **CRT Scanlines**: `OFF`, `Light`, `CRT`.
  - **In-Game Amiga LEDs & HUD**: `PWR`, `DF0`–`DF3`, `HD`, `CD`, `JIT`, `FF`, optional `FPS` counter, plus top-right **`TURBO`** indicator and toggle toast notification.

- **Additional Features**
  - **LiveArea Game Bubbles (WHDLoad / LHA / HDF / ADF / CD32)**: Create standalone direct-boot PS Vita LiveArea bubbles with per-game `128x128` 8-bit icons, a **real-time interactive LiveArea sheet preview** (showing live icon, background, positioned startup gate, and manual badge), and deep artwork customization:
    - **Icon, Background & Startup Styles**: Auto Banner, Clean Cover, Red Boing Ball, **Blue Ball** (`Blue & White` Amiga Boing Ball across Icon, Background, and Startup), or custom `.png`/`.jpg` images (`icon0.png` `128x128`, `bg.png` `840x500`, `startup.png` `280x158`).
    - **6 Startup Placement Templates**: PS Vita LiveArea XML styles `a1`, `a2`, `a3`, `a4`, `a5`, and `psmobile`, previewed live on screen.
    - **Official Game Manual (`sce_sys/manual/`)**: Loaded locally from **`ux0:data/amiganexus/manuals/`** (auto-matched to games by clean title, filename stem, or case-insensitive normalized name ignoring `(AGA)`/`(Europe)`/`(Manual)` tags, plus `manual/` inside unpacked WHDLoad folders) or picked from any folder of PNG/JPG scans, single image, or `.zip` manual pack on `ux0:` (naturally sorted and converted to `960x544` LiveArea Manual pages `001.png`–`099.png`; unlike covers, manuals are not downloaded online).
    - Toggleable format badge, custom LiveArea title via Vita OSK, and live progress bar during creation. Launches straight into the game with zero app-switching prompts.
  - **5 Save State slots** per game (`ux0:data/amiganexus/savestates/`). Each slot stores a `.uss` state, a `320x240` PNG preview (`_slotN.png`), and a date/time file (`_slotN.txt`); the Pause Menu displays a **large `368x276` live preview pane** alongside the 5 slots with date/time (`DD/MM HH:MM`) and supports deleting any occupied slot directly with **`Triangle`**.
  - **Exit Autosave**: when returning to the main menu or quitting to LiveArea, the game is saved automatically as `<game>_auto.uss` (with `.png` preview and `.txt` date) and a **`Saving game...`** notice is shown while saving. On the next launch the autosave loads automatically. **Amiga Reset** clears the autosave.
  - **Autosave on Exit toggle**: `Autosave on exit` (`ON`/`OFF`) in **Options** and in the **Pause Menu** (row above `Return to Menu`). With `OFF`, no autosave is written on exit and no autosave is loaded on launch (`Returning to menu...` notice is shown instead).
  - **In-Game PNG Screenshot**: press **`R + Triangle`** during play (with the virtual keyboard closed) to save a `640x480` PNG to `ux0:data/amiganexus/screenshots/<game>_001.png` (incremental numbering up to `_999`). A green confirmation notice appears at the top of the screen.
  - **Multi-Touch Virtual Keyboard** (authentic **two-tone beige `Amiga 500`**, `Amiga 1200`, `Workbench 1.3`, `CDTV`, with DE/FR key layouts, Numpad, up to **4 simultaneous front touch fingers** so modifiers can be held while pressing keys, selectable **`MOD:Click` / Momentary Hold** vs **`MOD:Lock` / Sticky Toggle** modifier mode via the on-screen bar pill or Options/Pause Menu, `L` top/bottom toggle, `R` 4-step transparency, and `L+R` reset).
  - **Built-in Wi-Fi FTP Server** (`ux0:` and `uma0:`, port `1337`), automatically stopped before emulation starts.
  - **Turbo / Fast-Forward**: toggle on/off in-game anytime with **`R + Square`** (displays an on-screen `FAST FORWARD: ON` / `FAST FORWARD: OFF` alert and persistent `TURBO` indicator), or via Pause Menu / Options.
  - **Extended Keyboard Remapping (Visual Key Picker), Autofire, Mouse Sensitivity & 2-Player / PSTV**: map **`Cross`, `Circle`, `Square`, `Triangle`, `L`, `R`** globally (`Options`) or per-game (both in `Amiga/JIT` and live in the **Pause Menu**) by pressing **Cross** on any `Key ...` row to open an interactive **Visual Amiga Keyboard Picker** (D-Pad + Cross or direct touchscreen tap, plus `Square=OFF` / `Triangle=Global`), supporting **`L Alt`, `R Alt`, `L Shift`, `R Shift`, `Ctrl`, `L Amiga`, `R Amiga`, `Help`, `0–9`**, `Space`, `Return`, `Up/Down/Left/Right`, `F1–F10`, `A–Z`, and a 1-click **`Pinball (L/R Alt+Tilt)`** preset (`L = L Alt`, `R = R Alt`, `Cross = Down`, `Circle = Return`, `Square = Space`, `Triangle = L Shift` — with mouse click automatically suppressed on key-mapped Vita triggers for pinball titles like *SlamTilt*). Also includes configurable **Autofire** (`OFF / Fire 1 / Fire 2 / Both` at `6 Hz / 12 Hz / 20 Hz`), **Mouse Sensitivity** (`0.5x–2.2x`), and **2nd Joystick** mode (`Right Stick + R Trigger -> 2P` or wireless **Controller 2** on PS Vita TV / DS3 / DS4).
  - **Playtime Tracker & Statistics**: tracks total playtime and launch count per game in `ux0:data/amiganexus/stats.txt`, displayed in the inspector and sortable via **Most Played**.

---

## Supported Kickstart & OpenKick ROMs (Not Included)

AmigaNexus supports **all Commodore Amiga Kickstart ROM revisions** (256 KB, 512 KB, and 1 MB) plus clean-room **OpenKick** (`lainejones/OpenKick` v1.0.4+, v40.68), verified automatically by **MD5**, **CRC32**, and header signature (`OpenKick`) across `ux0:data/amiganexus/kickstarts/`, `ux0:data/uae4all/kickstarts/`, `ux0:data/uae4arm/kickstarts/`, and any custom Kickstart folder set in Options. Cloanto Amiga Forever encrypted ROMs are also supported when accompanied by `rom.key` in the same folder. OpenKick ROMs can be downloaded inside the app from **WHDLoad / ROMs → Download OpenKick** (auto-resolving the latest GitHub release asset with fallback to `v1.0.4`, alongside OpenKick's MPL-2.0 / GPL-3.0 license files and README). Note that OpenKick's standalone `OpenKick-cd32.rom` is a 512 KB Kickstart-only image (combining it with a CD32 Extended ROM into a 1 MB ROM built with OpenKick ROM Maker is also supported).

| System / Revision | Typical Filenames | Size | Reference MD5 |
|---|---|---|---|
| Kickstart 1.1 (v31.044 NTSC, A1000) | `kick31034.A1000` | 256 KB | `0b8442c311caa54fb12ec88eaaa9facf` |
| Kickstart 1.1 (v32.034 PAL, A1000) | `kick32034.A1000` | 256 KB | `1fa1f93d3d7b51271dd1356b8b2b45a9` |
| Kickstart 1.2 (v33.180, A500/A2000) | `kick33180.A500`, `kick12.rom` | 256 KB | `85ad74194e87c08904327de1a9443b7a` |
| Kickstart 1.3 (v34.005, A500/A1000/A2000/CDTV) | `kick34005.A500`, `kick13.rom` | 256 KB | `82a21c1890cae844b3df741f2762d48d` |
| Kickstart 2.04 (v37.175, A500+/A2000) | `kick37175.A500`, `kick20.rom` | 512 KB | `dc10d7bdd1b6f450773dfb558477c230` |
| Kickstart 2.05 (v37.350, A600 HD) | `kick37350.A600` | 512 KB | `465646c9b6729f77eea5314d1f057951` |
| Kickstart 3.0 (v39.106, A1200) | `kick39106.A1200` | 512 KB | `b7cc148386aa631136f510cd29e42fc3` |
| Kickstart 3.1 (v40.063, A500/A600/A2000) | `kick40063.A600` | 512 KB | `e40a5dfb3d017ba8779faba30cbd1c8e` |
| Kickstart 3.1 (v40.068, A1200) | `kick40068.A1200`, `kick31.rom` | 512 KB | `646773759326fbac3b2311fd8c8793ee` |
| Kickstart 3.0 (v39.106, A4000) | `kick39106.A4000` | 512 KB | `9b8bdd5a3fd32c2a5a6f5b1aefc799a5` |
| Kickstart 3.1 (v40.068, A4000) | `kick40068.A4000` | 512 KB | `9bdedde6a4f33555b4a270c8ca53297d` |
| Kickstart 3.1.4 / 3.2 / 3.2.x (Hyperion) | `kick46143.*`, `kick47096.*`, `kick47102.*`, `kick47111.*` | 512 KB | Auto-detected by filename/size |
| Amiga CD32 Combined (v40.060) | `kick40060.CD32` | 1024 KB | `f2f241bf094168cfb9e7805dc2856433` |
| Amiga CD32 Kickstart (v40.060) | `kick40060.CD32` | 512 KB | `5f8924d013dd57a89cf349f4cdedc6b1` |
| Amiga CD32 Extended ROM (v40.060) | `kick40060.CD32.ext` | 512 KB | `bb72565701b1b6faece07d68ea5da639` |
| Amiga CDTV Extended ROM (v1.0) | `kick34005.CDTV` | 256 KB | `89da1838a24460e4b93f4f0c5d92d48d` (paired with KS 1.3) |
| OpenKick 1.0.4 (A500, v40.68) | `OpenKick-a500.rom` | 512 KB | `14eee27eb9137e03ba9b654570c662ee` |
| OpenKick 1.0.4 (A2000, v40.68) | `OpenKick-a2000.rom` | 512 KB | `ea2b8e4de1594f8ae5d67922d4009e96` |
| OpenKick 1.0.4 (A1200, v40.68) | `OpenKick-a1200.rom` | 512 KB | `10629857491190d484e33520d32ff377` |
| OpenKick 1.0.4 (A4000, v40.68) | `OpenKick-a4000.rom` | 512 KB | `24e656d00aaad5ce4e79b6cbd5a036de` |
| OpenKick 1.0.4 (CD32, v40.68) | `OpenKick-cd32.rom` | 512 KB | `4cbfda4ebe4218d9a660bbfc8cdbf2a7` |

You can also inspect all detected ROMs in **Options / SYSTEM AUDIT → Kickstart & OpenKick Audit**, or override the Kickstart ROM manually per game or globally from **Amiga/JIT → Custom Kickstart**.

---

## Folder Structure (`ux0:`)

AmigaNexus automatically scans `amiganexus`, `uae4all`, `uae4arm`, and any custom folders configured in Options:

```text
ux0:data/amiganexus/
├── kickstarts/        (your own Kickstart ROMs + optional rom.key)
├── games/
│   ├── whdload/       (.lha, WHDLoad .zip, or folders with .slave)
│   ├── floppy/        (.adf, .adz, .ipf, .dms, .fdi, .wrp, .zip)
│   ├── hdf/           (.hdf, .vhd — RDB or single-partition)
│   ├── cd32/          (.cue, .iso, .ccd, .nrg, .mds)
│   └── configs/       (.uae)
├── covers/            (downloaded or in-game captured PNG/JPG boxart)
├── manuals/           (local game manual scans: folders, PNG/JPG, or .zip)
├── savestates/        (slots 1–5 .uss + _slotN.png preview + _slotN.txt date, _auto autosave)
├── screenshots/       (in-game PNG screenshots, R + Triangle)
├── profiles/          (per-game hardware configs)
├── custom_cats.cfg    (custom categories & game memberships)
├── whdload-system/    (installed by the WHDLoad downloader)
├── WHDSaves/          (persistent WHDSaves:)
└── whdload_cache/     (extracted WHDLoad archives)
```

---

## PS Vita Controls

### MAMEUI Launcher
- **D-Pad / Left Stick Up & Down**: Navigate game list and modals (`UP` at row `0` moves focus into the Top Toolbar tabs)
- **D-Pad Left / Right**: Cycle **A–Z Alphabet Filter** (`ALL`, `#`, `A`–`Z`) directly from any game row (or pick tab when focused on Top Toolbar)
- **L / R**: Switch category
- **L + R**: Pick a random game from the current filtered list
- **Cross**: Launch game / confirm / activate focused tab or A–Z filter
- **Square**: Toggle Favorite (Pause/Resume scroll in Credits)
- **Triangle**: Download online cover
- **Circle**: Open Options / close modal / return focus to game list
- **SELECT**: OSK Search
- **START**: About & Auto-Scrolling Credits (with 3D Boing Ball)
- **Front Touch**: Direct tap on toolbar, A–Z filter bar, categories, `SYSTEM AUDIT` box (opens Kickstart/OpenKick Audit), game rows, and inspector buttons

### In-Game
- **D-Pad / Left Stick**: Amiga Joystick (or CD32 pad)
- **Right Stick / Front Touch**: Amiga Mouse
- **L / R**: Left / Right mouse button (automatically suppressed when `L`/`R` are bound to an Amiga key such as `L Alt`/`R Alt`; in CD32 mode: `RW` / `FF`, `L + R`: `Play/Pause`)
- **Cross / Circle / Square / Triangle / L / R**: Remappable globally in Options or per game in Amiga/JIT & Pause Menu (`Standard`, `Platformer: X=Jump / Square=Fire 1`, `Alt`, or **`Pinball: L/R Alt + Tilt/Space/Shift`**, plus `Fire 2`, `Space`, and pressing **Cross** on `Key ...` opens a visual Amiga keyboard picker to assign `L Alt`, `R Alt`, `L Shift`, `R Shift`, `Ctrl`, `L Amiga`, `R Amiga`, `Help`, `0–9`, letters, or `F1–F10` via D-Pad or touch; in CD32 mode: `Red`, `Blue`, `Green`, `Yellow`)
- **R + Square**: Toggle **Turbo / Fast-Forward** on/off (displays `FAST FORWARD: ON` / `FAST FORWARD: OFF` alert and persistent `TURBO` indicator)
- **R + Triangle**: Save an in-game PNG screenshot to `ux0:data/amiganexus/screenshots/<game>_001.png` (incremental numbering) and show a confirmation notice (virtual keyboard must be closed)
- **START**: Toggle Amiga Virtual Keyboard (supports up to **4 simultaneous fingers** + `MOD:Click` / `MOD:Lock` modifier toggle pill, `L`: Top/Bottom position, `R`: 4-step Transparency, `Square`: Shift, `Triangle`: Backspace, `L + R`: Release sticky modifiers, `Circle` / `START`: Close)
- **SELECT**: Open Pause Menu (Resume, Save/Load/Delete `Triangle` across 5 slots with preview thumbnail and date/time, Swap/Insert/Eject `DF0`–`DF3`, Screen Mode, Filter, Scanlines, Turbo, LEDs, FPS, Floppy Audio, Volume, Autofire, Control Preset / Per-Game Key Overrides, Capture Cover PNG, VKBD Modifier Mode, Virtual Keyboard, Reset, Autosave on Exit `ON`/`OFF`, Return to Menu, Quit to LiveArea)

---

## Building from Source & GitHub Repository Layout

Requires [VitaSDK](https://vitasdk.org) (`VITASDK` environment variable set), CMake 3.16+, and Ninja (or Make):

```bash
cmake -S nexus_vita -B build_vita -G Ninja
cmake --build build_vita
```

This builds `build_vita/amiganexus.self` and packages `AmigaNexus.vpk` at the repository root.

### GitHub Repository Folder Structure

When uploading the source repository to GitHub (excluding generated build outputs such as `build_vita/`, `*.vpk`, `*.self`, and temporary files), keep the following structure:

```text
AmigaNexus/
├── nexus_vita/        (PS Vita frontend, CMakeLists.txt, Vita backend & LiveArea assets)
├── src/               (uae4arm / WinUAE emulation core & archivers)
├── libretro/          (libretro core wrapper, headers & libco)
├── capsimg/           (SPS CAPSImg static library sources & LICENCE.txt)
├── deps/              (codec/support headers: FLAC, libxml, mpeg2dec, mpg123)
├── data/              (floppy_drive.ogg audio, bundled open-source TTF/OTF fonts & legacy icons)
├── conf/              (empty placeholder folder)
├── kickstarts/        (empty placeholder folder — no ROMs included)
├── savestates/        (empty placeholder folder)
├── screenshots/       (empty placeholder folder)
├── README.md
├── COPYING            (GNU GPLv2 license)
├── .gitignore
├── changelog.txt
├── fshader.glsl
├── Makefile
├── Makefile.common
└── Makefile.libretro
```

Upload compiled binaries (`AmigaNexus.vpk`) under **GitHub Releases** rather than inside the source tree.

---

## Credits & License (GPLv2)

AmigaNexus 1.07 is licensed under the **GNU General Public License v2 (GPLv2)** (see [COPYING](COPYING)) and gratefully acknowledges all upstream authors and projects that made it possible:

- **VitaUAE-HD Author**: **radi7777** ([github.com/radi7777/VitaUAE-HD](https://github.com/radi7777/VitaUAE-HD)) — PS Vita backend runtime (threading, ARM JIT memory management, Picasso96 RTG video, `bsdsocket.library`, dynamic VHD/HDF blockfile I/O, WHDLoad runtime, and Auto-Screen crop foundation)
- **libretro Team & Contributors**: **libretro** ([github.com/libretro](https://github.com/libretro)) — `libretro` API, `uae4arm` libretro core wrapper (`libretro/core`, `libco`), and `libretro-thumbnails` cover artwork integration
- **uae4arm / uae4arm-rpi Authors**: **TomB**, **Chips-fr** ([github.com/Chips-fr/uae4arm-rpi](https://github.com/Chips-fr/uae4arm-rpi)), **r-type**, and all **uae4arm** contributors
- **AmigaNexus 1.07 & UAE4ALL2-HD**: **theheroGAC** (MAMEUI 3-pane PS Vita interface, vector button icons, WHDLoad/LHA & OpenKick downloader UI, customizable LiveArea Bubbles, TTF/OTF font engine, multi-touch virtual keyboards, FTP server, multi-language & theme system, `UAE4ALL2-HD` Vita enhancements)
- **UAE / WinUAE Core Authors**: **Bernd Schmidt**, **Toni Wilen**, and contributors
- **Original UAE4ALL / UAE4ALL2**: **Chui**, **john4p**, **TomB**, **notaz**, **Bernd Schneider**, **Pickle**, **smoku**, **AnotherGuest**, **Anonymous engineer**, **finkel**, **Lubomyr**, **pelya**
- **PS Vita & Switch UAE Ports**: **Cpasjuste** (original PS Vita UAE4ALL port, SDL-Vita, shaders) and **rsn8887** ([github.com/rsn8887/uae4all2](https://github.com/rsn8887/uae4all2))
- **Virtual Keyboards, Fonts, Shaders & Vita Libraries**: **ScHlAuChi**, **wronghands**, **CrashMidnick**, **Xerpi** & **frangarCJ** (`vita2d`, `libftpvita`), **Timothy Lottes**, **Hyllian (Sergio Moreira)**, **Andrea Mazzoleni** (Scale2x), **Gigaherz**
- **OpenKick Clean-Room Kickstart Replacement**: **lainejones** ([github.com/lainejones/OpenKick](https://github.com/lainejones/OpenKick), MPL-2.0 / GPL-3.0) — open-source clean-room Kickstart ROM implementation (license files `OpenKick-LICENSE-MPL-2.0.txt` and `OpenKick-LICENSE-GPL-3.0.txt` are preserved alongside downloaded ROMs)
- **Toolchain, WHDLoad, IPF Preservation & Fonts**: **The VitaSDK Team** ([vitasdk.org](https://vitasdk.org)), **Software Preservation Society (SPS) / KryoFlux** (`CAPSImg`, see [capsimg/LICENCE.txt](capsimg/LICENCE.txt)), **Bert Jahn (Wepl)** (`whdload.de`), **Aminet** (`skick346`, `aminet.net`), **GNU FreeFont (`FreeSans`)**, **URW++ (`Nimbus Sans`)**, **DejaVu Fonts**, `libvorbis`, `libogg`, `libcurl`, `libarchive`, `libpng`, `libjpeg`, `zlib`
- **Tribute**: **Jay Miner**, **Dave Needle**, **RJ Mical**, and the entire **Amiga** & **PS Vita Homebrew** community!
