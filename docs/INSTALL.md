PORTADAW 414 MKII for Linux: install instructions
==================================================

Needs: 64-bit Linux (Ubuntu 22.04, Debian 12, Fedora 36 or newer, or similar)
with PipeWire (standard) or a JACK server. No administrator password.

QUICK INSTALL
  Paste into a terminal:

    curl -fsSL https://github.com/branelectro/portadaw/releases/latest/download/install.sh | bash

  It downloads the app, checks it, and adds PORTADAW 414 MKII to your
  applications menu. Run it again to update.

START IT
  Open PORTADAW 414 MKII from your applications menu, or type: portadaw414
  (if that is not found, log out and in, or add ~/.local/bin to your PATH).
  On first start your default audio interface is patched: inputs 1-2 to
  MIC/LINE 1-2, outputs to PHONES. Click any jack to choose another channel.

REMOVE IT
    curl -fsSL https://github.com/branelectro/portadaw/releases/latest/download/install.sh | bash -s -- --uninstall

  Your tapes (~/Documents/PORTADAW Tapes) and settings are kept.

INSTALL BY HAND
    mkdir -p ~/.local/share/portadaw414
    tar -xzf portadaw414-linux-x86_64.tar.gz -C ~/.local/share/portadaw414 --strip-components=1
    ~/.local/share/portadaw414/AppRun

IF SOMETHING IS MISSING
  No audio library: install pipewire-jack (Debian/Ubuntu/Arch) or
  pipewire-jack-audio-connection-kit (Fedora).
  Hearing yourself twice: turn off your interface's direct monitoring and
  use headphones when recording with a microphone.

MANUAL
  The operation manual is in the app (Setup > Operation manual) and at
  https://portadaw.app/ (Linux page).

SOURCE: https://github.com/branelectro/portadaw   Licence: GPL-3.0
Support: https://buymeacoffee.com/branasaurus
