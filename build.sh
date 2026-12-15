#!/usr/bin/env bash
# Build (and optionally install) PortaDAW 414 MKII.   ./build.sh [--install]
set -e
cd "$(dirname "$0")"
missing=()
command -v g++ >/dev/null || missing+=(g++)
command -v make >/dev/null || missing+=(make)
command -v pkg-config >/dev/null || missing+=(pkg-config)
for p in gtk+-3.0 jack sndfile; do pkg-config --exists "$p" 2>/dev/null || missing+=("$p"); done
if [ ${#missing[@]} -gt 0 ]; then
    echo "Missing: ${missing[*]}"
    echo
    echo "Fedora:        sudo dnf install gcc-c++ make pkgconf-pkg-config gtk3-devel pipewire-jack-audio-connection-kit-devel libsndfile-devel"
    echo "Debian/Ubuntu: sudo apt install g++ make pkg-config libgtk-3-dev libjack-jackd2-dev libsndfile1-dev pipewire-jack"
    echo "Arch:          sudo pacman -S --needed base-devel gtk3 pipewire-jack libsndfile"
    echo "openSUSE:      sudo zypper install gcc-c++ make pkg-config gtk3-devel pipewire-libjack-0_3-devel libsndfile-devel"
    exit 1
fi
make -j"$(nproc)"
if [ "$1" = "--install" ]; then
    make install
    echo "Installed. Look for 'PortaDAW 414 MKII' in your applications."
else
    echo "Built: build/portadaw414"
fi
