#!/usr/bin/env bash
# Builds the downloadable Linux package: a folder with the program and the
# libraries it needs, packed as portadaw414-VERSION-linux-x86_64.tar.gz.
# Meant for Ubuntu 22.04 (an older system, so the result runs on newer ones too).
# Used by .github/workflows/release.yml. Run from anywhere:
#     packaging/linux/build-bundle.sh [output-folder]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$(mkdir -p "${1:-$ROOT/dist}" && cd "${1:-$ROOT/dist}" && pwd)"
WORK="${WORK:-$ROOT/build-bundle}"
SUDO=""; [ "$(id -u)" = 0 ] || SUDO="sudo"

SNDFILE_VER=1.2.2
SNDFILE_SHA256=3799ca9924d3125038880367bf1468e53a1b7e3686a934f098b7e1d286cdb80e
LINUXDEPLOY_URL=https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-x86_64.AppImage
LINUXDEPLOY_SHA256=c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d
GTKPLUGIN_URL=https://raw.githubusercontent.com/linuxdeploy/linuxdeploy-plugin-gtk/7a3fbc31a9e5075073ff8790f26effbac5f84453/linuxdeploy-plugin-gtk.sh
GTKPLUGIN_SHA256=b0f4cbc684a0103a9651f0955b635eaea0096b3a66c0f5a2c2aa337960375171

echo "== tools and libraries"
export DEBIAN_FRONTEND=noninteractive
$SUDO apt-get update -qq
$SUDO apt-get install -y -qq --no-install-recommends \
    build-essential pkg-config cmake curl ca-certificates file patchelf xz-utils git \
    libgtk-3-dev libjack-jackd2-dev librsvg2-common shared-mime-info \
    libmp3lame-dev libmpg123-dev libflac-dev libvorbis-dev libopus-dev libogg-dev

mkdir -p "$WORK"; cd "$WORK"

echo "== libsndfile $SNDFILE_VER (the system one is too old for MP3)"
if [ ! -f "sf/lib/libsndfile.so" ]; then
    curl -fsSL -o sndfile.tar.xz "https://github.com/libsndfile/libsndfile/releases/download/$SNDFILE_VER/libsndfile-$SNDFILE_VER.tar.xz"
    echo "$SNDFILE_SHA256  sndfile.tar.xz" | sha256sum -c -
    tar --no-same-owner -xf sndfile.tar.xz
    cmake -S "libsndfile-$SNDFILE_VER" -B sf-build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON \
          -DBUILD_PROGRAMS=OFF -DBUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF -DENABLE_MPEG=ON \
          -DCMAKE_INSTALL_PREFIX="$WORK/sf" -DCMAKE_INSTALL_LIBDIR=lib >/dev/null
    cmake --build sf-build -j"$(nproc)" >/dev/null
    cmake --install sf-build >/dev/null
fi
export PKG_CONFIG_PATH="$WORK/sf/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
export LD_LIBRARY_PATH="$WORK/sf/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

echo "== build the program"
cd "$ROOT"
git config --global --add safe.directory "$ROOT" 2>/dev/null || true
make clean >/dev/null
make -j"$(nproc)" CXXFLAGS="-O2 -ffast-math"
VERSION="$(./version.sh)"
make test CXXFLAGS="-O2 -ffast-math" | tail -2

echo "== gather the libraries"
cd "$WORK"
[ -f linuxdeploy ] || { curl -fsSL -o linuxdeploy "$LINUXDEPLOY_URL"; echo "$LINUXDEPLOY_SHA256  linuxdeploy" | sha256sum -c -; chmod +x linuxdeploy; }
[ -f linuxdeploy-plugin-gtk.sh ] || { curl -fsSL -o linuxdeploy-plugin-gtk.sh "$GTKPLUGIN_URL"; echo "$GTKPLUGIN_SHA256  linuxdeploy-plugin-gtk.sh" | sha256sum -c -; chmod +x linuxdeploy-plugin-gtk.sh; }
rm -rf AppDir; mkdir AppDir
sed -e 's|"@BIN@"|portadaw414|' -e "s|@VERSION@|$VERSION|" "$ROOT/packaging/portadaw414.desktop" > portadaw414.desktop
export DEPLOY_GTK_VERSION=3 APPIMAGE_EXTRACT_AND_RUN=1 PATH="$WORK:$PATH"
# libjack is NOT bundled: PipeWire and JACK each supply their own on the user's system.
./linuxdeploy --appdir AppDir --plugin gtk \
    --executable "$ROOT/build/portadaw414" \
    --desktop-file portadaw414.desktop \
    --icon-file "$ROOT/packaging/portadaw414.svg" \
    --exclude-library "libjack.so*" --exclude-library "libjackserver.so*"

echo "== pack"
NAME="portadaw414-$VERSION-linux-x86_64"
rm -f AppDir/AppRun; install -m755 "$ROOT/packaging/linux/AppRun" AppDir/AppRun   # runs the GTK setup hooks
echo "$VERSION" > AppDir/VERSION
install -D -m644 "$ROOT/docs/PORTADAW 414 MKII Operation Manual.pdf" "AppDir/usr/share/doc/portadaw414/PORTADAW 414 MKII Operation Manual.pdf"   # Setup > Operation manual opens it
rm -rf "$NAME"; mv AppDir "$NAME"
tar -C . -czf "$OUT/$NAME.tar.gz" "$NAME"
(cd "$OUT" && sha256sum "$NAME.tar.gz" > "$NAME.tar.gz.sha256")
echo "$VERSION" > "$OUT/VERSION"
ls -l "$OUT"
