## black-linux 0.1.3

A **native Linux** port of *Black* (Xbox, 2006): static recompilation → x86_64 ELF, Vulkan + SDL3. Not an emulator or Wine.

> ⚠️ Contains no game code or assets. Bring your own copy of the game (USA/Europe, `.iso` or an extracted folder containing `default.xbe`).

**New: an AppImage for other distros, added to this release** ([#4](https://github.com/Katon17/black-linux/issues/4)). `Black_Linux-0.1.3-x86_64.AppImage` runs on x86_64 distros with **glibc 2.35+** (Fedora, Arch/SteamOS, openSUSE Tumbleweed, Ubuntu 22.04, Debian 12/13, …). It carries its own compiler (clang/lld 18 and a glibc 2.35 / libstdc++ 13 build root), so the only thing your system needs is a Vulkan driver.

**Test status of the AppImage:** on Ubuntu 22.04, Debian 12, Debian 13, Fedora 42, Arch and openSUSE Tumbleweed it was run in containers with a virtual X server and Mesa's software Vulkan driver, without game files: launcher, `.iso` reading, recompiler start, compile + link with the bundled toolchain, the linked executable starting on each distro's glibc, and an SDL3 window with a Vulkan surface all passed. **A full game build and play session outside Linux Mint has not been reported yet** — reports are welcome.

**Reported performance:** ThinkPad X270 (i7-7600U, Intel HD 620, 8 GB single-channel RAM, Linux Mint 22.3 XFCE): stable **80–100 FPS** observed during the first three missions at 1280×720, 100% render scale, FXAA, and V-Sync off. Instantaneous screenshots show 98.1 FPS facing sunlit windows and 139.0 FPS facing a door in Mission 1; these are not run averages. See the [README benchmark](README.md#benchmark). Results may vary on other hardware.

### Install: AppImage (any distro, glibc 2.35+)

```bash
chmod +x Black_Linux-0.1.3-x86_64.AppImage
mkdir -p ~/.local/share/black-linux/game
cp Black.iso ~/.local/share/black-linux/game/
./Black_Linux-0.1.3-x86_64.AppImage --build    # One-time build, approximately 30–90 minutes
./Black_Linux-0.1.3-x86_64.AppImage            # Play (--install adds it to the application menu)
```

### Install: Flatpak (any distro with Flatpak)

```bash
flatpak install --user ./Black_Linux-0.1.3-x86_64.flatpak    # offers to add Flathub for the GNOME 51 runtime
mkdir -p ~/.local/share/black-linux/game
cp Black.iso ~/.local/share/black-linux/game/
flatpak run io.github.Katon17.BlackLinux --build             # One-time build, approximately 30–90 minutes
flatpak run io.github.Katon17.BlackLinux                     # Play (it is also in the application menu)
```

### Install: .deb (Ubuntu 24.04+ / Mint 22 / Debian 13+, glibc 2.38+)

```bash
sudo apt install ./black-linux_0.1.3_amd64.deb
mkdir -p ~/.local/share/black-linux/game
cp Black.iso ~/.local/share/black-linux/game/
black-linux-build    # One-time build, approximately 30–90 minutes
black-linux
```

### Changes

- Flatpak (added later to this release, the `.deb` and AppImage are unchanged): `Black_Linux-0.1.3-x86_64.flatpak` runs on any x86_64 distro with Flatpak, independent of its glibc, on the GNOME 51 runtime from Flathub. Same bundled toolchain and game code as the AppImage; it uses the same `~/.local/share/black-linux` and `~/.cache/black-linux` folders, so AppImage ↔ Flatpak only relinks.
- AppImage (added later to this release, the `.deb` is unchanged): `Black_Linux-0.1.3-x86_64.AppImage` brings its own clang/lld 18 and a glibc 2.35 / libstdc++ 13 build root, so it runs on any x86_64 distro with glibc 2.35+ and a Vulkan driver. It needs no Python: `.iso` reading and the Europe → USA conversion are a small C++ tool (`black_tools`) inside it. Extra launcher options: `--build` (build/relink only) and `--install` / `--uninstall` (application menu entry). Same game code as the `.deb`.
- 0.1.3: the title menu watermark reads "Black Linux"; Credits list **Katon Bagaskoro: Linux Port** first and link to this project's YouTube, GitHub, Saweria and Ko-fi pages. Updating from 0.1.1/0.1.2 only relinks (about one minute), no full recompile.
- 0.1.2: hide Android touch controls on desktop, default to keyboard/mouse input, replace the Touch page with Controller, and remove the "Check for updates" menu.
- 0.1.1: fix the `renderer init failed` crash (Vulkan surfaces no longer require an Android window), automatically select a GPU (`BLACK_GPU=` overrides this), and cache object files so host updates only require relinking.

### Documentation

See the [English README](README.md) or [Bahasa Indonesia README](README.id.md) for setup, controls, and troubleshooting.
