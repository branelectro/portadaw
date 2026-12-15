// Analogue stages of the 414mkII, with component values taken from the factory
// service manual schematics (MIXER PCB and BALMIC PCB). Signals are in volts.
#pragma once
#include "dsp.h"

namespace ps {

constexpr double kRailSwing = 3.5;   // peak output of a 4565/2068 on the single 9 V rail

// NJM2068 output swing on the 414's 9 V supply (+9V and a +4.5V reference on the
// schematic, so about +/-4.5 V about mid-supply). Read from the "Maximum Output
// Voltage vs. Supply Voltage" graph (RL = 2k, 25 C) in the Nisshinbo NJM2068
// datasheet, Ver.20250218, at a supply of +/-4.5 V: +3.8 V and -3.0 V. The two
// peaks are not equal, so the preamp clips asymmetrically (even harmonics).
// The graph gives the limits, not the shape of the knee; that is still assumed
// (softClip in dsp.h). See docs/MODEL.md.
constexpr double kNjm2068SwingPos = 3.8;
constexpr double kNjm2068SwingNeg = 3.0;

// NJM4565 (EQ, bus, master and effects-bus amplifiers: U102, U151, U251, U152 on the
// parts list). Its datasheet (Nisshinbo, Ver.20250306) plots "Maximum Output Voltage
// Swing vs. Operating Voltage" only for RL = 400 ohm, a heavier load than any stage
// here sees. At +/-4.5 V that graph reads +3.2 V and -2.6 V. Correcting for the load
// with the output resistance implied by the datasheet at +/-15 V (about 80 to 100 ohm,
// from the VOM2 = 25 mA row and the swing-versus-load graph) gives about +3.9 V and
// -3.2 V for the light loads these stages drive. This is an ESTIMATE, not a reading;
// docs/MODEL.md has the working. The earlier, strictly read values were 3.2 / 2.6.
constexpr double kNjm4565SwingPos = 3.9;
constexpr double kNjm4565SwingNeg = 3.2;
inline double njm4565Clip(double v) { return softClipAsym(v, kNjm4565SwingPos, kNjm4565SwingNeg); }

// Non-inverting stage whose gain pot sits in the feedback loop:
//   MIC/LINE: NJM2068, Rf 220k, TRIM 10k (reverse log) + 68R, coupling cap 22u
//   GUITAR:   NJM062,  Rf 470k, TRIM 10k (reverse log) + 100R, coupling cap 10u
struct TrimStage {
    double rf = 220e3, rg = 68, c = 22e-6;
    double b0 = 1, b1 = 0, a1 = 0, x1 = 0, y1 = 0;
    double lastPos = -1, lastFs = 0;

    void configure(double Rf, double Rg, double C) { rf = Rf; rg = Rg; c = C; lastPos = -1; }

    // pos: 0 = LINE (slider down / knob left), 1 = MIC (slider up / knob right)
    void set(double pos, double fs) {
        if (pos == lastPos && fs == lastFs) return;
        lastPos = pos; lastFs = fs;
        const double lower = 10e3 * taperA(1.0 - pos);           // wiper -> ground end
        const double ra = std::max(10e3 - lower, 0.5);           // wiper -> output end
        const double gp = 1.0 / ra + 1.0 / (lower + rg);
        // H(s) = (gp + s c (gp rf + 1)) / (gp + s c (rf / ra + 1))
        const double n0 = gp, n1 = c * (gp * rf + 1), d0 = gp, d1 = c * (rf / ra + 1);
        const double k = 2 * fs;
        const double a0 = d0 + d1 * k;
        b0 = (n0 + n1 * k) / a0; b1 = (n0 - n1 * k) / a0; a1 = (d0 - d1 * k) / a0;
    }
    static double midbandGain(double pos, double Rf, double Rg) {
        const double lower = 10e3 * taperA(1.0 - pos);
        const double ra = std::max(10e3 - lower, 0.5);
        return 1.0 + par(Rf, ra) / (lower + Rg);
    }
    inline double process(double x) {
        const double y = b0 * x + b1 * x1 - a1 * y1;
        x1 = x; y1 = y;
        return y;
    }
};

// Balanced XLR front end (BALMIC PCB): 1.2k series per leg, 2.7k across, then an
// instrumentation pair (10k / 4.3k) and unity difference amp. 150 ohm mic source.
inline double xlrGain() { return (2.7e3 / (2.7e3 + 2 * 1.2e3 + 150)) * (1.0 + 2 * 10e3 / 4.3e3); }

// The two-band shelving EQ. This is the actual network around U102B:
//   LOW : 100k(B) between two 18k resistors, 15n across each half, wiper -> 5.6k -> summing node
//   HIGH: 100k(B) input-to-output, wiper -> 3n3 -> 5.6k -> summing node
// Solved by nodal analysis with trapezoidal capacitor models, so both knobs
// interact exactly as they do on the board. Output is non-inverted overall
// (the preceding unity inverter U102A is folded in).
class Equalizer {
public:
    void set(double hi, double lo, double fs) {
        if (hi == hi_ && lo == lo_ && fs == fs_) return;
        hi_ = hi; lo_ = lo; fs_ = fs;
        const double R = 100e3;
        const double ra = std::max((1.0 - lo) * R, 1.0), rb = std::max(lo * R, 1.0);   // low: in-side, out-side
        const double rc = std::max((1.0 - hi) * R, 1.0), rd = std::max(hi * R, 1.0);   // high
        const double gEnd = 1.0 / 18e3, g56 = 1.0 / 5.6e3;
        const double g8 = 2 * 15e-9 * fs, g9 = 2 * 15e-9 * fs, g10 = 2 * 3.3e-9 * fs;
        gc_[0] = g8; gc_[1] = g9; gc_[2] = g10;

        enum { A, B, W, H, M, O };
        double m[6][10] = {};                  // [matrix | rhs: vin, Ieq8, Ieq9, Ieq10]
        auto res = [&](int i, int j, double g) {       // j < 0: fixed node
            m[i][i] += g;
            if (j >= 0) { m[j][j] += g; m[i][j] -= g; m[j][i] -= g; }
        };
        // To the source (-vin because U102A inverts).
        m[A][A] += gEnd; m[A][6] += -gEnd;
        m[H][H] += 1.0 / rc; m[H][6] += -1.0 / rc;
        // Resistors touching the output: KCL is written at B and H only (O is driven by the op amp).
        m[B][B] += gEnd; m[B][O] -= gEnd;
        m[H][H] += 1.0 / rd; m[H][O] -= 1.0 / rd;
        res(A, W, 1.0 / ra);
        res(B, W, 1.0 / rb);
        res(W, -1, g56);
        res(M, -1, g56);
        // Capacitors: i(p->q) = g (vp - vq) - Ieq
        auto cap = [&](int p, int q, double g, int k) {
            res(p, q, g);
            m[p][7 + k] += 1.0; m[q][7 + k] -= 1.0;
        };
        cap(A, W, g8, 0);
        cap(W, B, g9, 1);
        cap(H, M, g10, 2);
        // Summing node: no current into the op amp -> W/5.6k + M/5.6k = 0
        m[O][W] = g56; m[O][M] = g56;

        // Gauss-Jordan with partial pivoting.
        for (int col = 0; col < 6; ++col) {
            int p = col;
            for (int r = col + 1; r < 6; ++r) if (std::fabs(m[r][col]) > std::fabs(m[p][col])) p = r;
            for (int k = 0; k < 10; ++k) std::swap(m[col][k], m[p][k]);
            const double inv = 1.0 / m[col][col];
            for (int k = 0; k < 10; ++k) m[col][k] *= inv;
            for (int r = 0; r < 6; ++r) {
                if (r == col) continue;
                const double f = m[r][col];
                if (f == 0) continue;
                for (int k = 0; k < 10; ++k) m[r][k] -= f * m[col][k];
            }
        }
        for (int k = 0; k < 4; ++k) {
            out_[k] = m[O][6 + k];                        // U102B output (both inversions included)
            cap_[0][k] = m[A][6 + k] - m[W][6 + k];
            cap_[1][k] = m[W][6 + k] - m[B][6 + k];
            cap_[2][k] = m[H][6 + k] - m[M][6 + k];
        }
    }

    inline double process(double vin) {
        const double s0 = s_[0], s1 = s_[1], s2 = s_[2];
        const double y = out_[0] * vin + out_[1] * s0 + out_[2] * s1 + out_[3] * s2;
        for (int c = 0; c < 3; ++c) {
            const double v = cap_[c][0] * vin + cap_[c][1] * s0 + cap_[c][2] * s1 + cap_[c][3] * s2;
            s_[c] = 2 * gc_[c] * v - s_[c];
        }
        return y;
    }
    void reset() { s_[0] = s_[1] = s_[2] = 0; }

private:
    double hi_ = -1, lo_ = -1, fs_ = 0;
    double out_[4] = {1, 0, 0, 0};
    double cap_[3][4] = {};
    double gc_[3] = {};
    double s_[3] = {};
};

// PAN: 4.7k into each leg, 10k(B) pot with grounded wiper, 47k into each bus.
inline void panGains(double pan, double& l, double& r) {
    const double rl = std::max(10e3 * (1.0 - pan), 1e-3), rr = std::max(10e3 * pan, 1e-3);
    const double nl = par(rl, 47e3), nr = par(rr, 47e3);
    l = nl / (4.7e3 + nl);
    r = nr / (4.7e3 + nr);
}

} // namespace ps
