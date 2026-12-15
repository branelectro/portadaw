# BRANELECTRO PORTADAW 414 MKII

A software 4-track cassette recorder for Linux. Personal project.

## Try it in your browser

Nothing to install: **https://portadaw.app** (the recorder itself is at `/app/`). Use a recent
Chrome or Edge. Tapes are kept in your browser's storage, and EJECT mixes down
to WAV or MP3. The page has a **Manual** button, and the manual is also here:
[docs/PORTADAW 414 MKII Browser Manual.pdf](docs/PORTADAW%20414%20MKII%20Browser%20Manual.pdf).
It is a work in progress, so the Linux app below is still the complete version.

## Install

Linux, 64-bit (Ubuntu 22.04, Debian 12, Fedora 36 or newer, or similar), with
PipeWire (its JACK support is standard) or a JACK server. One command, no
administrator password; it adds PORTADAW 414 MKII to your applications menu:

    curl -fsSL https://github.com/branelectro/portadaw/releases/latest/download/install.sh | bash

Run it again to update. To remove it (your tapes and settings stay):

    curl -fsSL https://github.com/branelectro/portadaw/releases/latest/download/install.sh | bash -s -- --uninstall

This is a beta: it has only been tried on Fedora 45 and Ubuntu 22.04.

## Build it yourself

    ./build.sh --install              # build and add it to your app menu
    ./build/portadaw414               # or run it straight from the folder

`./build.sh` tells you which packages to install if any are missing.

The full operator's manual, in period style, is also in the app (Setup > Operation manual):
[docs/PORTADAW 414 MKII Operation Manual.pdf](docs/PORTADAW%20414%20MKII%20Operation%20Manual.pdf).

## Plugging in

Click any jack on the recorder (MIC/LINE IN, PHONES, the rear strip) and pick a
channel from any audio interface, or use **PATCH BAY**. On first start your
default interface is patched: inputs 1-2 to MIC/LINE 1-2, outputs to PHONES.

For each input, tell it what is plugged in. This sets how much TRIM it needs,
as on the hardware:

| Setting | A -18 dBFS signal arrives as | TRIM |
|---|---|---|
| Microphone | -50 dBV | up |
| Line | -10 dBV | down |
| Instrument | -30 dBV | about half |

If your interface already has gain knobs, keep its peaks around -12 dBFS and use
*Source level correction* if the meters run hot or cold. There is no phantom
power, as on the original.

Turn off your interface's direct monitoring unless you want to hear the clean
input next to the PORTADAW's output. Use headphones when recording with a mic.

## Workflow (same as the hardware)

* **Record one channel to one track:** INPUT = MIC/LINE, RECORD FUNCTION = the
  track number (switch up), set TRIM and fader, press RECORD then PLAY.
* **Record a mix:** RECORD FUNCTION = L (tracks 1, 3) or R (tracks 2, 4) and PAN
  the channels to that side. MASTER then sets the record level.
* **Four at once:** set all four switches to their track numbers.
* **Nothing armed:** with every RECORD FUNCTION switch on SAFE, RECORD + PLAY
  only plays, and the panel shows "No track armed".
* **Hear tape while overdubbing:** EFFECT 2 / TAPE CUE switch to TAPE CUE, press
  the lowest MONITOR button, turn up the channels' EFFECT 2/TAPE CUE knobs.
* **Punch in:** during PLAY, press RECORD (or the F key, the footswitch). STOP or
  F punches out.
* **Bounce:** INPUT = TAPE on the source channels, PAN them to one side, set the
  empty track to that side, record.
* **Mix down / export:** the **EJECT** key (added; the real unit has none).
  Export the whole tape through the mixer as set, or your last playback pass
  including every fader move. WAV, FLAC or MP3.

Keys: Space play/stop, R record, P pause, Left/Right wind, F punch, E eject,
0 reset counter. Drag or scroll knobs; Shift for fine; double-click resets.

Tapes are saved to `~/Documents/PORTADAW Tapes/` when the transport stops.
Recording over a track erases it, with no undo, as on tape. Use the Tape menu to
save a copy or punch out the protect tabs.

Overdubs are shifted to make up for your interface's delay. If they still land
early or late, adjust **Setup > Overdub timing**.

## How close is it?

See [docs/MODEL.md](docs/MODEL.md). In short: the mixer, EQ, preamp gain, pan,
routing and levels follow the factory schematics. The tape, BDX and transport
are modelled to meet the service manual's figures. None of it has been compared
with a physical 414.

## Version

The panel and window title show it, for example v1.0.3. `./version.sh` works it
out from the `VERSION` file (major updates, edited by hand) and the number of
commits that changed the app, so it rises by itself with each update.

## Tests

    make test      # engine against the manual's figures
    make uitest    # clicks through the panel off screen

## License

Copyright (C) 2026 BRANELECTRO. This program is free software: you can
redistribute it and modify it under the terms of the GNU General Public License
version 3 (see `LICENSE`). It comes with no warranty. It is an independent
project, not made or endorsed by the makers of the unit it models; all product
names belong to their owners.

