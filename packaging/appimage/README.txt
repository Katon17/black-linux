Black (Linux native) - AppImage
===============================

An unofficial native Linux port of the original Xbox version of Black (2006),
made by static recompilation with XboxXBE-Recomp (TGP482), using the game
hooks, sound and Vulkan renderer of Black for Android (Rangga Casper).
Linux port: Katon Bagaskoro - https://github.com/Katon17/black-linux
No emulator, no Wine/Proton, no Electron, no web engine.

This AppImage contains NO game code and NO game assets.
You need your own original copy of the game (USA or Europe).

REQUIREMENTS
  - x86_64 Linux with glibc 2.35 or newer (check: ldd --version)
  - a Vulkan driver and loader (Mesa: Intel / AMD; or NVIDIA's driver)
  - about 4 GB of free RAM for the one-time build, 2 GB of disk space
  Nothing else: the compiler (clang/lld 18) is inside the AppImage.

FIRST START
  1. chmod +x Black_Linux-*-x86_64.AppImage
  2. Put YOUR OWN copy of the game (USA or Europe) in
         ~/.local/share/black-linux/game/
     either the disc image (.iso) or default.xbe with its folders.
  3. ./Black_Linux-*-x86_64.AppImage
     The first start compiles the game for your PC: 30-90 minutes, once.
     It is kept in ~/.local/share/black-linux/bin/BLACK; later starts are instant.

OPTIONS
  --build        build (or relink) only, with progress in the terminal
  --windowed     start in a window
  --rebuild      build again from your game files
  --install      add Black to your application menu (--uninstall removes it)
  BLACK_GPU=<name part>   pick a GPU, e.g. BLACK_GPU=nvidia

FILES
  ~/.local/share/black-linux/    settings, saves, logs, the built game
  ~/.cache/black-linux/          the build's work files and build.log
