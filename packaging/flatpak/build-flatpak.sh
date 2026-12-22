#!/bin/bash
# build-flatpak.sh: the Black (Linux native) Flatpak bundle, from the AppImage's contents.
# Needs flatpak, flatpak-builder and org.gnome.Platform//51 + org.gnome.Sdk//51 (Flathub).
#   packaging/flatpak/build-flatpak.sh <Black_Linux-*-x86_64.AppImage> [out dir]
# The AppImage brings what was built on Ubuntu 22.04 (recompiler, host libraries, clang/lld 18, the
# glibc 2.35 build root); the launchers come from packaging/ so their fixes do not wait for an AppImage.
set -euo pipefail
cd "$(dirname "$0")/../.."
REPO=$PWD
APPIMAGE="$(readlink -f "${1:?usage: build-flatpak.sh <AppImage> [out dir]}")"
OUTDIR="$(readlink -f "${2:-$REPO/release}")"
VERSION="$(cat VERSION)"
MARCH="x86-64-v2"
ID=io.github.Katon17.BlackLinux
W="${FLATPAK_WORK:-${XDG_CACHE_HOME:-$HOME/.cache}/black-flatpak}"   # about 2 GB of builder state, outside the repo
rm -rf "$W/appdir" "$W/stage"; mkdir -p "$W" "$OUTDIR"

(cd "$W" && "$APPIMAGE" --appimage-extract >/dev/null && mv squashfs-root appdir)
A="$W/appdir"; S="$W/stage"
[[ -x $A/toolchain/llvm/bin/clang-18 && -d $A/toolchain/sysroot && -f $A/usr/lib/black-linux/libblack_host.a ]] \
    || { echo "$APPIMAGE is not a Black AppImage"; exit 1; }

mkdir -p "$S/bin" "$S/lib" "$S/share/applications" "$S/share/icons/hicolor/scalable/apps" "$S/share/metainfo" "$S/share/doc"
cp -a "$A/usr/lib/black-linux" "$S/lib/"
cp -a "$A/usr/share/black-linux" "$S/share/"
cp -a "$A/usr/share/doc/black-linux" "$S/share/doc/"
cp -a "$A/toolchain" "$S/"
install -m 644 tools/black_hd_converter.py "$S/share/black-linux/tools/"
for f in black-linux black-linux-build; do
    sed -e "s|@VERSION@|$VERSION+flatpak|g" -e "s|@MARCH@|$MARCH|g" "packaging/$f" > "$S/bin/$f"
    chmod 755 "$S/bin/$f"
done
install -m 755 packaging/flatpak/black-linux-flatpak "$S/bin/"
sed -e "s|^Exec=black-linux|Exec=black-linux-flatpak|" -e "s|^Icon=.*|Icon=$ID|" -e "/^X-AppImage/d" \
    packaging/black-linux.desktop > "$S/share/applications/$ID.desktop"
install -m 644 packaging/black-linux.svg "$S/share/icons/hicolor/scalable/apps/$ID.svg"
install -m 644 "packaging/flatpak/$ID.metainfo.xml" "$S/share/metainfo/"
grep -q "release version=\"$VERSION\"" "$S/share/metainfo/$ID.metainfo.xml" || { echo "add <release version=\"$VERSION\"> to the metainfo"; exit 1; }
cp "packaging/flatpak/$ID.yml" "$W/"

flatpak-builder --force-clean --disable-rofiles-fuse --state-dir="$W/state" --repo="$W/repo" \
    --default-branch=stable "$W/build" "$W/$ID.yml"
flatpak build-bundle --runtime-repo=https://dl.flathub.org/repo/flathub.flatpakrepo \
    "$W/repo" "$OUTDIR/Black_Linux-$VERSION-x86_64.flatpak" "$ID" stable
rm -rf "$W/appdir" "$W/stage"
echo "built $OUTDIR/Black_Linux-$VERSION-x86_64.flatpak ($(du -h "$OUTDIR/Black_Linux-$VERSION-x86_64.flatpak" | cut -f1))"
