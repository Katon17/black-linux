# Black (Xbox, 2006) — Native Linux Port

[![Listed on PlayPorted](https://playported.com/badge.svg)](https://playported.com/ports/1189-black/)

**English** | [Bahasa Indonesia](README.id.md)

A **native Linux x86_64** port of the original Xbox version of *Black*, built using **static recompilation**: the game's x86 code is translated into C++ and compiled into a native Linux executable (ELF).

This is **not** an emulator, Wine/Proton, Electron, or a web engine. Graphics use **Vulkan**, while **SDL3** handles the window, audio, keyboard, mouse, and controllers.

> ⚠️ **This package contains NO game code or game assets.** You must provide your own copy of the game (USA or Europe), either as an `.iso` or an extracted folder containing `default.xbe`. Black is © Criterion Games / Electronic Arts. This is an unofficial project.

**Download** from [Releases](https://github.com/Katon17/black-linux/releases):

- `black-linux_<version>_amd64.deb` for Ubuntu 24.04+, Linux Mint 22, Debian 13 and their derivatives;
- `Black_Linux-<version>-x86_64.AppImage` for **any other x86_64 distro** with glibc 2.35+ (Fedora, Arch/SteamOS, openSUSE, Ubuntu 22.04, Debian 12, …). It brings its own compiler, so nothing else needs to be installed.
- `Black_Linux-<version>-x86_64.flatpak` for **any x86_64 distro with Flatpak**, whatever its glibc version. Same bundled compiler, running on the GNOME 51 runtime from Flathub.

**Target platforms:** x86_64 Linux with a Vulkan driver. `.deb`: glibc 2.38+; AppImage: glibc 2.35+; Flatpak: any distro with Flatpak. See [Supported distros](#supported-distros).

## Benchmark

*Reported by the tester on their own hardware; performance may vary. The sustained range below is an observation, not a frame-time capture or a measured average.*

| Item | Details |
|---|---|
| Laptop | Lenovo ThinkPad X270 |
| CPU / GPU | Intel Core i7-7600U / Intel HD Graphics 620 |
| RAM | 8 GB, **single-channel** |
| OS | Linux Mint 22.3 XFCE, X11 |
| Kernel / Mesa | `7.0.0-38-generic` / `25.2.8` |
| Resolution | 1280×720, 100% render scale |
| Settings | V-Sync off; maximum FPS: **Unlimited**; FXAA; bloom, fog, and HDR on; anisotropic filtering and draw distance at game defaults; reload blur off |
| Test scene | Mission 1; the most demanding area reported was the sunlit brick room with large windows |
| Observed performance | Stable **80–100 FPS** during the first three missions |
| Instantaneous readings | **98.1 FPS** facing the bright windows; **139.0 FPS** facing the door |

### Gameplay on Linux Mint XFCE

![Mission 1 sunlit brick room at 1280×720, showing 98.1 FPS on Intel HD 620](docs/benchmarks/mission-1-sunlit-room.png)

*Mission 1, facing the sunlit windows: 98.1 FPS at the moment of capture.*

[Second gameplay screenshot: facing the door, 139.0 FPS](docs/benchmarks/mission-1-door.png).
These are instantaneous readings, not average FPS or minimum/maximum results for a full run.

<details>
<summary>Test system and graphics settings</summary>

![ThinkPad X270 system information on Linux Mint 22.3 XFCE](docs/benchmarks/thinkpad-x270-system.png)

![Display settings: 1280×720 at 100% render scale, V-Sync off](docs/benchmarks/graphics-display.png)

![Quality settings: FXAA, bloom, fog and HDR on; reload blur off; default anisotropic filtering and draw distance](docs/benchmarks/graphics-quality.png)

The system and settings screenshots document the visible configuration. Single-channel RAM, Mesa version, Unlimited FPS, and performance across three missions were reported by the tester. FPS shown in the settings menu is **not** gameplay performance.

</details>

---

## Supported distros

What matters is the distro's **glibc version** (check with `ldd --version`), not just its name. The `.deb` needs glibc **2.38+**; the AppImage needs **2.35+** and carries its own compiler (clang/lld 18 and a glibc 2.35 / libstdc++ 13 build root).

| Distro | glibc | `.deb` | AppImage |
|---|---|---|---|
| Linux Mint 22.x | 2.39 | ✅ Tested (22.3) | ✅ Should work |
| Ubuntu 24.04+, Pop!_OS 24.04, Zorin OS 18 | 2.39+ | ✅ Should work | ✅ Should work |
| Debian 13 (Trixie), MX Linux 25 | 2.41 | ⚠️ Not tested yet | 🧪 Container-tested* |
| Ubuntu 22.04, Pop!_OS 22.04, Zorin OS 17, Mint 21 | 2.35 | ❌ glibc too old | 🧪 Container-tested* |
| Debian 12, MX Linux 23 | 2.36 | ❌ glibc too old | 🧪 Container-tested* |
| Fedora 42 | 2.41 | — | 🧪 Container-tested* |
| Arch Linux | rolling | — | 🧪 Container-tested* |
| Manjaro, EndeavourOS, CachyOS, SteamOS 3 (Arch-based) | rolling | — | ✅ Should work |
| openSUSE Tumbleweed | rolling | — | 🧪 Container-tested* |

\* On each of these, the AppImage was run in a container with a virtual X server and Mesa's software Vulkan driver (no real GPU, no game files). Checked: the launcher, reading an Xbox `.iso`, starting the recompiler, compiling and linking a game executable with the bundled toolchain, that executable starting on the distro's own glibc, and an SDL3 window with a Vulkan surface. **A full game build and play session on these distros has not been reported yet**: test reports are very welcome, please open an issue.

Rolling or other distros not listed (Gentoo, Void glibc, Solus, …) should work with the AppImage if they have glibc 2.35+ and a Vulkan driver.

**Flatpak** does not depend on the distro's glibc at all: the game is built and run inside the GNOME 51 runtime. It works on any x86_64 distro that has Flatpak, including the ones above, older releases, and musl-based distros. The 0.1.3 Flatpak was tested in the same way as the AppImage (sandbox, virtual X server, software Vulkan, no game files); a full game build and play session has not been reported yet.

## 1. Install

> ⚠️ **You need your own original copy of the game.** The `.deb` and the AppImage only contain the recompiler, runtime and launcher. **They include no game code or data**, and nothing can be played without your own `.iso` or `default.xbe` (see step 2).

### Option A: `.deb` (Ubuntu 24.04+, Linux Mint 22, Debian 13)

Download the `.deb` from Releases, then run:

```bash
sudo apt install ./black-linux_0.1.3_amd64.deb
```

`apt` automatically installs the required dependencies, including `clang`, `lld`, `libvulkan1`, `mesa-vulkan-drivers`, `python3`, and `zenity`. Expect approximately 150–250 MB of dependencies.

### Option B: AppImage (any distro with glibc 2.35+)

Download `Black_Linux-0.1.3-x86_64.AppImage` from Releases, then:

```bash
chmod +x Black_Linux-0.1.3-x86_64.AppImage
./Black_Linux-0.1.3-x86_64.AppImage --install   # optional: add Black to the application menu
```

The AppImage needs nothing else installed except a **Vulkan driver**, which most desktop distros already ship:

| Distro | Vulkan driver (if missing) |
|---|---|
| Fedora | `sudo dnf install mesa-vulkan-drivers vulkan-loader` |
| Arch / Manjaro | `sudo pacman -S vulkan-icd-loader vulkan-intel` (Intel) or `vulkan-radeon` (AMD) |
| openSUSE | `sudo zypper install libvulkan1 libvulkan_intel` (Intel) or `libvulkan_radeon` (AMD) |
| Debian / Ubuntu | `sudo apt install libvulkan1 mesa-vulkan-drivers` |

### Option C: Flatpak (any distro with Flatpak)

Download `Black_Linux-0.1.3-x86_64.flatpak` from Releases, then:

```bash
flatpak install --user ./Black_Linux-0.1.3-x86_64.flatpak
```

If Flathub is not set up yet, Flatpak offers to add it: the GNOME 51 runtime (about 420 MB, shared with other apps) and the Mesa/NVIDIA graphics drivers come from there. Ubuntu does not ship Flatpak by default: `sudo apt install flatpak` first. Black then appears in the application menu; from a terminal it is `flatpak run io.github.Katon17.BlackLinux`.

The Flatpak only gets access to `~/.local/share/black-linux` and `~/.cache/black-linux`, the same folders as the `.deb` and AppImage, so the game files go in the same place (step 2). If you pick the game in the file chooser, choose the **`.iso`**: inside the sandbox only the picked file is visible, not the folders around an extracted `default.xbe`. To update, install the newer `.flatpak` the same way; `flatpak uninstall io.github.Katon17.BlackLinux` removes it and keeps your saves.

NVIDIA users need the proprietary driver (it includes Vulkan). Wherever the commands below say `black-linux`, AppImage users run `./Black_Linux-0.1.3-x86_64.AppImage` instead, and `black-linux-build` becomes `./Black_Linux-0.1.3-x86_64.AppImage --build`. For the Flatpak, these are `flatpak run io.github.Katon17.BlackLinux` and `flatpak run io.github.Katon17.BlackLinux --build`.

Before starting, check that Vulkan works:

```bash
sudo apt install vulkan-tools
vulkaninfo --summary | grep -i "deviceName\|apiVersion"
# On an Intel HD 620, expect Intel(R) HD Graphics 620 (KBL GT2) and apiVersion 1.3.x.
```

## 2. Add your game files

Place your own copy in:

```text
~/.local/share/black-linux/game/
    Black.iso                    # Disc image (USA or Europe), OR
    default.xbe + its folders     # Extracted game files
```

If this directory is empty, the launcher opens a dialog to select your `.iso` file.

## HD textures (optional)

Black can load replacement textures from your own HD texture pack. No game assets or HD textures are included.

**Folders** (created under the Black data home, by default `~/.local/share/black-linux`; override with `$BLACK_HOME` or `$XDG_DATA_HOME`):

- Replacement pack: `~/.local/share/black-linux/textures/replacement/` (scanned recursively; you can use subfolders).
- Dumped original textures (for modding): `~/.local/share/black-linux/textures/dumps/`.

**Settings** (`~/.local/share/black-linux/black.toml`, or **Settings → Graphics → TEXTURES** in game):

- `custom_textures` (default: `true`) — load replacements from the replacement folder.
- `dump_textures` (default: `false`) — dump textures while the game runs.
- `texture_dump_format` (`0` = PNG, `1` = DDS; default: `0`).

**Converter (Linux):** `tools/black_hd_converter.py` converts a compatible HD texture pack (RAR) for your own Xbox ISO. It needs an extractor (`unrar`, `bsdtar`, or `7z`) and a fully downloaded RAR (a file ending in `.crdownload` or `.part` is ignored).

Run it from the repository (defaults: home as above, ISO at `<home>/game/Black.iso`, pack = the single `*.rar` in `<home>/game/`):

```bash
python3 tools/black_hd_converter.py --dry-run
python3 tools/black_hd_converter.py
```

Options: `--home` (data folder), `--iso` (Xbox disc image), `--pack` (completed RAR pack), `--map` (local map file instead of downloading the default mapping), `--output` (replacement output folder, default: `<home>/textures/replacement/hd-reimagined-tgp482`), `--dry-run` (scan and report matches only). The converter enables `custom_textures` and disables `dump_textures` in `black.toml` after a successful install.

The conversion flow follows [guilhermehanti/BLACK-XBERecomp-HD-Textures](https://github.com/guilhermehanti/BLACK-XBERecomp-HD-Textures). Texture and map credits are in [Credits](#credits).

### Test results

Tested with a USA Xbox ISO (`default.xbe` SHA-1 `c5bfed25…`) and the **BLACK HD Reimagined** pack (2.2 GB RAR): the converter installed **1,077** textures, the game log reported `texture pack: 1077 images`, and the HD textures appeared on the title screen and in **Settings → Graphics → TEXTURES**. On a Lenovo Yoga 300-11IBR (Intel Celeron N3050, Intel HD Graphics 400) the title/settings screens showed about 32–33 FPS.

![BLACK HD Reimagined title screen with HD textures](docs/textures/hd-reimagined-title.png)

![Settings → Graphics → TEXTURES menu](docs/textures/hd-reimagined-textures-menu.png)

## 3. First launch

Open **Games → Black (Linux Native)** from your application menu, or use a terminal to see progress:

```bash
black-linux-build      # Build only, with progress output
black-linux            # Play
```

The first launch **compiles the game for your PC**:

1. `default.xbe` is recompiled into C++ (64 parts).
2. The generated code is compiled with clang. **On an X270, this is estimated to take 30–90 minutes, once.**
3. Everything is linked into `~/.local/share/black-linux/bin/BLACK`.

Subsequent launches start the game directly.

## 4. Controls and settings

| Key / command | Action |
|---|---|
| `F11` or `Alt+Enter` | Toggle fullscreen / windowed mode |
| In-game Options menu | Graphics, Controller (stick deadzone/sensitivity), General, Mouse and Keyboard (rebindable), Cheats |
| `F10` | Settings overlay |
| `BLACK_TOUCH=1 black-linux` | Force touch controls to appear (for touchscreen laptops) |
| `BLACK_GPU=nvidia black-linux` | Select a GPU by name |
| `black-linux --windowed` | Start in a window |
| `black-linux --rebuild` | Rebuild the game |
| `black-linux --build` | Build or relink only, without starting the game |
| `./Black_Linux-*.AppImage --install` / `--uninstall` | AppImage: add Black to / remove it from the application menu |

**Recommended settings for Intel HD 620:**

- Render Resolution: 100% on a 1366×768 display, or approximately 67% at 1080p. This is set automatically on first launch.
- MSAA/SMAA: off.
- Ambient Occlusion: off.
- Draw Distance: 1x.
- V-Sync: on (default).

## 5. File locations

| Path | Contents |
|---|---|
| `~/.local/share/black-linux/black.toml` | Settings |
| `~/.local/share/black-linux/hdd/` | Saved games |
| `~/.local/share/black-linux/logs/` | Logs for troubleshooting |
| `~/.local/share/black-linux/bin/BLACK` | Compiled game executable |
| `~/.cache/black-linux/build.log` | Build log |

## 6. Troubleshooting

| Problem | Suggested solution |
|---|---|
| `compiling failed` | You may have run out of memory. Run `black-linux-build --jobs 1` (slower, but uses less RAM). |
| `the recompiler stopped` | The game may not be a USA/Europe release, or the ISO may be damaged. Check `build.log`. |
| Black screen or crash at startup | Try `sudo apt install --reinstall mesa-vulkan-drivers`, then include the contents of `logs/` when reporting the issue. |
| Android touch controls appear on screen | Fixed in 0.1.2. Update the `.deb`, then run `black-linux-build` (only relinks, approximately one minute). |
| `error: quit: ConfirmWarning, FEAudio failed` in the log | Harmless: the quit confirmation dialog could not borrow the title menu's click sounds. The game is unaffected; `Exit (0)` means a normal exit. |
| AppImage: `fusermount: not found` or `cannot mount AppImage` | Install FUSE (`fuse3`, or `fuse` on Arch), or start it with `--appimage-extract-and-run`. |
| AppImage: `libvulkan.so.1 is missing` | Install your distro's Vulkan driver, see [Option B](#option-b-appimage-any-distro-with-glibc-235). |
| Switching between the `.deb`, the AppImage and the Flatpak | All three use the same `~/.local/share/black-linux` folder (settings and saves are shared). AppImage ↔ Flatpak only relinks (about a minute); switching to or from the `.deb` rebuilds the game once. |
| Flatpak: the extracted `default.xbe` was picked and the build stops | The sandbox only sees the picked file. Choose the `.iso`, or copy the whole extracted game folder into `~/.local/share/black-linux/game/`. |
| A "different release" warning appears | Your game copy is a different version and will likely crash. |

---

## How it works

```text
 .deb PACKAGE (no game code)                    ON YOUR PC (once)
 ┌──────────────────────────────┐  default.xbe  ┌────────────────────────────────┐
 │ xbe_recomp (recompiler)      │ ─────────────▶ │ 64 generated C++ files         │
 │ libblack_host.a:             │               │        │ clang -O2              │
 │  - XboxXBE-Recomp runtime    │               │        ▼                        │
 │    (Xbox kernel, D3D8, DSnd) │   link        │ game objects + host = BLACK    │
 │  - game hooks/sound/D3D8     │ ─────────────▶ │ (native x86_64 ELF, Vulkan)     │
 │  - SDL3+Vulkan desktop host  │               └────────────────────────────────┘
 │ libSDL3.a, libglslang.a      │
 └──────────────────────────────┘
```

This project builds on:

- **XboxXBE-Recomp SDK** by TGP482 (MIT): portable recompiler and runtime, pinned to commit `99078b1`.
- **Black for Android** by RanggaCasper (MIT): `src/` (hooks, sound, D3D8) and the Vulkan renderer. The `desktop/` directory adapts the Android host for Linux desktop use.

### Desktop Linux changes

- `desktop/main.cpp`: desktop window (fullscreen/windowed, F11), XDG data directories, system information from `/proc`, and laptop-friendly defaults.
- `desktop/game_files.cpp`: finds the game in `~/.local/share/black-linux/game`, `~/Games/Black`, or `$BLACK_GAME_DIR`. JNI/Android code removed.
- `desktop/input.cpp`, `update.cpp`, `touch.cpp`: JNI code removed; skin paths point to `/usr/share`.
- `desktop/vulkan.cpp`: Vulkan surfaces no longer require an Android window (the cause of the `renderer init failed` crash in 0.1.0). Automatic GPU selection prefers discrete, then integrated GPUs.
- `desktop/touch.cpp`: touch controls are hidden by default; keyboard/mouse is the initial input mode. The overlay appears when the touchscreen is actually used.
- `src/common/menu.cpp`: Touch/Gyro pages replaced with Controller; Android-only "Check for updates" menu removed. Credits list the Linux port and link to this project (YouTube, GitHub, Saweria, Ko-fi).
- `src/game/fps_counter.cpp`: the title menu watermark reads "Black Linux".
- `src/d3d/render_thread.cpp`: **SSE2** implementation for x86_64 added for state comparisons previously using ARM NEON.
- `sdk/tools/recomp/main.cpp`: `XBE_HEADER_ONLY` mode allows building the host without game files.

### Build the .deb from source (no game files required)

On Ubuntu 24.04 / Linux Mint 22.x (x86_64):

```bash
./build-from-source.sh
sudo apt install ./release/black-linux_*.deb
```

### Build the AppImage from source

The AppImage is built on Ubuntu 22.04 (glibc 2.35, so it runs on 2.35 and newer) with clang 18 and GCC 13's libstdc++; a chroot works. See `packaging/appimage/build-appimage.sh`:

```bash
cmake -S . -B /work/bl-appimage -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
      -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXE_LINKER_FLAGS='-static-libstdc++ -static-libgcc'
ninja -C /work/bl-appimage stage
bash packaging/appimage/build-appimage.sh /work/bl-appimage release
```

### Build the Flatpak from source

The Flatpak is made from the AppImage's contents (same recompiler, host libraries and toolchain) plus zenity, with `flatpak-builder` and `org.gnome.Sdk//51` from Flathub. See `packaging/flatpak/`:

```bash
flatpak install flathub org.gnome.Platform//51 org.gnome.Sdk//51
bash packaging/flatpak/build-flatpak.sh release/Black_Linux-0.1.3-x86_64.AppImage release
```

## Test status (version 0.1.3 + AppImage)

The following results are recorded for the project; they do not imply testing on all hardware.

| Component | Status |
|---|---|
| Recompilation from an original USA ISO (SHA-1 `82d05881…`) on ThinkPad X270 | ✅ |
| Vulkan renderer on Intel HD 620 | ✅ Running smoothly since 0.1.1 |
| Android touch controls hidden on laptops | ✅ 0.1.2 |
| Host updates without a full recompile (object cache) | ✅ Since 0.1.1 |
| "Black Linux" title watermark, Linux port credit and project links | ✅ 0.1.3 |
| AppImage on Ubuntu 22.04, Debian 12/13, Fedora 42, Arch, openSUSE Tumbleweed (containers, software Vulkan, no game files) | 🧪 Launcher, `.iso` reading, recompiler, toolchain, link and Vulkan window checked |
| AppImage full game build and play on real hardware outside Mint | ⏳ Waiting for reports |
| Flatpak (GNOME 51 runtime, sandbox, software Vulkan, no game files) | 🧪 Launcher, `.iso` reading, recompiler, toolchain, link, Vulkan window and the zenity dialogs checked |
| Flatpak full game build and play on real hardware | ⏳ Waiting for reports |

## Credits

- **XboxXBE-Recomp SDK** by TGP482 (MIT): `sdk/`.
- **Black for Android** by Rangga Casper (MIT): `src/`, `desktop/`, `config/`, `data/`.
- Third-party libraries (SDL3, Dear ImGui, glslang, Zydis, toml++) are downloaded during the build. See `sdk/THIRD_PARTY.txt`.
- Linux desktop port, `.deb`, AppImage and Flatpak packaging: **Katon Bagaskoro** ([Katon17](https://github.com/Katon17)).
- Texture replacement feature, converter and in-game testing: **Zoltraak57**.
- **HD Reimagined textures** — implementation reference: [guilhermehanti/BLACK-XBERecomp-HD-Textures](https://github.com/guilhermehanti/BLACK-XBERecomp-HD-Textures).
  - **portingpete** — Creator of Black-2006-Recomp, who created and visually verified `textures/black-hd-reimagined.map` to match the original Xbox disc textures against the PS2 HD pack.
  - **HD REIMAGINED** (@HDREIMAGINED on YouTube & Instagram, @HD.REIMAGINED on TikTok) — Creator of the BLACK HD Reimagined Texture Pack, originally produced for the PS2 version in PCSX2.

License: MIT (see `LICENSE`).

## Support the project

- YouTube: https://www.youtube.com/@KabakoNT
- Saweria: https://saweria.co/Kabako
- Ko-fi: https://ko-fi.com/katonbagaskoro
