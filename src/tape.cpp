#include "tape.h"
#include <cstdio>
#include <cstdlib>
#include <new>
#ifndef PORTADAW_WEB
#include <sndfile.h>
#endif

namespace ps {

// ---- cassette --------------------------------------------------------------

void Tape::release() {
    if (!borrowed)
        for (auto& v : chunks)
            for (float* c : v) std::free(c);
    for (auto& v : chunks) v.clear();
    for (auto& v : changed) v.clear();
    borrowed = false;
    length = used = 0;
}

void Tape::create(int cassette) {
    release();
    type = (cassette == 46 || cassette == 90) ? cassette : 60;
    length = static_cast<long>(seconds(type) * kTapeRate);
    for (int t = 0; t < kTracks; ++t) {
        chunks[t].assign(chunkCount(), nullptr);
        changed[t].assign(chunkCount(), 0);
    }
    position = 0; counterZero = 0; protect = false; dirty = false; path.clear();
}

void Tape::borrow(const Tape& o) {
    release();
    type = o.type; length = o.length; used = o.used;
    for (int t = 0; t < kTracks; ++t) {
        chunks[t] = o.chunks[t];
        changed[t].assign(chunks[t].size(), 0);
    }
    borrowed = true;
}

#ifndef PORTADAW_WEB   // the browser build keeps tapes in browser storage instead
// A blank tape file is a 4-channel float WAV of the recorded part; the deck
// state rides along in the comment string.
bool Tape::load(const std::string& file, std::string& err) {
    SF_INFO info{};
    SNDFILE* f = sf_open(file.c_str(), SFM_READ, &info);
    if (!f) { err = sf_strerror(nullptr); return false; }
    int cassette = 60, prot = 0;
    double pos = 0, zero = 0;
    long usedSamples = info.frames;
    const char* c = sf_get_string(f, SF_STR_COMMENT);
    if (info.channels != kTracks || info.samplerate != static_cast<int>(kTapeRate) || !c ||
        std::sscanf(c, "p414 type=%d pos=%lf zero=%lf protect=%d used=%ld", &cassette, &pos, &zero, &prot, &usedSamples) < 4) {
        err = "Not a PORTADAW tape file";
        sf_close(f);
        return false;
    }
    create(cassette);
    std::vector<float> buf(4096 * kTracks);
    long at = 0;
    while (at < length) {
        const sf_count_t n = sf_readf_float(f, buf.data(), 4096);
        if (n <= 0) break;
        for (sf_count_t i = 0; i < n && at < length; ++i, ++at)
            for (int t = 0; t < kTracks; ++t) put(t, at, buf[i * kTracks + t]);
    }
    sf_close(f);
    used = std::clamp(usedSamples, 0L, at);
    position = std::clamp(pos, 0.0, double(length - 1));
    counterZero = zero;
    protect = prot != 0;
    path = file;
    return true;
}

bool Tape::save(const std::string& file, std::string& err) {
    SF_INFO info{};
    info.channels = kTracks;
    info.samplerate = static_cast<int>(kTapeRate);
    info.format = SF_FORMAT_RF64 | SF_FORMAT_FLOAT;
    const std::string tmp = file + ".tmp";
    SNDFILE* f = sf_open(tmp.c_str(), SFM_WRITE, &info);
    if (!f) { err = sf_strerror(nullptr); return false; }
    sf_command(f, SFC_RF64_AUTO_DOWNGRADE, nullptr, SF_TRUE);
    char meta[200];
    const long n = used;
    std::snprintf(meta, sizeof meta, "p414 type=%d pos=%.1f zero=%.6f protect=%d used=%ld", type, position, counterZero,
                  protect ? 1 : 0, n);
    sf_set_string(f, SF_STR_COMMENT, meta);
    std::vector<float> buf(4096 * kTracks);
    bool ok = true;
    for (long at = 0; at < n && ok;) {
        const long m = std::min<long>(4096, n - at);
        for (long i = 0; i < m; ++i)
            for (int t = 0; t < kTracks; ++t) buf[i * kTracks + t] = get(t, at + i);
        ok = sf_writef_float(f, buf.data(), m) == m;
        at += m;
    }
    if (sf_close(f) != 0) ok = false;
    if (!ok) { err = "Could not write the tape file (disk full?)"; std::remove(tmp.c_str()); return false; }
    if (std::rename(tmp.c_str(), file.c_str()) != 0) { err = "Could not replace " + file; return false; }
    path = file;
    dirty = false;
    return true;
}

#endif // PORTADAW_WEB

// ---- reel geometry ---------------------------------------------------------

static constexpr double kHub = 0.011, kThick = 17.5e-6, kSpeed = 0.095;

double Tape::turnsAt(double pos) const {
    const double metres = std::max(pos, 0.0) / kTapeRate * kSpeed;
    return (std::sqrt(kHub * kHub + metres * kThick / kPi) - kHub) / kThick;
}
double Tape::radiusTakeUp(double pos) const {
    return std::sqrt(kHub * kHub + std::max(pos, 0.0) / kTapeRate * kSpeed * kThick / kPi);
}
double Tape::radiusSupply(double pos) const {
    return std::sqrt(kHub * kHub + std::max(length - pos, 0.0) / kTapeRate * kSpeed * kThick / kPi);
}

// ---- dbx -------------------------------------------------------------------

static constexpr double kDbxTau = 0.035;        // RMS detector (about 125 dB/s release)
static constexpr double kDbxFloor = 1e-5;       // detector stops at -50 dB re tape ref (input -100)

void DbxEncoder::init(double fs) {
    emph.shelf1(fs, 408, 1600);
    w.init(fs);
    alpha = 1.0 - std::exp(-1.0 / (kDbxTau * fs));
    ms = kDbxFloor;
}

// y = emph(x) / rms(w(y)). The detector value is solved implicitly, so the
// loop stays stable on any transient and the decoder can reproduce it exactly.
double DbxEncoder::process(double x) {
    const double e = emph.process(x);
    double m = std::max(ms, kDbxFloor), yw = 0;
    for (int i = 0; i < 6; ++i) {
        DbxWeighting probe = w;
        yw = probe.process(e / std::sqrt(m));
        const double f = std::max((1 - alpha) * ms + alpha * yw * yw, kDbxFloor);
        m = std::sqrt(m * f);
    }
    const double y = e / std::sqrt(m);
    const double real = w.process(y);
    ms = std::max((1 - alpha) * ms + alpha * real * real, kDbxFloor);
    return y;
}

void DbxDecoder::init(double fs) {
    Biquad e;
    e.shelf1(fs, 408, 1600);
    deemph = e.inverse();
    w.init(fs);
    alpha = 1.0 - std::exp(-1.0 / (kDbxTau * fs));
    ms = kDbxFloor;
}

double DbxDecoder::process(double y) {
    const double yw = w.process(y);
    ms = std::max((1 - alpha) * ms + alpha * yw * yw, kDbxFloor);
    const double g = std::sqrt(ms);                           // the value the encoder divided by
    return deemph.process(y * g);
}

// ---- record / playback electronics ----------------------------------------

static constexpr double kSat = 0.27;      // about 1.2 % third harmonic at reference level
static constexpr double kBiasAsym = 0.02; // a trace of even harmonic

void RecordChannel::init(double fs) {
    enc.init(fs);
    pre.shelf1(fs, 3200, 8000);           // record pre-emphasis: treble saturates first
    de = pre.inverse();
    lp.lowpass(fs, 20000);
}

double RecordChannel::process(double x, bool dbx) {
    double v = dbx ? enc.process(x) : x;
    v = pre.process(v);
    const double off = std::tanh(kBiasAsym);
    v = (std::tanh(kSat * v + kBiasAsym) - off) / (kSat * (1 - off * off));
    v = de.process(v);
    return lp.process(v);
}

void PlaybackChannel::init(double fs, int track) {
    dec.init(fs);
    hp.highpass(fs, 28, 0.8);
    bump.peak(fs, 72, 1.1, 1.8);          // head bump at 3-3/4 ips
    lp.lowpass(fs, 18500, 0.65);          // gap and spacing losses
    hissHp.highpass(fs, 180, 0.6);
    hissShelf.shelf1(fs, 2500, 5200);
    xtalkLp.lowpass(fs, 2500, 0.6);
    rng = Rng(0x1234567u + 7919u * track);
    modK = 1 - std::exp(-2 * kPi * 900 / fs);
    // Calibrate the hiss: -50 dB (20 Hz - 20 kHz) below reference level.
    Biquad a = hissHp, b = hissShelf, c = lp;
    Rng r(99);
    double acc = 0;
    const int n = 20000;
    for (int i = 0; i < n; ++i) {
        const double v = c.process(b.process(a.process(r.gauss())));
        if (i > 2000) acc += v * v;
    }
    hissGain = dbToLin(-50) / std::sqrt(acc / (n - 2001));
}

// Called about 100 times a second.
void PlaybackChannel::flutterStep(double fs) {
    if (rng.uni() < 0.04) driftTarget = rng.bi() * 0.035;                  // about +/-0.3 dB
    if (dropLeft <= 0) {
        dropTarget = 0;
        if (rng.uni() < 0.0006) {                                          // a few a minute
            dropTarget = 0.08 + 0.17 * rng.uni();
            dropLeft = static_cast<long>(fs * (0.008 + 0.03 * rng.uni()));
        }
    }
}

double PlaybackChannel::process(double head, double neighbour, bool dbx) {
    drift += 0.00008 * (driftTarget - drift);
    dropout += 0.002 * (dropTarget - dropout);
    if (dropLeft > 0) --dropLeft;

    double v = head * (1.0 + drift - dropout);
    v = bump.process(hp.process(v));
    v = lp.process(v);
    // Crosstalk from the adjacent track: -55 dB broadband, more at low frequencies.
    v += neighbour * 0.0018 + xtalkLp.process(neighbour) * 0.0040;
    // Noise that rides on the signal, then steady hiss.
    modLp += modK * (rng.gauss() - modLp);
    v += head * modLp * 0.012;
    v += hissGain * hissShelf.process(hissHp.process(rng.gauss()));
    return dbx ? dec.process(v) : v;
}

} // namespace ps
