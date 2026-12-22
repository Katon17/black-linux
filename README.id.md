# Black (Xbox, 2006) — Port Native Linux

[![Listed on PlayPorted](https://playported.com/badge.svg)](https://playported.com/ports/1189-black/)

[English](README.md) | **Bahasa Indonesia**

Port **native Linux x86_64** untuk *Black* versi Xbox original. Dibuat dengan **static recompilation**: kode x86 game diterjemahkan ke C++, lalu dikompilasi jadi program Linux biasa (ELF).

**Bukan** emulator, **bukan** Wine/Proton, **bukan** Electron atau web engine. Grafisnya pakai **Vulkan** (Mesa ANV untuk Intel HD 620), sedangkan window, audio, keyboard, mouse, dan controller lewat **SDL3**.

> ⚠️ **Paket ini TIDAK berisi kode game maupun aset game.** Kamu harus pakai copy game milikmu sendiri (USA atau Europe), entah file `.iso` atau folder hasil ekstrak yang berisi `default.xbe`. Black adalah © Criterion Games / Electronic Arts. Ini proyek tidak resmi.

**Download** di halaman [Releases](https://github.com/Katon17/black-linux/releases):

- `black-linux_<versi>_amd64.deb` untuk Ubuntu 24.04+, Linux Mint 22, Debian 13, dan turunannya;
- `Black_Linux-<versi>-x86_64.AppImage` untuk **distro x86_64 lain** dengan glibc 2.35+ (Fedora, Arch/SteamOS, openSUSE, Ubuntu 22.04, Debian 12, …). Compiler-nya sudah ikut di dalam, jadi tidak perlu install apa-apa lagi.
- `Black_Linux-<versi>-x86_64.flatpak` untuk **distro x86_64 apa saja yang punya Flatpak**, berapa pun versi glibc-nya. Compiler bawaannya sama, berjalan di runtime GNOME 51 dari Flathub.

**Platform:** Linux x86_64 dengan driver Vulkan. `.deb`: glibc 2.38+; AppImage: glibc 2.35+; Flatpak: distro apa saja yang punya Flatpak. Lihat [Distro yang didukung](#distro-yang-didukung).

## Benchmark

*Dilaporkan oleh penguji pada perangkat miliknya; performa di perangkat lain bisa berbeda. Rentang performa berikut merupakan pengamatan, bukan hasil perekaman frame time atau rata-rata terukur.*

| Bagian | Detail |
|---|---|
| Laptop | Lenovo ThinkPad X270 |
| CPU / GPU | Intel Core i7-7600U / Intel HD Graphics 620 |
| RAM | 8 GB, **single-channel** |
| OS | Linux Mint 22.3 XFCE, X11 |
| Kernel / Mesa | `7.0.0-38-generic` / `25.2.8` |
| Resolusi | 1280×720, render 100% |
| Pengaturan | V-Sync off; max FPS: **Unlimited**; FXAA; bloom, fog, dan HDR on; anisotropic filtering dan draw distance sesuai default game; reload blur off |
| Scene pengujian | Mission 1; bagian terberat yang dilaporkan adalah ruangan bata berjendela besar yang terkena cahaya matahari |
| Performa yang diamati | Stabil **80–100 FPS** selama tiga misi pertama |
| Bacaan sesaat | **98.1 FPS** menghadap jendela terang; **139.0 FPS** menghadap pintu |

### Gameplay di Linux Mint XFCE

![Ruangan bata bercahaya matahari di Mission 1 pada 1280×720, menunjukkan 98.1 FPS di Intel HD 620](docs/benchmarks/mission-1-sunlit-room.png)

*Mission 1, menghadap jendela yang terkena cahaya matahari: 98.1 FPS saat screenshot diambil.*

[Screenshot gameplay kedua: menghadap pintu, 139.0 FPS](docs/benchmarks/mission-1-door.png).
Angka ini merupakan bacaan sesaat, bukan FPS rata-rata atau hasil minimum/maksimum sepanjang pengujian.

<details>
<summary>Spesifikasi sistem dan pengaturan grafis pengujian</summary>

![Informasi sistem ThinkPad X270 di Linux Mint 22.3 XFCE](docs/benchmarks/thinkpad-x270-system.png)

![Pengaturan display: 1280×720 dengan render 100%, V-Sync off](docs/benchmarks/graphics-display.png)

![Pengaturan kualitas: FXAA, bloom, fog dan HDR on; reload blur off; anisotropic filtering dan draw distance default](docs/benchmarks/graphics-quality.png)

Screenshot sistem dan pengaturan mendokumentasikan konfigurasi yang terlihat. RAM single-channel, versi Mesa, FPS Unlimited, dan performa selama tiga misi merupakan laporan penguji. FPS yang terlihat di menu pengaturan **bukan** performa gameplay.

</details>

---

## Distro yang didukung

Yang menentukan adalah **versi glibc** distronya (cek dengan `ldd --version`), bukan cuma namanya. `.deb` butuh glibc **2.38+**; AppImage butuh **2.35+** dan membawa compiler sendiri (clang/lld 18 plus build root glibc 2.35 / libstdc++ 13).

| Distro | glibc | `.deb` | AppImage |
|---|---|---|---|
| Linux Mint 22.x | 2.39 | ✅ Sudah diuji (22.3) | ✅ Seharusnya bisa |
| Ubuntu 24.04+, Pop!_OS 24.04, Zorin OS 18 | 2.39+ | ✅ Seharusnya bisa | ✅ Seharusnya bisa |
| Debian 13 (Trixie), MX Linux 25 | 2.41 | ⚠️ Belum diuji | 🧪 Diuji di container* |
| Ubuntu 22.04, Pop!_OS 22.04, Zorin OS 17, Mint 21 | 2.35 | ❌ glibc terlalu lama | 🧪 Diuji di container* |
| Debian 12, MX Linux 23 | 2.36 | ❌ glibc terlalu lama | 🧪 Diuji di container* |
| Fedora 42 | 2.41 | — | 🧪 Diuji di container* |
| Arch Linux | rolling | — | 🧪 Diuji di container* |
| Manjaro, EndeavourOS, CachyOS, SteamOS 3 (basis Arch) | rolling | — | ✅ Seharusnya bisa |
| openSUSE Tumbleweed | rolling | — | 🧪 Diuji di container* |

\* Di tiap distro ini, AppImage dijalankan dalam container dengan X server virtual dan driver Vulkan software dari Mesa (tanpa GPU asli, tanpa file game). Yang dicek: launcher, pembacaan `.iso` Xbox, recompiler mulai jalan, compile dan link program game dengan toolchain bawaan, program itu bisa start di glibc milik distro, dan window SDL3 dengan surface Vulkan. **Build game penuh dan main langsung di distro-distro ini belum ada laporannya**: laporan tes sangat diterima, silakan buka issue.

Distro lain (Gentoo, Void glibc, Solus, …) seharusnya bisa pakai AppImage selama glibc-nya 2.35+ dan ada driver Vulkan.

**Flatpak** sama sekali tidak bergantung pada glibc distro: game di-build dan dijalankan di dalam runtime GNOME 51. Jadi bisa di distro x86_64 apa saja yang punya Flatpak, termasuk yang di atas, rilis lama, dan distro berbasis musl. Flatpak 0.1.3 dites dengan cara yang sama seperti AppImage (sandbox, X server virtual, Vulkan software, tanpa file game); build game penuh dan main langsung belum ada laporannya.

## 1. Install

> ⚠️ **Wajib punya copy game asli milikmu sendiri.** `.deb` dan AppImage hanya berisi recompiler, runtime, dan launcher. **Tidak ada kode maupun data game di dalamnya**, dan game tidak bisa dimainkan tanpa `.iso` atau `default.xbe` milikmu (lihat langkah 2).

### Pilihan A: `.deb` (Ubuntu 24.04+, Linux Mint 22, Debian 13)

```bash
# download .deb dari halaman Releases dulu
sudo apt install ./black-linux_0.1.3_amd64.deb
```

`apt` otomatis menginstal dependensi yang dibutuhkan: `clang`, `lld`, `libvulkan1`, `mesa-vulkan-drivers`, `python3`, dan `zenity`. Totalnya sekitar 150–250 MB.

### Pilihan B: AppImage (distro apa saja dengan glibc 2.35+)

Download `Black_Linux-0.1.3-x86_64.AppImage` dari Releases, lalu:

```bash
chmod +x Black_Linux-0.1.3-x86_64.AppImage
./Black_Linux-0.1.3-x86_64.AppImage --install   # opsional: tambahkan Black ke menu aplikasi
```

AppImage tidak butuh apa-apa lagi selain **driver Vulkan**, yang biasanya sudah ada di distro desktop:

| Distro | Driver Vulkan (kalau belum ada) |
|---|---|
| Fedora | `sudo dnf install mesa-vulkan-drivers vulkan-loader` |
| Arch / Manjaro | `sudo pacman -S vulkan-icd-loader vulkan-intel` (Intel) atau `vulkan-radeon` (AMD) |
| openSUSE | `sudo zypper install libvulkan1 libvulkan_intel` (Intel) atau `libvulkan_radeon` (AMD) |
| Debian / Ubuntu | `sudo apt install libvulkan1 mesa-vulkan-drivers` |

### Pilihan C: Flatpak (distro apa saja yang punya Flatpak)

Download `Black_Linux-0.1.3-x86_64.flatpak` dari Releases, lalu:

```bash
flatpak install --user ./Black_Linux-0.1.3-x86_64.flatpak
```

Kalau Flathub belum disetel, Flatpak akan menawarkan untuk menambahkannya: runtime GNOME 51 (sekitar 420 MB, dipakai bersama aplikasi lain) dan driver grafis Mesa/NVIDIA diambil dari sana. Ubuntu tidak membawa Flatpak secara bawaan: `sudo apt install flatpak` dulu. Setelah itu Black muncul di menu aplikasi; dari terminal: `flatpak run io.github.Katon17.BlackLinux`.

Flatpak hanya diberi akses ke `~/.local/share/black-linux` dan `~/.cache/black-linux`, folder yang sama dengan `.deb` dan AppImage, jadi file game ditaruh di tempat yang sama (langkah 2). Kalau memilih game lewat dialog file, pilih **`.iso`**-nya: di dalam sandbox hanya file yang dipilih yang kelihatan, bukan folder di sekitar `default.xbe` hasil ekstrak. Untuk update, install `.flatpak` versi baru dengan cara yang sama; `flatpak uninstall io.github.Katon17.BlackLinux` menghapusnya tanpa menghapus save.

Pengguna NVIDIA butuh driver proprietary (Vulkan sudah termasuk). Di langkah-langkah berikut, kalau tertulis `black-linux`, pengguna AppImage menjalankan `./Black_Linux-0.1.3-x86_64.AppImage`, dan `black-linux-build` diganti `./Black_Linux-0.1.3-x86_64.AppImage --build`. Untuk Flatpak: `flatpak run io.github.Katon17.BlackLinux` dan `flatpak run io.github.Katon17.BlackLinux --build`.

Sebelum mulai, cek dulu apakah Vulkan sudah jalan:
```bash
sudo apt install vulkan-tools
vulkaninfo --summary | grep -i "deviceName\|apiVersion"
# harus muncul: Intel(R) HD Graphics 620 (KBL GT2) ... apiVersion 1.3.x
```

## 2. Taruh file game

Taruh copy milikmu sendiri di folder ini:
```
~/.local/share/black-linux/game/
    Black.iso                    ← file disc image (USA atau Europe), ATAU
    default.xbe + folder-foldernya (hasil ekstrak)
```
Kalau folder itu kosong, game akan membuka dialog untuk memilih file `.iso`-nya.

## Tekstur HD (opsional)

Black bisa memuat tekstur pengganti dari paket tekstur HD milikmu sendiri. Tidak ada aset game atau tekstur HD yang disertakan.

**Folder** (dibuat di dalam folder data Black, bawaan `~/.local/share/black-linux`; bisa diganti dengan `$BLACK_HOME` atau `$XDG_DATA_HOME`):

- Paket pengganti: `~/.local/share/black-linux/textures/replacement/` (dipindai rekursif; boleh pakai subfolder).
- Dump tekstur asli (untuk modding): `~/.local/share/black-linux/textures/dumps/`.

**Pengaturan** (`~/.local/share/black-linux/black.toml`, atau di game: **Settings → Graphics → TEXTURES**):

- `custom_textures` (bawaan: `true`) — muat pengganti dari folder replacement.
- `dump_textures` (bawaan: `false`) — dump tekstur saat game berjalan.
- `texture_dump_format` (`0` = PNG, `1` = DDS; bawaan: `0`).

**Konverter (Linux):** `tools/black_hd_converter.py` mengonversi paket tekstur HD yang kompatibel (RAR) untuk ISO Xbox milikmu sendiri. Butuh alat ekstrak (`unrar`, `bsdtar`, atau `7z`) dan file RAR yang sudah selesai diunduh (file yang berakhiran `.crdownload` atau `.part` diabaikan).

Jalankan dari repo (bawaan: home seperti di atas, ISO di `<home>/game/Black.iso`, pack = satu-satunya `*.rar` di `<home>/game/`):

```bash
python3 tools/black_hd_converter.py --dry-run
python3 tools/black_hd_converter.py
```

Opsi: `--home` (folder data), `--iso` (image disc Xbox), `--pack` (paket RAR yang sudah selesai), `--map` (file map lokal alih-alih mengunduh mapping bawaan), `--output` (folder output pengganti, bawaan: `<home>/textures/replacement/hd-reimagined-tgp482`), `--dry-run` (hanya pindai dan laporkan kecocokan). Setelah instalasi berhasil, konverter mengaktifkan `custom_textures` dan menonaktifkan `dump_textures` di `black.toml`.

Alur konversi ini mengikuti referensi [guilhermehanti/BLACK-XBERecomp-HD-Textures](https://github.com/guilhermehanti/BLACK-XBERecomp-HD-Textures). Kredit pembuat tekstur dan map ada di bagian [Kredit](#kredit).

### Hasil pengujian

Diuji dengan ISO Xbox USA (`default.xbe` SHA-1 `c5bfed25…`) dan pack **BLACK HD Reimagined** (RAR 2,2 GB): konverter memasang **1.077** tekstur, log game mencatat `texture pack: 1077 images`, dan tekstur HD tampil di layar judul serta menu **Settings → Graphics → TEXTURES**. Pengujian di Lenovo Yoga 300-11IBR (Intel Celeron N3050, Intel HD Graphics 400) mencatat sekitar 32–33 FPS pada layar judul/menu pengaturan.

![Layar judul BLACK HD Reimagined dengan tekstur HD](docs/textures/hd-reimagined-title.png)

![Menu Settings → Graphics → TEXTURES](docs/textures/hd-reimagined-textures-menu.png)

## 3. Jalankan pertama kali

Buka menu, lalu **Games → Black (Linux Native)**. Atau lewat terminal (supaya progresnya kelihatan):
```bash
black-linux-build      # build saja, ada progres
black-linux            # main
```

Start pertama akan **mengompilasi game khusus untuk PC-mu**:
1. `default.xbe` direcompile ke C++ (64 bagian).
2. Hasilnya dikompilasi dengan clang. **Di X270 perkiraannya 30–90 menit, dan cuma sekali.**
3. Semuanya di-link jadi `~/.local/share/black-linux/bin/BLACK`.

Setelah itu, setiap kali main game langsung jalan.

## 4. Kontrol dan pengaturan

| Tombol / perintah | Fungsi |
|---|---|
| `F11` atau `Alt+Enter` | Ganti antara fullscreen dan jendela |
| Menu Options di dalam game | Graphics, Controller (deadzone/sensitivitas stik), General, Mouse and Keyboard (bisa rebind), Cheats |
| `F10` | Panel setting overlay |
| `BLACK_TOUCH=1 black-linux` | Paksa tampilkan tombol sentuh (hanya untuk laptop layar sentuh) |
| `BLACK_GPU=nvidia black-linux` | Pilih GPU tertentu berdasarkan namanya |
| `black-linux --windowed` | Mulai dalam mode jendela |
| `black-linux --rebuild` | Build ulang |
| `black-linux --build` | Build/relink saja, tanpa menjalankan game |
| `./Black_Linux-*.AppImage --install` / `--uninstall` | AppImage: tambahkan ke / hapus dari menu aplikasi |

**Setting yang disarankan untuk Intel HD 620:**
- Render Resolution: 100% di layar 1366×768, atau sekitar 67% di layar 1080p. Nilai ini sudah otomatis diatur saat start pertama.
- MSAA/SMAA: off.
- Ambient Occlusion: off.
- Draw Distance: 1x.
- V-Sync: on (default).

## 5. Lokasi file

| Path | Isi |
|---|---|
| `~/.local/share/black-linux/black.toml` | Pengaturan |
| `~/.local/share/black-linux/hdd/` | Save game |
| `~/.local/share/black-linux/logs/` | Log, dibutuhkan kalau ada error |
| `~/.local/share/black-linux/bin/BLACK` | Game yang sudah di-build |
| `~/.cache/black-linux/build.log` | Log proses build |

## 6. Troubleshooting

| Masalah | Solusi |
|---|---|
| `compiling failed` | Kemungkinan RAM habis. Jalankan `black-linux-build --jobs 1` (lebih lambat tapi hemat RAM). |
| `the recompiler stopped` | Bukan rilis USA/Europe, atau file ISO rusak. Cek `build.log`. |
| Layar hitam atau crash saat start | `sudo apt install --reinstall mesa-vulkan-drivers`, lalu kirim isi `logs/`. |
| Muncul tombol sentuh Android di layar | Sudah diperbaiki di 0.1.2. Update `.deb`, lalu jalankan `black-linux-build` (cuma link ulang, sekitar 1 menit). |
| Di log muncul `error: quit: ConfirmWarning, FEAudio failed` | Tidak berbahaya: dialog konfirmasi QUIT gagal meminjam suara klik dari menu utama. Game tidak terganggu, dan `Exit (0)` berarti game keluar dengan normal. |
| AppImage: `fusermount: not found` atau `cannot mount AppImage` | Install FUSE (`fuse3`, atau `fuse` di Arch), atau jalankan dengan `--appimage-extract-and-run`. |
| AppImage: `libvulkan.so.1 is missing` | Install driver Vulkan distromu, lihat [Pilihan B](#pilihan-b-appimage-distro-apa-saja-dengan-glibc-235). |
| Gonta-ganti `.deb`, AppImage, dan Flatpak | Ketiganya pakai folder `~/.local/share/black-linux` yang sama (setting dan save ikut). AppImage ↔ Flatpak cuma relink (sekitar semenit); pindah dari/ke `.deb` membuat game di-build ulang sekali. |
| Flatpak: yang dipilih `default.xbe` hasil ekstrak dan build berhenti | Sandbox hanya melihat file yang dipilih. Pilih `.iso`-nya, atau salin seluruh folder game hasil ekstrak ke `~/.local/share/black-linux/game/`. |
| Muncul peringatan "different release" | Copy game-nya beda versi dan kemungkinan besar crash. |

---

## Cara kerja (untuk yang penasaran)

```
 PAKET .deb (tanpa kode game)                     DI LAPTOPMU (sekali)
 ┌──────────────────────────────┐   default.xbe  ┌────────────────────────────────┐
 │ xbe_recomp  (recompiler)     │ ─────────────▶ │ 64 file C++ hasil recompile    │
 │ libblack_host.a:             │                │        │ clang -O2              │
 │  - runtime XboxXBE-Recomp    │                │        ▼                        │
 │    (kernel Xbox, D3D8, DSnd) │   link         │ objek game  +  host  =  BLACK   │
 │  - hooks/sound/D3D8 game     │ ─────────────▶ │ (ELF x86_64 native, Vulkan)     │
 │  - host desktop SDL3+Vulkan  │                └────────────────────────────────┘
 │ libSDL3.a, libglslang.a      │
 └──────────────────────────────┘
```

Proyek ini dibangun di atas:
- **XboxXBE-Recomp SDK** oleh TGP482 (MIT): recompiler dan runtime portable. Dipin di commit `99078b1`.
- **Black for Android** oleh RanggaCasper (MIT): `src/` (hooks, sound, D3D8) dan renderer Vulkan. Folder `desktop/` adalah host Android yang diadaptasi ke desktop Linux.

### Apa yang diubah untuk desktop Linux
- `desktop/main.cpp`: window desktop (fullscreen/jendela, F11), folder data XDG, info sistem dari `/proc`, default yang cocok untuk laptop.
- `desktop/game_files.cpp`: mencari game di `~/.local/share/black-linux/game`, `~/Games/Black`, atau `$BLACK_GAME_DIR`. Semua bagian JNI/Android dihapus.
- `desktop/input.cpp`, `update.cpp`, `touch.cpp`: bagian JNI dihapus, dan path skin diarahkan ke `/usr/share`.
- `desktop/vulkan.cpp`: surface Vulkan tidak lagi butuh window Android (sumber crash `renderer init failed` di 0.1.0), dan GPU dipilih otomatis: diskrit, lalu terintegrasi.
- `desktop/touch.cpp`: tombol sentuh disembunyikan dan mode awal pakai keyboard/mouse. Overlay baru muncul kalau layar sentuh benar-benar disentuh.
- `src/common/menu.cpp`: halaman Touch/Gyro diganti halaman Controller, dan menu "Check for updates" (khusus Android) dihapus. Halaman Credits mencantumkan port Linux dan link proyek ini (YouTube, GitHub, Saweria, Ko-fi).
- `src/game/fps_counter.cpp`: tulisan di menu utama sekarang "Black Linux".
- `src/d3d/render_thread.cpp`: perbandingan state yang tadinya pakai NEON (ARM) diberi versi **SSE2** untuk x86_64.
- `sdk/tools/recomp/main.cpp`: mode `XBE_HEADER_ONLY`, supaya host bisa di-build tanpa file game.

### Build .deb sendiri dari source (tanpa file game)
```bash
./build-from-source.sh
sudo apt install ./release/black-linux_*.deb
```

### Build AppImage sendiri dari source
AppImage di-build di Ubuntu 22.04 (glibc 2.35, supaya jalan di 2.35 ke atas) dengan clang 18 dan libstdc++ dari GCC 13; chroot juga bisa. Lihat `packaging/appimage/build-appimage.sh`:
```bash
cmake -S . -B /work/bl-appimage -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
      -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXE_LINKER_FLAGS='-static-libstdc++ -static-libgcc'
ninja -C /work/bl-appimage stage
bash packaging/appimage/build-appimage.sh /work/bl-appimage release
```

### Build Flatpak sendiri dari source
Flatpak dibuat dari isi AppImage (recompiler, library host, dan toolchain yang sama) ditambah zenity, dengan `flatpak-builder` dan `org.gnome.Sdk//51` dari Flathub. Lihat `packaging/flatpak/`:
```bash
flatpak install flathub org.gnome.Platform//51 org.gnome.Sdk//51
bash packaging/flatpak/build-flatpak.sh release/Black_Linux-0.1.3-x86_64.AppImage release
```

## Status pengujian (versi 0.1.3 + AppImage)

| Bagian | Status |
|---|---|
| Recompile dengan ISO asli (USA, sha1 `82d05881…`) di ThinkPad X270 | ✅ |
| Renderer Vulkan di Intel HD 620 | ✅ lancar (sejak 0.1.1) |
| Tombol sentuh Android tidak muncul di laptop | ✅ 0.1.2 |
| Update host tanpa compile ulang penuh (cache objek) | ✅ sejak 0.1.1 |
| Tulisan "Black Linux", kredit port Linux, dan link proyek | ✅ 0.1.3 |
| AppImage di Ubuntu 22.04, Debian 12/13, Fedora 42, Arch, openSUSE Tumbleweed (container, Vulkan software, tanpa file game) | 🧪 Launcher, baca `.iso`, recompiler, toolchain, link, dan window Vulkan dicek |
| AppImage: build game penuh dan main di hardware asli selain Mint | ⏳ Menunggu laporan |
| Flatpak (runtime GNOME 51, sandbox, Vulkan software, tanpa file game) | 🧪 Launcher, baca `.iso`, recompiler, toolchain, link, window Vulkan, dan dialog zenity dicek |
| Flatpak: build game penuh dan main di hardware asli | ⏳ Menunggu laporan |

## Kredit

- **XboxXBE-Recomp SDK** oleh TGP482 (MIT): `sdk/`.
- **Black for Android** oleh Rangga Casper (MIT): `src/`, `desktop/`, `config/`, `data/`.
- Library pihak ketiga (SDL3, Dear ImGui, glslang, Zydis, toml++) diunduh saat build. Lihat `sdk/THIRD_PARTY.txt`.
- Port desktop Linux, paket `.deb`, AppImage, dan Flatpak: **Katon Bagaskoro** ([Katon17](https://github.com/Katon17)).
- Fitur texture replacement, konverter, dan pengujian di game: **Zoltraak57**.
- **Tekstur HD Reimagined** — referensi implementasi: [guilhermehanti/BLACK-XBERecomp-HD-Textures](https://github.com/guilhermehanti/BLACK-XBERecomp-HD-Textures).
  - **portingpete** — Creator of Black-2006-Recomp, who created and visually verified `textures/black-hd-reimagined.map` to match the original Xbox disc textures against the PS2 HD pack.
  - **HD REIMAGINED** (@HDREIMAGINED on YouTube & Instagram, @HD.REIMAGINED on TikTok) — Creator of the BLACK HD Reimagined Texture Pack, originally produced for the PS2 version in PCSX2.

Lisensi: MIT (lihat `LICENSE`).

## Dukung proyek ini

- YouTube: https://www.youtube.com/@KabakoNT
- Saweria: https://saweria.co/Kabako
- Ko-fi: https://ko-fi.com/katonbagaskoro
