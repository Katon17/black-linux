#!/bin/bash
# build-appimage.sh: the Black (Linux native) AppImage from a finished host build.
# Run in an Ubuntu 22.04 (glibc 2.35) system with clang-18/lld-18 (apt.llvm.org) and libstdc++-13-dev
# (ubuntu-toolchain-r PPA), the host built there with -static-libstdc++ -static-libgcc:
#   cmake -S . -B <build> -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
#         -DCMAKE_EXE_LINKER_FLAGS='-static-libstdc++ -static-libgcc' && ninja -C <build> stage
#   packaging/appimage/build-appimage.sh [build dir] [out dir]
set -euo pipefail
cd "$(dirname "$0")/../.."
REPO=$PWD
BUILD="${1:-/work/bl-appimage}"
OUTDIR="${2:-$REPO/release}"
VERSION="$(cat VERSION)"
MARCH="x86-64-v2"
STAGE="$BUILD/stage"
LLVM=/usr/lib/llvm-18
GCCVER=13
[[ -f $STAGE/lib/libblack_host.a && -x $STAGE/black_tools ]] || { echo "no host build in $STAGE"; exit 1; }
[[ -x $LLVM/bin/clang ]] || { echo "clang-18 is missing ($LLVM)"; exit 1; }
[[ $(ldd --version | head -n1) == *2.35* ]] || { echo "build this on Ubuntu 22.04 (glibc 2.35)"; exit 1; }

APP="$(mktemp -d)/Black.AppDir"
mkdir -p "$APP"/usr/bin "$APP"/usr/lib/black-linux "$APP"/usr/share/black-linux/tools "$APP"/usr/share/doc/black-linux \
         "$APP"/toolchain/llvm/bin "$APP"/toolchain/llvm/lib "$APP"/toolchain/sysroot

# ---------------------------------------------------------------------------------------- the game's build
for f in black-linux black-linux-build; do
    sed -e "s|@VERSION@|$VERSION+appimage|g" -e "s|@MARCH@|$MARCH|g" "packaging/$f" > "$APP/usr/bin/$f"
    chmod 755 "$APP/usr/bin/$f"
done
install -m 755 packaging/appimage/AppRun "$APP/AppRun"
install -m 755 -s "$STAGE/xbe_recomp" "$STAGE/xbe_symbols" "$STAGE/black_tools" "$APP/usr/lib/black-linux/"
install -m 644 "$STAGE/lib/libblack_host.a" "$STAGE/lib/libSDL3.a" "$STAGE/lib/libglslang.a" \
               "$STAGE/lib/libglslang-default-resource-limits.a" "$STAGE/image_symbols.h" "$APP/usr/lib/black-linux/"
printf '%s\n' libSDL3.a libglslang.a libglslang-default-resource-limits.a > "$APP/usr/lib/black-linux/link-libs.txt"
D="$APP/usr/share/black-linux"
install -D -m 644 config/game.toml "$D/config/game.toml"
(cd sdk && find runtime harness/compat -name '*.h' -exec install -D -m 644 {} "$D/sdk/{}" \;)
cp -r sdk/xdk "$D/sdk/xdk"
install -m 644 tools/xdvdfs.py tools/europe_to_usa.py tools/black_hd_converter.py "$D/tools/"
install -m 644 src/common/europe.patch "$D/europe.patch"
install -D -m 644 data/skins/buttons.png "$D/skins/buttons.png"

# ---------------------------------------------------------------------------------------- clang/lld 18
T="$APP/toolchain/llvm"
cp -L "$LLVM/bin/clang" "$T/bin/clang-18"
ln -s clang-18 "$T/bin/clang"; ln -s clang-18 "$T/bin/clang++"
cp -L "$LLVM/bin/lld" "$T/bin/lld"
ln -s lld "$T/bin/ld.lld"
mkdir -p "$T/lib/clang"
cp -rL "$LLVM/lib/clang/18" "$T/lib/clang/18"
# only the resource headers and the runtime pieces a C++ program for x86_64 Linux may use
[[ -d $T/lib/clang/18/lib ]] && find "$T/lib/clang/18/lib" -type f ! -name '*x86_64*' -delete
rm -rf "$T/lib/clang/18/share"
[[ -f $T/lib/clang/18/include/stdarg.h ]] || { echo "clang's resource headers are missing"; exit 1; }
# their shared libraries, but none of glibc's or libgcc_s: those are the player's own
for bin in "$T/bin/clang-18" "$T/bin/lld"; do
    ldd "$bin" | awk '/=> \// {print $3}'
done | sort -u | while read -r lib; do
    case "$(basename "$lib")" in
        libc.so.*|libm.so.*|libdl.so.*|libpthread.so.*|librt.so.*|ld-linux*|libgcc_s.so.*) ;;
        *) cp -L "$lib" "$T/lib/" ;;
    esac
done
for f in "$T/bin/clang-18" "$T/bin/lld"; do patchelf --force-rpath --set-rpath '$ORIGIN/../lib' "$f"; done
for f in "$T"/lib/*.so*; do [[ -f $f && ! -L $f ]] && patchelf --force-rpath --set-rpath '$ORIGIN' "$f"; done
strip --strip-unneeded "$T"/lib/*.so* 2>/dev/null || true

# ---------------------------------------------------------------------------------------- the system root
# glibc 2.35 (Ubuntu 22.04) to link against, libstdc++ $GCCVER (linked in statically), the Vulkan loader's stub
S="$APP/toolchain/sysroot"
mkdir -p "$S/usr/lib/x86_64-linux-gnu" "$S/usr/lib64" "$S/usr/include"
ln -s usr/lib "$S/lib"; ln -s usr/lib64 "$S/lib64"
copy_pkg() {   # the files of a package, its docs and translations left out
    dpkg -L "$1" | while read -r f; do
        [[ -f $f && ! -d $f ]] || continue
        case "$f" in /usr/share/*|/etc/*|*/gconv/*|*/audit/*) continue ;; esac
        local real="$f"
        [[ $f == /lib/* ]] && real="/usr$f"
        [[ $f == /lib64/* ]] && real="/usr$f"
        mkdir -p "$S$(dirname "$real")"
        cp -P "$f" "$S$real" 2>/dev/null || cp -P "$real" "$S$real"
    done
}
for p in libc6-dev linux-libc-dev "libgcc-$GCCVER-dev" "libstdc++-$GCCVER-dev"; do copy_pkg "$p"; done
for l in libc.so.6 libm.so.6 libmvec.so.1 libpthread.so.0 libdl.so.2 librt.so.1 libgcc_s.so.1; do
    cp -L "/usr/lib/x86_64-linux-gnu/$l" "$S/usr/lib/x86_64-linux-gnu/$l"
done
cp -L /usr/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2 "$S/usr/lib/x86_64-linux-gnu/"
ln -sf ../lib/x86_64-linux-gnu/ld-linux-x86-64.so.2 "$S/usr/lib64/ld-linux-x86-64.so.2"
cp -L /usr/lib/x86_64-linux-gnu/libvulkan.so.1 "$S/usr/lib/x86_64-linux-gnu/libvulkan.so"
# links inside the system root point inside it: absolute ones are made relative, dangling ones removed
find "$S" -type l | while read -r l; do
    t=$(readlink "$l")
    if [[ $t == /* ]]; then
        tt="$t"; [[ $tt == /lib/* || $tt == /lib64/* ]] && tt="/usr$tt"
        ln -sfn "$(realpath -m --relative-to="$(dirname "$l")" "$S$tt")" "$l"
    fi
done
find "$S" -type l ! -exec test -e {} \; -print -delete | sed 's/^/dropped dangling link: /'
[[ -d $S/usr/lib/gcc/x86_64-linux-gnu/$GCCVER ]] || { echo "libgcc-$GCCVER-dev is missing"; exit 1; }
for d in "$S"/usr/lib/gcc/x86_64-linux-gnu/*; do [[ $(basename "$d") == "$GCCVER" ]] || rm -rf "$d"; done

# ---------------------------------------------------------------------------------------- desktop, docs
sed -e '/^Actions=/a X-AppImage-Version='"$VERSION" packaging/black-linux.desktop > "$APP/black-linux.desktop"
install -m 644 packaging/black-linux.svg "$APP/black-linux.svg"
ln -s black-linux.svg "$APP/.DirIcon"
install -m 644 packaging/appimage/README.txt "$APP/usr/share/doc/black-linux/README.txt"
{
    echo "black-linux $VERSION AppImage. This contains NO game code or game assets. Black is (c) Criterion Games / Electronic Arts."
    echo; echo "== black-linux =="; cat LICENSE
    echo; echo "== Black for Android (src/, desktop/) =="; cat LICENSE.black-android
    echo; echo "== XboxXBE-Recomp SDK (sdk/) =="; cat sdk/LICENSE
    echo; echo "== Third party in the host (toml++, Dear ImGui, SDL3, glslang, Zydis) =="; cat sdk/THIRD_PARTY.txt
    echo "SDL3: zlib licence, (c) Sam Lantinga. glslang: BSD-3-Clause/Apache-2.0, (c) Khronos Group. Zydis: MIT, (c) zyantific."
    echo; echo "== Bundled toolchain (toolchain/) =="
    echo "LLVM/Clang/LLD 18 (apt.llvm.org): Apache-2.0 WITH LLVM-exception, https://llvm.org/LICENSE.txt"
    echo "glibc 2.35 headers and link libraries (Ubuntu 22.04): LGPL-2.1-or-later, https://www.gnu.org/software/libc/"
    echo "Linux kernel headers (Ubuntu 22.04): GPL-2.0 WITH Linux-syscall-note"
    echo "GCC $GCCVER libstdc++/libgcc (ubuntu-toolchain-r PPA): GPL-3.0 WITH GCC Runtime Library Exception"
    echo "Vulkan loader link stub (Ubuntu 22.04): Apache-2.0, (c) Khronos Group / LunarG"
    echo "Shared libraries of clang/lld (Ubuntu 22.04: libffi, libedit, libz3, libxml2, ICU, zstd, zlib, ncurses, libbsd, libmd, xz):"
    echo "their own free licences, see the Ubuntu packages of the same names; sources at https://packages.ubuntu.com/jammy/"
} > "$APP/usr/share/doc/black-linux/copyright"

# ---------------------------------------------------------------------------------------- pack
TOOL=/opt/appimagetool/appimagetool-x86_64.AppImage
if [[ ! -x $TOOL ]]; then
    mkdir -p /opt/appimagetool
    curl -fsSL -o "$TOOL" https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage
    chmod +x "$TOOL"
fi
mkdir -p "$OUTDIR"
OUT="$OUTDIR/Black_Linux-$VERSION-x86_64.AppImage"
rm -f "$OUT"
du -sh "$APP" | sed 's/^/AppDir: /'
ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$TOOL" --no-appstream "$APP" "$OUT" >/tmp/appimagetool.log 2>&1 \
    || { cat /tmp/appimagetool.log; exit 1; }
rm -rf "$(dirname "$APP")"
echo "built $OUT ($(du -h "$OUT" | cut -f1))"
