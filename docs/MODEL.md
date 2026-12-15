# What is modelled, and from what

## Sources
* 414MKII Owner's Manual: <https://cf.tascam.jp/wp-content/uploads/downloads/products/old/317/porta_414mkii_manual.pdf>
* 414MKII Service Manual with schematics: <https://audiopro.r-massive.com/Tascam/Tascam%20%28TEAC%29%20414%20%28mk2%29%20Service%20Manual.pdf>

The model is the **MkII** (the unit in the reference photo), which adds the XLR
and guitar inputs to the original 414.

## From the schematics (component values)
| Part | Circuit |
|---|---|
| MIC/LINE preamp | NJM2068, 220k feedback, 10k reverse-log TRIM, 68 ohm, 22 uF (0 to 43 dB) |
| XLR | 1.2k + 2.7k input network, 10k / 4.3k instrumentation pair |
| GUITAR | 1M buffer, 470k feedback, 10k TRIM, 100 ohm (0 to 40 dB) |
| EQ | full network: 100k(B) pots, 18k, 5.6k, 15 nF, 3.3 nF, solved node by node |
| Pots | fader, master, sends, monitor: 10k audio taper; PAN 10k linear with 4.7k / 47k |
| Buses | 47k summing into 120k; master 180k / 47k; stereo inputs 75k; SUB IN 100k |
| Record select | direct = channel output; L/R = line out through 1.3k / 1.2k divider |
| Monitor | passive 10k switch mix, then x10 |

## EQ: schematic versus spec sheet
The spec sheet says "+/-10 dB at 100 Hz and 10 kHz". The component values in the
schematic give about **+/-13 dB at 100 Hz, +/-14 dB at 10 kHz** and up to 16 dB
at the extremes. The app follows the schematic. `make test` prints the curves.

## Modelled to the published figures (not component by component)
| Behaviour | Target (manual) | Model (`make test`) |
|---|---|---|
| Response, BDX off | +/-3 dB 40 Hz-10 kHz | +1.9 at 63 Hz, -1.2 at 10 kHz, -2.9 at 14 kHz |
| THD at reference level | 2 % max | 0.9 % off, 1.2 % with BDX |
| Blank tape noise, BDX off | 45 dB S/N or better | 48 dB |
| Wow and flutter | 0.2 % WRMS max | speed variation set below this; not measured with a WRMS weighting |
| Pitch control | +/-10 % | +/-10 % |
| Fast wind | 115 s for C-60 | the same |

Also modelled: record saturation with treble saturating first, head bump,
crosstalk, modulation noise, small dropouts and level drift, erase-head gap at
punch-out, mechanical counter from reel geometry, zero-return overshoot.

## Where it is an approximation
* **BDX:** Type II behaviour (2:1 / 1:2, RMS sensing, emphasis). The inside of
  the AN7367 chip is not documented in the schematic, so the time constants and
  emphasis corners are estimates.
* **Tape:** there is no physical hysteresis or bias simulation; the saturation
  curve and filters are tuned to the figures above.
* **Preamps:** gain, clipping and noise are modelled. They are clean op-amp
  stages (0.05 % THD); most of the 414's colour comes from the tape.
* **Potentiometer tapers:** the schematic gives the taper type, not its curve.
  A standard 15 %-at-centre audio taper is assumed.
* **Meters:** LED steps +6, +3, 0, -5, -10 with an assumed 300 ms release.

To get closer to a particular machine, record test tones and a sweep through a
real 414 and tune `src/tape.cpp` against them.
