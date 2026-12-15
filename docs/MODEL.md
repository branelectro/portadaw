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

Still assumed, not sourced:
* **The shape of the knee.** The graph gives the limits, not how an NJM2068 approaches
  them. `softClip` keeps its earlier knee (linear to 85 % of the limit, then `tanh`).
* **Every other stage still uses the old symmetric 3.5 V.** The EQ, buses, master,
  monitor and effect sends are NJM4565LD (parts list), the headphone amp is an LA6515,
  and the guitar input is a different stage. Their datasheets have not been pulled, so
  they are not changed. The 4565 stages are the obvious next step.
* The exact regulated rail, supply tolerance, temperature, and slew or input overload
  effects.
* The XLR front end (NJM2068 U101 on the BALMIC board) is applied as a linear gain and is
  not clipped on its own.

