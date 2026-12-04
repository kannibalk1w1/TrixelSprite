#!/bin/sh
# TriSprite Linux packages (based on the LibreSprite script).
# Run in build/bin after "ninja libresprite trisprite-cli". Makes
#   TriSprite-<version>-linux-<arch>.AppImage  one-file app
#   TriSprite-<version>-linux-<arch>.tar.gz    the same app as a folder
# Libraries (also glibc) are bundled with sharun, so both run on most
# distributions. Needs network access (lib4bin, appimagetool), xvfb-run.
set -eu

VERSION="${1:-dev}"
ARCH="$(uname -m)"
NAME="TriSprite-$VERSION-linux-$ARCH"
out=$(pwd)
desktop=../../desktop

chmod +x trisprite trisprite-cli
rm -rf TriSprite
mkdir -p TriSprite/usr/bin TriSprite/usr/lib
cp "$desktop/trisprite.desktop" TriSprite/
cp "$desktop/icons/hicolor/256x256/apps/trisprite.png" TriSprite/trisprite.png
mv ./*.so* TriSprite/usr/lib 2>/dev/null || true

# Bundle both programs and their libraries with lib4bin and sharun.
(
  cd TriSprite
  wget -q "https://raw.githubusercontent.com/VHSgunzo/sharun/refs/heads/main/lib4bin" -O ./lib4bin
  chmod +x ./lib4bin
  xvfb-run -a -- ./lib4bin -p -v -e -k -w \
    ../trisprite \
    ../trisprite-cli \
    /usr/lib/libpthread.so* \
    /usr/lib/librt.so* \
    /usr/lib/libstdc++.so*
  rm -f ./lib4bin
  ln ./sharun ./AppRun
  ./sharun -g
)

# The editor looks for data/ next to its program.
cp -r "$out"/data "$out"/TriSprite/bin/

# Folder package: start with ./TriSprite/AppRun (or bin/trisprite).
cp ../../LICENSE.txt ../../README.md TriSprite/
tar -czf "$out/$NAME.tar.gz" TriSprite

wget -q "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-$ARCH.AppImage" -O appimagetool
chmod +x ./appimagetool
./appimagetool --comp zstd \
  --mksquashfs-opt -Xcompression-level --mksquashfs-opt 22 \
  -n "$out"/TriSprite "$out/$NAME.AppImage"
rm -f appimagetool
