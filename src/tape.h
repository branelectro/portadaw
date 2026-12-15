// The cassette: 4 tracks of "magnetisation" plus the record / playback electronics,
// dbx Type II, and the imperfections of the tape and transport.
//
// Levels on tape are normalised so that 1.0 rms = reference level (the "0" LED,
// -10 dBV at TAPE OUT in the service manual).
#pragma once
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>
#include "dsp.h"

namespace ps {

constexpr double kTapeRate = 48000.0;   // samples per second of tape at 9.5 cm/s
constexpr int kTracks = 4;

// ---------------------------------------------------------------------------
struct Tape {
    int type = 60;                      // C-46, C-60 or C-90
    long length = 0;                    // samples per track
    // The tape is stored in chunks of kChunk samples per track, allocated the
    // first time something non-silent is written. A missing chunk is silence, so
    // a blank C-90 costs next to nothing (and fits in a browser tab).
    static constexpr int kChunkBits = 19;
    static constexpr long kChunk = 1L << kChunkBits;            // 10.9 s, 2 MB per track
    std::vector<float*> chunks[kTracks];
    std::vector<uint8_t> changed[kTracks];                      // chunk written since last clearChanged()
    bool borrowed = false;                                      // chunks belong to another Tape
    long used = 0;                      // end of the last recorded sample
    double position = 0;                // where the heads are, in samples
    double counterZero = 0;             // reel turns at counter "000"
    bool protect = false;               // record-protect tabs punched out
    bool dirty = false;
    std::string path;                   // file it lives in ("" = unsaved)

    ~Tape() { release(); }
    Tape() = default;
    Tape(const Tape&) = delete;
    Tape& operator=(const Tape&) = delete;

    // Sample access. Out-of-range reads give 0; out-of-range writes are dropped.
    float get(int t, long i) const {
        if (i < 0 || i >= length) return 0.f;
        const float* c = chunks[t][i >> kChunkBits];
        return c ? c[i & (kChunk - 1)] : 0.f;
    }
    // Writes a sample; allocates its chunk if needed (returns false if memory ran out).
    bool put(int t, long i, float v) {
        if (i < 0 || i >= length) return true;
        float*& c = chunks[t][i >> kChunkBits];
        if (!c) {
            if (v == 0.f) return true;
            c = static_cast<float*>(std::calloc(kChunk, sizeof(float)));
            if (!c) return false;
        }
        c[i & (kChunk - 1)] = v;
        changed[t][i >> kChunkBits] = 1;
        return true;
    }
    // Allocate the chunk holding sample i ahead of time, so recording does not
    // have to do it at the moment the tape crosses into it.
    void prepare(int t, long i) {
        if (i < 0 || i >= length) return;
        float*& c = chunks[t][i >> kChunkBits];
        if (!c) c = static_cast<float*>(std::calloc(kChunk, sizeof(float)));
    }
    long chunkCount() const { return (length + kChunk - 1) >> kChunkBits; }
    // Share another tape's chunks read-only (used by the mixdown render).
    void borrow(const Tape& o);
    // Band-limited read: 12-point windowed sinc at a fractional position.
    inline double read(int t, double pos) const;

    static double seconds(int cassette) { return cassette / 2.0 * 60.0 / 2.0; }  // one side at 2x speed
    void create(int cassette);
    void release();
    bool load(const std::string& file, std::string& err);
    bool save(const std::string& file, std::string& err);

    // Reel geometry, for the mechanical tape counter and the animation.
    double turnsAt(double pos) const;
    double radiusSupply(double pos) const;
    double radiusTakeUp(double pos) const;
};

// ---------------------------------------------------------------------------
// dbx Type II: 2:1 compression before the tape, 1:2 expansion after it, with
// RMS level sensing and pre/de-emphasis. The encoder senses its own output and
// the decoder senses the same signal coming back, so a perfect tape would be
// transparent; a real one "breathes" the way dbx does.
struct DbxWeighting {
    Biquad hp, lp, pre;
    void init(double fs) {
        hp.highpass(fs, 30); lp.lowpass(fs, 10000); pre.shelf1(fs, 2500, 10000);
    }
    double process(double x) { return pre.process(lp.process(hp.process(x))); }
};

struct DbxEncoder {
    Biquad emph;
    DbxWeighting w;
    double ms = 1.0, alpha = 0;
    void init(double fs);
    double process(double x);
};

struct DbxDecoder {
    Biquad deemph;
    DbxWeighting w;
    double ms = 1e-6, alpha = 0;
    void init(double fs);
    double process(double y);
};

// ---------------------------------------------------------------------------
struct RecordChannel {
    DbxEncoder enc;
    Biquad pre, de, lp;
    void init(double fs);
    double process(double x, bool dbx);
};

struct PlaybackChannel {
    DbxDecoder dec;
    Biquad hp, bump, lp;
    Biquad hissHp, hissShelf, xtalkLp;
    Rng rng{1};
    double modLp = 0, modK = 0;          // modulation (bias) noise
    double drift = 0, driftTarget = 0;   // slow head-contact level fluctuation
    double dropout = 0, dropTarget = 0;
    long dropLeft = 0;
    double hissGain = 0;
    void init(double fs, int track);
    // head: what the playback gap reads; neighbour: adjacent track flux.
    double process(double head, double neighbour, bool dbx);
    void flutterStep(double fs);
};

// ---------------------------------------------------------------------------
// Capstan / pinch roller / reel speed variation. Returns a speed multiplier.
struct WowFlutter {
    double ph[4] = {0.0, 0.3, 0.55, 0.8};
    double n1 = 0, n2 = 0;
    Rng rng{77};
    double next(double fs) {
        static const double f[4] = {0.62, 2.9, 9.6, 15.1};                 // Hz
        static const double a[4] = {0.00085, 0.00055, 0.00035, 0.00040};   // peak speed error
        double d = 0;
        for (int i = 0; i < 4; ++i) {
            ph[i] += f[i] / fs;
            if (ph[i] >= 1) ph[i] -= 1;
            d += a[i] * std::sin(2 * kPi * ph[i]);
        }
        const double k = 2 * kPi * 30.0 / fs;                              // scrape flutter
        n1 += k * (rng.gauss() - n1);
        n2 += k * (n1 - n2);
        return 1.0 + d + 0.0060 * n2 * std::sqrt(fs / 96000.0);
    }
};

// Band-limited read from a track: 12-point windowed sinc, so the treble does not
// wobble with the fractional head position.
struct SincTable {
    static constexpr int TAPS = 12, PHASES = 512;
    float h[PHASES + 1][TAPS];
    SincTable() {
        for (int p = 0; p <= PHASES; ++p) {
            double sum = 0;
            for (int k = 0; k < TAPS; ++k) {
                const double x = (k - (TAPS / 2 - 1)) - double(p) / PHASES;
                const double sinc = std::fabs(x) < 1e-9 ? 1.0 : std::sin(kPi * x) / (kPi * x);
                const double w = 0.42 + 0.5 * std::cos(kPi * x / (TAPS / 2)) + 0.08 * std::cos(2 * kPi * x / (TAPS / 2));
                h[p][k] = float(sinc * w);
                sum += sinc * w;
            }
            for (int k = 0; k < TAPS; ++k) h[p][k] = float(h[p][k] / sum);
        }
    }
};

inline double Tape::read(int t, double pos) const {
    static const SincTable table;
    const long i = static_cast<long>(std::floor(pos));
    constexpr int half = SincTable::TAPS / 2;
    if (i < half - 1 || i + half >= length) return get(t, i);
    const double ph = (pos - i) * SincTable::PHASES;
    const int p = static_cast<int>(ph);
    const double f = ph - p;
    const long first = i - (half - 1);
    const float* c = chunks[t][first >> kChunkBits];
    const long off = first & (kChunk - 1);
    float tmp[SincTable::TAPS];
    const float* src;
    if (c && off + SincTable::TAPS <= kChunk) {
        src = c + off;                                   // all inside one chunk
    } else {
        if (!c && !chunks[t][(first + SincTable::TAPS - 1) >> kChunkBits]) return 0.0;   // silence on both sides
        for (int k = 0; k < SincTable::TAPS; ++k) tmp[k] = get(t, first + k);
        src = tmp;
    }
    double a = 0, b = 0;
    for (int k = 0; k < SincTable::TAPS; ++k) {
        a += table.h[p][k] * src[k];
        b += table.h[p + 1][k] * src[k];
    }
    return a + (b - a) * f;
}

} // namespace ps
