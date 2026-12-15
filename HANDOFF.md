# PORTADAW 414 MKII (BRANELECTRO): project handoff

Read this first. It is written so that a model (or person) with no memory of the
original chat can continue the work. Last updated 2026-12-14.

Project folder: `Portastudio DAW` (wherever the owner keeps it).
The project was first built in `Portastudio DAW (2)`, and the owner's messages
below use that name. It has since moved here, so their instruction to ignore
`Portastudio DAW` no longer applies.

---

## 1. The original request, word for word

~~~~text
I want you to create a Digital Audio Workstation app that will run on Linux (fedora specifically but ideally would run on all linux distros). I want it to be based on the Tascam Portastudio 414 cassette multitrack recorder. I want all of the knobs, sliders, and switches to do exactly what they are supposed to do on the original unit, so you will have to do some research and see as much information as you can find on the values and everything of the potentiometers and everything used. I want it to be a 1:1 re-creation of the original hardware unit, but all of it put into a digital audio workstation that will function similarly. furthermore, sound-wise I want it to sound exactly like a cassette mulitrack recorder when the audio is processed. Make it sound exactly like a cassette. Also, the inputs, give them the exact sound that the preamps on the original portastudio would have. Make the eq have the same values as the original and function identically. so when it's all done, the workflow would be identical to the actual hardware unit, from the input (find a clever way to integrate the audio unit channel selection so that any audio interface can connect an easily route to the tracks on the daw). Make it maximum 4 tracks simultaneous recording, or however many the 414 would allow. Any other features like bounce or bus tracks, make them function identically too. I have started a folder in my documents folder called "portastudio daw (2)" ignore the other folder labeled "Portastudio DAW" and have placed an image in there for a gui reference, feel free to build the daw in that folder. please ask for any clarification if needed. Also, can we make the eject button the way that you export the finished stereo track?
~~~~

## 2. Later messages from the owner, word for word

~~~~text
run the app so I can try it out
~~~~

~~~~text
I think it looks phenomenal. Can you create a document of some sort in the project folder that summarizes this whole chat as well as the scope of the project, including my original prompt word for word, so that if I want to make changes at any point I can simply point any model to the document and it will know exactly where to pick up from?
~~~~

~~~~text
yes, set up git
~~~~

~~~~text
yes, update the paths and commit
~~~~

~~~~text
when I run the app, it doesn't seem like record functions properly. I assume it's supposed to be like press record, then it goes into standby, then press play and it starts recording, however when I press record it goes into standby and when i press play it just starts playing and record becomes disengaged. check and make sure it's functioning properly. Also, how do I record-enable tracks? I can't figure it out
~~~~

~~~~text
yes, add the "No track armed" message and then launch the app
~~~~

~~~~text
it seems right. could you create an operational manual in a pdf document for how to use the plugin and make it look like an old portastudio manual just for fun, but I also want it to cover everything the original manual covers so that people will know exactly how to use the app
~~~~

~~~~text
it looks great. Let's go through and adjust the branding a bit to separate it from the original unit. Update the manual as well as the app itself. Change "TASCAM" to "BRANELECTRO" and change all of the Portastudio information to say "PORTADAW 414 MKII" and the version number of the app right after that. Make the version number automatically update with each new update of the app.
~~~~

~~~~text
you don't need to add the version number to the manual, it can just be updated as a whole if there are major updates ever to the app, otherwise the manual can stay as is
~~~~

~~~~text
[photo of the 414 MkII] instead can we make it all uppercase in PORTADAW just like the original, and can we sort of copy the typeface of the original in this photo?
~~~~

~~~~text
I think I like how the text in the manual looked better before, can you change the typeface and style back to the way it was before but keep the new text
~~~~

~~~~text
can we include instructions on how to install the app in the beginning of the manual
~~~~

~~~~text
I think I'm fine with the current branding, it is different enough and since it will be free  I'm not too worried about it being taken down. Even so, we can change it then if that happens. go ahead and change DBX to BDX. I will set up a github repo and I will send you the info when I have it
~~~~

~~~~text
can you change the "bdx" under the tape deck to be in lower case and sort of have the same style as the dbx logo on that photo that I sent earlier?
~~~~

---

## 3. Where things stand

* The owner reported that recording did not work: every RECORD FUNCTION switch
  was on SAFE, so RECORD + PLAY only played (correct per the manual). A
  "No track armed" note was added at their request. A real take on their
  interface is still unconfirmed.
* The app is built and runs. After the first delivery the owner ran it and said
  it "looks phenomenal".
* **Not yet confirmed by anyone:** how it sounds, preamp feel, overdub timing on
  the real interface. The owner had not reported on these when this was written.
  Ask before assuming they are fine.
* Engine tests and the off-screen UI test passed on the last change to the code.
* The project is a local git repository (branch `main`, no remote). Commit each
  finished change once the tests pass. Do not push or add a remote unless the
  owner asks. `build/` and `docs/reference/` are deliberately ignored.

## 4. Scope

A Linux DAW (Fedora first, any distro ideally) that is a 1:1 software version of
the Tascam Portastudio 414 cassette 4-track:

| Requirement (from the prompt) | How it is met |
|---|---|
| Every knob, slider, switch does what the hardware does | All panel controls are live; see `src/engine.cpp` |
| Researched values | Factory service manual schematics; see `docs/MODEL.md` |
| Sounds like a cassette multitrack | Tape, dbx, wow/flutter, noise model in `src/tape.*` |
| Original preamp sound on inputs | Circuit model of MIC/LINE, XLR, GUITAR stages |
| EQ same values and behaviour | Actual EQ network solved by nodal analysis |
| Same workflow, bounce, buses | Record function, tape cue, ping-pong, punch-in, zero return |
| Any audio interface routes to tracks | Every jack is a JACK/PipeWire port; click a jack to patch |
| Max simultaneous tracks as on the 414 | 4 (direct recording) |
| Eject exports the stereo track | EJECT key: whole-tape render or last playback pass |
| GUI from the reference image | the owner's reference photo (local only, git-ignored); drawn in Cairo |

### Decisions made by the assistant (the owner did not choose these)

Change any of them if the owner asks.

* Modelled the **414 MkII**, because the photo is one. The original 414 lacks the
  XLR and guitar inputs.
* **EQ follows the schematic** (about +/-13 dB at 100 Hz, +/-14 dB at 10 kHz),
  not the spec sheet's "+/-10 dB". The owner was told and offered a limit; no
  answer yet.
* **EJECT key added** next to PAUSE (the hardware has none).
* A **rear-panel strip** was added above the photo's layout for POWER, XLR,
  GUITAR IN + TRIM and PATCH BAY.
* Fast wind runs at the real speed (115 s for a C-60). Default tape is C-60.
* No phantom power, no built-in effects (the sends are audio ports).
* Branding (owner's request): maker "BRANELECTRO", product "PORTADAW 414 MKII",
  version after the name on the panel, window title and app menu. The manual
  carries no version number and does not name the original maker. Developer docs
  (this file, `docs/MODEL.md`) still name the Tascam unit that was modelled.
* Version is `./version.sh`: `VERSION` file + count of commits touching `src`,
  `packaging`, `Makefile`, `VERSION` (+1 while those are uncommitted). Rebuild
  after committing is not needed. Edit `VERSION` for a major update, and only
  then does the manual need a new edition (unless behaviour changes).
* Files from the old name are carried over on first run: settings copied from
  `~/.config/portastudio414`, tape folder "Portastudio Tapes" renamed.
* C++20, GTK3 + Cairo, JACK API, libsndfile.

## 5. Chat summary

1. Owner gave the request above.
2. Assistant looked at the reference photo, then found the official 414 MkII
   owner's manual and the service manual with full schematics and parts lists.
   The request invited questions; the assistant went ahead with defaults and
   reported the choices instead.
3. Wrote the circuit models, tape/dbx model, engine, export, JACK layer, panel,
   and two test programs.
4. Fixed during testing: EQ output sign; treble loss with dbx on (better tape
   interpolation, wider filters); overdub alignment ignoring PITCH; mixdown
   capture appending after a wind; a second app instance being able to overwrite
   settings.
5. Delivered, stating that the sound had not been judged by ear or compared with
   a real unit.
6. Owner asked to run it. It was launched and auto-patched to their USB audio
   interface (inputs 1-2 to MIC/LINE 1-2, PHONES to outputs).
   They were given a first-recording walkthrough.
7. Owner said it looks phenomenal and asked for this document.
8. Owner accepted the offer to set up git.

## 6. Build, run, test

    cd "<project folder>"
    ./build/portadaw414     # run the existing build
    make install               # add to the app menu (PREFIX=~/.local by default; `make uninstall` removes)
    ./build.sh                 # rebuild (needs the dev packages)
    make test                  # engine bench tests
    make uitest                # panel test on an off-screen display

A running copy does not pick up a rebuild: quit and relaunch it. Only one
instance runs at a time.

### Building without the dev packages

On this machine `gtk3-devel` and `pipewire-jack-audio-connection-kit-devel` were
**not installed**, and sudo needs the owner's password. If they are still
missing, either ask the owner to run the `dnf` line that `./build.sh` prints, or
unpack the headers into a temporary folder (no root needed):

```bash
T=$(mktemp -d); mkdir -p $T/rpms $T/sysroot $T/libs
dnf download --resolve --arch=x86_64 --arch=noarch --destdir $T/rpms gtk3-devel pipewire-jack-audio-connection-kit-devel
(cd $T/sysroot && for f in ../rpms/*.rpm; do rpm2cpio $f | cpio -idm --quiet; done)
for l in $T/sysroot/usr/lib64/*.so $T/sysroot/usr/lib64/pipewire-0.3/jack/*.so; do
  b=$(basename $l); real=$(ls /usr/lib64/$b.* /usr/lib64/pipewire-0.3/jack/$b.* 2>/dev/null | sort | head -1)
  [ -n "$real" ] && ln -sf $real $T/libs/$b
done
export PKG_CONFIG_LIBDIR=$T/sysroot/usr/lib64/pkgconfig:$T/sysroot/usr/share/pkgconfig:/usr/lib64/pkgconfig:/usr/share/pkgconfig
export PKG_CONFIG_SYSROOT_DIR=$T/sysroot
make all LDFLAGS=-L$T/libs      # same LDFLAGS for "make test" and "make uitest"
```

## 7. Code map

| File | Contents |
|---|---|
| `src/dsp.h` | biquads, noise, half-band 2x resampler, pot tapers, op-amp clipping |
| `src/circuits.h` | TRIM stages, XLR gain, `Equalizer` (nodal solve), pan law |
| `src/tape.h/.cpp` | `Tape` storage and file format, dbx, record/playback chains, wow/flutter, sinc read |
| `src/engine.h/.cpp` | controls, jacks, mixer, monitor, record select, transport, meters, counter, latency |
| `src/export.h/.cpp` | offline mixdown and WAV/FLAC/MP3 writing |
| `src/audio.h/.cpp` | JACK client, patching, latency query |
| `src/gui.h/.cpp` | panel drawing, mouse/keys, patch bay, tape and eject dialogs, settings, autosave |
| `src/wordmark.h` | the panel name badges as hand-built vector letters; `--logos prefix` writes them as PNGs (unused: the owner preferred the manual's own fonts) |
| `tests/test_engine.cpp` | figures from the manuals, recorder behaviour, 4-track, CPU load |
| `tests/test_ui.cpp` | includes `gui.cpp` and sends synthetic events |
| `docs/MODEL.md` | what is exact and what is approximated |
| `docs/PORTADAW 414 MKII Operation Manual.pdf` | retro-styled user manual (unofficial, original text) |
| `docs/manual/make_manual.py` | builds that PDF; update it when behaviour changes, then rerun |
| `docs/reference/` | copies of the owner's and service manuals |
| `README.md` | user guide |

### How the engine works

* Runs at 2x the interface rate (1x at 80 kHz and above). Tape is stored at
  48 kHz, 4 channels, with 1.0 = reference level ("0" on the meters).
* Signal path per channel: preamp -> INPUT switch -> fader -> EQ -> PAN, EFFECT 1,
  EFFECT 2/CUE, direct out. Buses -> master -> LINE OUT. A divided LINE OUT
  feeds the L/R record positions, so MASTER affects bus recording, not direct.
* Levels: 0 dBFS out = +6 dBV. TAPE OUT reference = -10 dBV. Record selector
  reference = -18 dBV. A -18 dBFS source arrives as -50 dBV (mic), -10 dBV
  (line) or -30 dBV (instrument).
* Overdub alignment: while recording, the write head and any TAPE-input channel
  are delayed by the interface round trip plus resampler delay.
* GUI to audio thread: controls are atomics, transport is a small command queue.
  Tape swaps go through `Audio::suspend()`.
* Panel coordinates are pixels of the reference photo scaled to 1600 px wide.

### Files the app writes

* Tapes: `~/Documents/PORTADAW Tapes/*.p414` (4-channel float WAV/RF64 with a
  metadata comment). About 46 MB per recorded minute. Saved when the transport
  stops and on quit.
* Settings and patching: `~/.config/portadaw414/settings.ini`.

These hold the owner's recordings and setup. Do not delete or overwrite them
during development. Changing the tape format or control names must stay
compatible with what is already saved.

## 8. Rules for testing on this machine

* `make uitest` uses a throwaway HOME and never auto-patches, so it records
  nothing from the owner's mic. Keep it that way.
* Do not open windows, play audio or record the mic without the owner asking.
* `--screenshot file.png` renders the panel without a display or audio:

      ./build/portadaw414 --screenshot /some/temp/panel.png

  It draws its own static version of the controls (in `runApp`), so a change to
  `onDraw` may need the same change there.

## 9. Known limits and possible next steps

Nothing here was requested; do not start on it unprompted.

* Sound is modelled to published figures, never matched to a real unit. Test
  tones and a sweep from a real 414 would allow tuning `src/tape.cpp`.
* dbx time constants and emphasis corners are estimates.
* Pot taper curves are assumed (15 % at centre).
* Wow and flutter has not been measured with a WRMS weighting.
* A sample-rate change while running is not handled.
* The footswitch is the F key only (no MIDI).
* The whole-tape export has no live or effect-return inputs, and uses the panel
  as currently set.
* No undo, as on tape.
* With the protect tabs out, RECORD + PLAY just plays.
* Built and tested only on Fedora 45. Other distros build from source.

## 10. Source documents

* Owner's manual: <https://cf.tascam.jp/wp-content/uploads/downloads/products/old/317/porta_414mkii_manual.pdf>
* Service manual: <https://audiopro.r-massive.com/Tascam/Tascam%20%28TEAC%29%20414%20%28mk2%29%20Service%20Manual.pdf>

Local copies are in `docs/reference/` (copyright TEAC; do not redistribute). The
service manual is scanned images, so render pages to read them, for example
`pdftoppm -r 220 -f 27 -l 27 -png docs/reference/414mkII-service-manual.pdf out`.

| Service manual PDF page | Contents |
|---|---|
| 2-4 | specifications |
| 8-10 | playback/record targets, response limits, crosstalk, noise |
| 17 | block diagram |
| 18, 22 | level diagrams |
| 19-20 | parts lists (pot types and values) |
| 26 | mixer PCB: buses, master, monitor, record select, meters |
| 27 / 28 | channels 1-2 / 3-4: preamp, EQ, pan, sends |
| 29-32, 35-36 | bottom PCB: record/playback amps, dbx, bias, transport |
| 33 | XLR and guitar input board |

## 10b. Public release notes

The owner will publish on GitHub (free, so a take-down risk is accepted; rename
if it happens). They are creating the repo and will send its address. **Nothing
has been published and no remote exists.**

Done so far: history rewritten so every commit uses `branai@localhost`; the
reference photo and personal details (home path, audio interface name) were
removed from all history (photo is local-only, git-ignored); the manual has an
install chapter; version is automatic (`./version.sh`, currently 1.0.7).

Agreed plan, not started (do in this order, and ask before publishing anything):
1. License: owner chose GPL-3.0 (done: `LICENSE`, README section). Source files
   have no per-file headers; optional.
2. Once the repo address arrives: add the remote only when told, and push only
   when told.
3. One-line installer: `install.sh` attached to each GitHub release, run as
   `curl -fsSL <release-url>/install.sh | bash`. It downloads a prebuilt
   AppImage into the user's home, adds the `.desktop` entry and icon (see
   `packaging/`), and needs no root. Build the AppImage in GitHub Actions on an
   older Ubuntu LTS so it runs on older distros; test on Fedora, Ubuntu, Arch.
   Call the first release a beta (only Fedora 45 has been tested).
4. Later, optionally Flathub. Its policy (as of late 2026) requires disclosing
   AI-generated material and forbids AI-written manifests/submission text, so the
   owner would write the manifest and submission themselves.

Later, after the Linux release (discussed with the owner; not started, do not
begin unprompted):
5. Cross-platform audio. Only `src/audio.cpp` and `src/audio.h` (about 180 lines)
   touch JACK; the engine, tape, circuits, export and drawing code are portable
   (the only other Linux-specific bits are `<unistd.h>` in `audio.cpp`, `<sys/stat.h>`
   in `gui.cpp`, and the `~/.config` and `~/Documents` paths). Replace JACK with a
   cross-platform library (PortAudio or miniaudio) behind the same interface.
   This also helps Linux users without JACK/PipeWire. The click-a-jack patching
   needs its own routing screen (device inputs/outputs per jack) because it is
   modelled on JACK ports today.
6. Windows, then macOS. Build all three in GitHub Actions (free runners), so no
   Mac or PC is needed to build. Real hardware testers are needed for audio
   (crackle, device names, latency). Mac needs an app bundle and disk image, built
   for Intel and Apple Silicon. Signing is optional: Apple notarization costs
   about $99/year; a Windows certificate about $100-400/year; unsigned builds
   show security warnings, so the README would need a short note.
   Settings/tapes paths need per-OS locations.

PUBLISHED 2026-12-15: https://github.com/branelectro/portadaw (public, branch `main`,
remote `origin`; `gh` is logged in as `branelectro`; push with
`git -c credential.helper='!gh auth git-credential' push` to avoid changing global
git config). The old TASCAM-branded manual was removed from history before the
first push. Next: the one-line installer and releases (items 1-4 above; the
license item is done).

Repository plan (owner asked, assistant recommended, owner agreed): ONE public
GitHub repo named `portadaw` for every model (414 MKII first; an 8-track or others
later) so the engine, tape model, drawing and audio code are shared. Create it
empty (no README, license or .gitignore: the project has them). When a second model
appears, move the shared code into `core/` and each model into its own folder,
release per model (for example tag `414-v1.0.8`), and make `version.sh` count
changes per model. Do not restructure before then. GitHub can rename a repo
later and redirects the old links.

Naming notes: on-screen and manual text says "BDX" where the original says
"dbx" (code names such as `DBX_SW` and the saved setting key `dbx` are unchanged
on purpose). The mark under the tape deck is lowercase "bdx" drawn by
`wordmark::noiseRuns` (heavy rounded letters); the switch label stays "BDX".
PORTASTUDIO is TEAC's registered trademark; the owner accepted the risk.
Do not publish `docs/reference/` (TASCAM manuals; ignored) or the reference photo.

## 11. Keeping this file useful

After making changes, update sections 3, 4, 5 and 9, append the owner's new
requests to section 2 verbatim, and run both tests.
