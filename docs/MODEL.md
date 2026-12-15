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
* **Preamps:** gain and noise follow the schematic; the output clipping follows the
  NJM2068 datasheet (next section). Below the clip point they are clean (0.05 % THD
  spec); most of the 414's colour still comes from the tape.
* **Potentiometer tapers:** the schematic gives the taper type, not its curve.
  A standard 15 %-at-centre audio taper is assumed.
* **Meters:** LED steps +6, +3, 0, -5, -10 with an assumed 300 ms release.

To get closer to a particular machine, record test tones and a sweep through a
real 414 and tune `src/tape.cpp` against them.

## Preamp clipping: what is sourced and what is assumed
The MIC/LINE preamps are an NJM2068LD (U101, U301; parts list, service manual p. 19)
run from the "+9V" rail with a "+4.5V" reference (BALMIC schematic, p. 34), so about
+/-4.5 V about mid-supply. The 414 runs from a 12 V DC adaptor (service manual p. 4);
the 9 V rail is whatever its regulator delivers, which is not documented here.

Source: Nisshinbo NJM2068 datasheet, Ver.20250218 (typical characteristics, "Maximum
Output Voltage vs. Supply Voltage", Ta = 25 C), e.g.
<https://mm.digikey.com/Volume0/opasdata/d220001/medias/docus/7957/PdfFile_174588.pdf>.
The numbers below were read off the plotted curves (RL = 2k, to about 0.1 V) by
locating the axis grid and the curve pixels, so they are readings, not tabulated data:

| Supply | +VOM | -VOM |
|---|---|---|
| +/-4 V | +3.5 V | -2.7 V |
| **+/-4.5 V (the 414)** | **+3.8 V** | **-3.0 V** |
| +/-5 V | +4.3 V | -3.5 V |
| +/-15 V | +13.6 V | -13.3 V |

The +/-15 V row agrees with the datasheet's table (VOM +/-12 V min, +/-13.5 V typ,
RL >= 2k). The RL = 10k curve lies a little above the 2k one at high supply and on top
of it at low supply, so the 2k figures are used.

What the model does with it (`kNjm2068SwingPos`/`Neg` in `src/circuits.h`, used by the
MIC/LINE stage in `src/engine.cpp`): the positive peak clips at +3.8 V and the negative at
-3.0 V. The old symmetric limit was 3.5 V. Effects: clipping starts earlier on the
negative side (at about 18 mV into a full-gain MIC input, was about 21 mV), and in the
first few dB of overdrive the distortion is mostly even harmonic (about 1 % second
harmonic at 22 mV in, 4 % at 26 mV, where the old model gave none). Driven much harder
the wave approaches a square wave plus a DC offset, which has no even harmonics, so the
extra colour is in the onset of clipping. Tests: `make test`, "MIC/LINE preamp when pushed".

### The NJM4565 stages
The EQ (U102), the bus and master amplifiers (U151, U251) and the effects-bus pair (U152)
are NJM4565LD (parts list; U152A/B placed on the mixer schematic, p. 26, with the same
47k input resistors as the buses; that these are the effects buses is an inference). Source:
Nisshinbo NJM4565 datasheet, Ver.20250306, e.g.
<https://docs.rs-online.com/b20c/A700000015771646.pdf>. Its swing-versus-supply graph
("Maximum Output Voltage Swing vs. Operating Voltage") is plotted only for **RL = 400 ohm**,
read the same way as above:

| Supply | +VOM (RL 400 ohm) | -VOM (RL 400 ohm) |
|---|---|---|
| +/-4 V | +2.8 V | -2.3 V |
| **+/-4.5 V (the 414)** | **+3.2 V** | **-2.6 V** |
| +/-6 V | +4.5 V | -3.8 V |
| +/-15 V | +12.2 V | -11.2 V |

At +/-15 V the datasheet's table gives +/-14 V typ for RL >= 2k, so the 400 ohm load costs
about 2 V there; at +/-4.5 V the load current is much smaller, so the cost is smaller. The
figures are the datasheet's own, but for a load none of these stages sees; see "Is there a
lighter-load figure?" below for the correction that the code uses (`kNjm4565SwingPos`/`Neg`).
One cross-check: the manual's maximum output level, +5 dBV (2.52 V peak, p. 2), fits inside
both the 400 ohm reading (-2.6 V, with almost no room) and the corrected estimate (-3.2 V).
`make test` checks it.

Applied to: the channel EQ output, the bus summing amps, the master amps, the effects sends
and the monitor chain's copies of the same stages. Effect to expect: clipping on these
stages is asymmetric like the preamp's, and starts at about 3.9 V / 3.2 V. The manual's
maximum line level (2.52 V peak) is below the knee (about 2.7 V on the weaker side).

#### Is there a lighter-load figure? (checked, Dec 2026)
No. Both datasheet revisions (Ver.2011-12-12 and Ver.20250306) plot swing against supply
only for RL = 400 ohm. The other swing data are all at +/-15 V: the table (+/-14 V typ at
RL >= 2k, +/-11.5 V typ at 25 mA), the temperature graph (RL = 2k) and "Maximum Output
Voltage Swing vs. Load Resistance". From the last, read off the page: about 28 Vpp for
RL >= 10k, about 27 at 2k and about 23.4 at 400 ohm, which agrees with the supply graph's
+12.2 V / -11.2 V at +/-15 V. So at +/-15 V a 400 ohm load costs about 2.3 V per side and a 2k
load under 0.5 V. Both the table and the load graph imply an effective output resistance of
roughly 80 to 100 ohm. Applying that to the +/-4.5 V reading (8 mA into 400 ohm) gives a
light-load swing of roughly **+3.9 V / -3.2 V** (about +3.8 to +4.0 and -3.1 to -3.4). That is an
estimate built from two datasheet points, not a reading, so the code still uses the
400 ohm values. The NJM2068's sourced figures at +/-4.5 V (+3.8 V / -3.0 V, RL = 2k) are in
the same range, which makes the estimate plausible.

**Applied (Dec 2026, owner's choice):** the code uses +3.9 V / -3.2 V, clearly labelled as an
estimate. The strictly read 400 ohm values (+3.2 V / -2.6 V) shipped in v1.0.15; to go back,
set `kNjm4565SwingPos`/`Neg` in `src/circuits.h` to 3.2 and 2.6 and the test ranges with them.

Still assumed, not sourced:
* **The shape of the knee.** The graphs give the limits, not how the chips approach them.
  `softClip` keeps its earlier knee (linear to 85 % of the limit, then `tanh`).
* **The 4565 limits are an estimate** (400 ohm datasheet graph corrected to a light load, see above), good to roughly 0.1 to 0.2 V.
* **Stages not covered:** the record/playback amps (tape side), the guitar input and the
  LA6515 headphone and MON OUT drivers still use the old symmetric 3.5 V. The line and
  monitor outputs also pass through DTC314TS emitter followers (Q151 to Q154) that are not
  modelled.
* The exact regulated rail, supply tolerance, temperature, and slew or input overload
  effects.
* The XLR front end (NJM2068 U101 on the BALMIC board) is applied as a linear gain and is
  not clipped on its own.
