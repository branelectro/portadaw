// Small DSP building blocks used by the circuit and tape models.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace ps {

constexpr double kPi = 3.14159265358979323846;

inline double dbToLin(double db) { return std::pow(10.0, db / 20.0); }
inline double linToDb(double v) { return 20.0 * std::log10(std::max(v, 1e-12)); }

// Op-amp output against its supply rails: linear up to 85 %, then a soft knee.
inline double softClip(double v, double lim) {
    const double knee = 0.85 * lim;
    const double a = std::fabs(v);
    if (a <= knee) return v;
    const double o = knee + (lim - knee) * std::tanh((a - knee) / (lim - knee));
    return v < 0 ? -o : o;
}

// The same knee with different limits for the positive and negative peaks, for an
// output stage that does not swing equally far both ways (see circuits.h).
inline double softClipAsym(double v, double limPos, double limNeg) {
    return v >= 0 ? softClip(v, limPos) : softClip(v, limNeg);
}

// Transposed direct form II biquad. Coefficients from the RBJ cookbook.
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    inline double process(double x) {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    void set(double B0, double B1, double B2, double A0, double A1, double A2) {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    void lowpass(double fs, double f, double q = 0.7071) {
        const double w = 2 * kPi * std::min(f, fs * 0.45) / fs, al = std::sin(w) / (2 * q), c = std::cos(w);
        set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass(double fs, double f, double q = 0.7071) {
        const double w = 2 * kPi * f / fs, al = std::sin(w) / (2 * q), c = std::cos(w);
        set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void peak(double fs, double f, double q, double gainDb) {
        const double A = std::pow(10.0, gainDb / 40), w = 2 * kPi * f / fs;
        const double al = std::sin(w) / (2 * q), c = std::cos(w);
        set(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    // First-order shelf H(s) = (1 + s/wz) / (1 + s/wp), bilinear with prewarping.
    void shelf1(double fs, double fz, double fp) {
        const double kz = std::tan(kPi * std::min(fz, fs * 0.45) / fs);
        const double kp = std::tan(kPi * std::min(fp, fs * 0.45) / fs);
        set((1 + 1 / kz), (1 - 1 / kz), 0, (1 + 1 / kp), (1 - 1 / kp), 0);
    }
    // Exact inverse (the filter must be minimum phase, which the shelves here are).
    Biquad inverse() const {
        Biquad r;
        r.b0 = 1 / b0; r.b1 = a1 / b0; r.b2 = a2 / b0; r.a1 = b1 / b0; r.a2 = b2 / b0;
        return r;
    }
};

struct Rng {
    uint32_t s = 0x9E3779B9u;
    explicit Rng(uint32_t seed = 0x9E3779B9u) : s(seed ? seed : 1) {}
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline double uni() { return next() * (1.0 / 4294967296.0); }          // 0..1
    inline double bi() { return uni() * 2.0 - 1.0; }                       // -1..1
    inline double gauss() { return (bi() + bi() + bi()); }                 // ~unit variance
};

// Linear-phase half-band FIR used for 2x up/down sampling.
struct HalfBand {
    static constexpr int N = 63;
    double h[N];
    double z[128] = {};
    int w = 0;

    HalfBand() {
        const int m = N / 2;
        double sum = 0;
        auto i0 = [](double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        const double beta = 8.0;
        for (int n = 0; n < N; ++n) {
            const int k = n - m;
            const double sinc = k == 0 ? 0.5 : std::sin(kPi * k / 2.0) / (kPi * k);
            const double r = double(k) / m;
            h[n] = sinc * i0(beta * std::sqrt(std::max(0.0, 1 - r * r))) / i0(beta);
            sum += h[n];
        }
        for (double& v : h) v /= sum;
    }
    inline void push(double x) { w = (w + 1) & 127; z[w] = x; }
    inline double out() const {
        double s = h[N / 2] * z[(w - N / 2) & 127];
        for (int n = 0; n < N; n += 2) s += h[n] * z[(w - n) & 127];   // odd offsets from centre
        return s;
    }
    void up(double x, double& a, double& b) { push(x * 2); a = out(); push(0); b = out(); }
    double down(double a, double b) { push(a); const double y = out(); push(b); return y; }
    static constexpr int delay() { return N / 2; }   // at the high rate
};

// Audio-taper ("A" curve) potentiometer: 15 % of resistance at half rotation.
inline double taperA(double x) {
    x = std::clamp(x, 0.0, 1.0);
    constexpr double b = 32.1;
    return (std::pow(b, x) - 1.0) / (b - 1.0);
}

inline double par(double a, double b) { return a * b / (a + b); }

// Voltage gain of a pot wired as a divider, wiper loaded by rl.
inline double loadedPot(double frac, double r, double rl) {
    const double lower = std::max(frac * r, 1e-6);
    const double l = par(lower, rl);
    return l / ((1.0 - frac) * r + l);
}

} // namespace ps
