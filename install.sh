#!/usr/bin/env bash
# Installs PORTADAW 414 MKII for the current user (no administrator password).
#
#   curl -fsSL https://github.com/branelectro/portadaw/releases/latest/download/install.sh | bash
#
# Remove it again:   bash install.sh --uninstall      (tapes and settings are kept)
# Older release:     PORTADAW_TAG=v1.0.8 bash install.sh
set -euo pipefail

REPO="branelectro/portadaw"
APP="portadaw414"
DATA="${XDG_DATA_HOME:-$HOME/.local/share}"
DEST="$DATA/$APP"
BIN="$HOME/.local/bin"
APPS="$DATA/applications"
ICONS="$DATA/icons/hicolor/scalable/apps"
if [ -n "${PORTADAW_TAG:-}" ]; then
    BASE="${PORTADAW_BASE_URL:-https://github.com/$REPO/releases/download/$PORTADAW_TAG}"
else
    BASE="${PORTADAW_BASE_URL:-https://github.com/$REPO/releases/latest/download}"
fi
FILE="$APP-linux-x86_64.tar.gz"

say()  { printf '%s\n' "$*"; }
fail() { printf '\nSorry, the install stopped: %s\n' "$*" >&2; exit 1; }

refresh() {
    command -v update-desktop-database >/dev/null && update-desktop-database "$APPS" >/dev/null 2>&1 || true
    command -v gtk-update-icon-cache >/dev/null && gtk-update-icon-cache -q -t "$DATA/icons/hicolor" >/dev/null 2>&1 || true
}

if [ "${1:-}" = "--uninstall" ]; then
    rm -rf "$DEST" "$BIN/$APP" "$APPS/$APP.desktop" "$ICONS/$APP.svg"
    refresh
    say "PORTADAW 414 MKII has been removed. Your tapes (~/Documents/PORTADAW Tapes) and settings are untouched."
    exit 0
fi

# ---- checks ----------------------------------------------------------------
[ "$(uname -s)" = "Linux" ]  || fail "this version is for Linux."
[ "$(uname -m)" = "x86_64" ] || fail "this version is for 64-bit Intel/AMD computers (x86_64); yours is $(uname -m)."
for t in curl tar sha256sum; do command -v "$t" >/dev/null || fail "'$t' is needed. Please install it and run this again."; done
glibc="$(ldd --version 2>/dev/null | head -1 | grep -oE '[0-9]+\.[0-9]+$' || true)"
if [ -n "$glibc" ] && [ "$(printf '%s\n2.35\n' "$glibc" | sort -V | head -1)" != "2.35" ]; then
    fail "your system is too old (glibc $glibc; 2.35 or newer is needed, e.g. Ubuntu 22.04 or Fedora 36 and later)."
fi

# ---- download --------------------------------------------------------------
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
say "Downloading PORTADAW 414 MKII ..."
curl -fL --progress-bar -o "$tmp/$FILE" "$BASE/$FILE" || fail "could not download $BASE/$FILE (is there a release yet, and are you online?)."
curl -fsSL -o "$tmp/$FILE.sha256" "$BASE/$FILE.sha256" || fail "could not download the checksum file."
want="$(cut -d' ' -f1 "$tmp/$FILE.sha256")"; got="$(sha256sum "$tmp/$FILE" | cut -d' ' -f1)"
[ -n "$want" ] && [ "$want" = "$got" ] || fail "the download is damaged (checksum does not match). Please try again."

# ---- install ---------------------------------------------------------------
mkdir -p "$tmp/x" "$DATA" "$BIN" "$APPS" "$ICONS"
tar -xzf "$tmp/$FILE" -C "$tmp/x" --strip-components=1
[ -x "$tmp/x/AppRun" ] || fail "the download does not look right."
version="$(cat "$tmp/x/VERSION" 2>/dev/null || echo "")"
rm -rf "$DEST.old"; [ -d "$DEST" ] && mv "$DEST" "$DEST.old"
mv "$tmp/x" "$DEST"; rm -rf "$DEST.old"

ln -sf "$DEST/AppRun" "$BIN/$APP"
cp "$DEST/usr/share/icons/hicolor/scalable/apps/$APP.svg" "$ICONS/$APP.svg"
cat > "$APPS/$APP.desktop" <<DESK
[Desktop Entry]
Type=Application
Name=PORTADAW 414 MKII${version:+ v$version}
Comment=4-track cassette recorder studio
Exec="$DEST/AppRun" %f
Icon=$APP
Categories=AudioVideo;Audio;Recorder;
Terminal=false
StartupWMClass=$APP
DESK
refresh

say
say "Installed PORTADAW 414 MKII${version:+ v$version}."
say "Open it from your applications menu (log out and in again if it is not there yet),"
say "or type:  $APP"
case ":$PATH:" in *":$BIN:"*) ;; *) say "(To use that command, add $BIN to your PATH.)";; esac

# ---- audio system check (warn only) ---------------------------------------
has_jack() {
    local list f
    list="$(ldconfig -p 2>/dev/null || true)"
    case "$list" in *libjack.so.0*) return 0;; esac
    for f in /usr/lib*/libjack.so.0 /usr/lib/*/libjack.so.0 /usr/lib*/pipewire-0.3/jack/libjack.so.0 /usr/lib/*/pipewire-0.3/jack/libjack.so.0; do
        [ -e "$f" ] && return 0
    done
    return 1
}
if ! has_jack; then
    . /etc/os-release 2>/dev/null || true
    say
    say "One more thing: the audio connection library (JACK/PipeWire) was not found. Install it with:"
    case "${ID:-} ${ID_LIKE:-}" in
        *fedora*|*rhel*)   say "  sudo dnf install pipewire-jack-audio-connection-kit";;
        *debian*|*ubuntu*) say "  sudo apt install pipewire-jack";;
        *arch*)            say "  sudo pacman -S pipewire-jack";;
        *suse*)            say "  sudo zypper install pipewire-libjack-0_3";;
        *)                 say "  the package that provides libjack.so.0 (pipewire-jack or jack2)";;
    esac
fi
