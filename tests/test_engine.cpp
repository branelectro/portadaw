// Bench tests: drive the engine like a service technician would and compare
// against the figures in the owner's and service manuals.
#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>
#include "../src/engine.h"
#include "../src/export.h"

using namespace ps;

static int failures = 0;
static void check(const char* what, double value, double lo, double hi) {
    const bool ok = value >= lo && value <= hi;
    std::printf("  [%s] %-52s %9.2f   (want %g .. %g)\n", ok ? "ok" : "FAIL", what, value, lo, hi);
    if (!ok) ++failures;
}

constexpr int FS = 48000;

struct Bench {
    Controls ctl;
    Tape tape;
    std::unique_ptr<Engine> e;
    std::vector<float> in[NUM_IN], out[NUM_OUT];
    long phase = 0;
    Bench() {
        tape.create(46);
        e = std::make_unique<Engine>(ctl);
        e->prepare(FS);
        e->setTape(&tape);
        for (auto& v : in) v.assign(256, 0);
        for (auto& v : out) v.assign(256, 0);
    }
    // Run for `seconds`, feeding a sine of `dbv` volts rms at the given jack.
    // Returns the rms (dBV) of output `o` over the final 60 %.
    double run(double seconds, int jack = -1, double freq = 1000, double dbv = -200, int o = OUT_LINE_L,
               std::vector<float>* rec = nullptr) {
        const float* ip[NUM_IN];
        float* op[NUM_OUT];
        for (int i = 0; i < NUM_IN; ++i) ip[i] = in[i].data();
        for (int i = 0; i < NUM_OUT; ++i) op[i] = out[i].data();
        for (int i = 0; i < NUM_IN; ++i) e->patched[i] = i == jack;
        if (jack >= 0) e->inputGain[jack] = 1.0f;       // digital units are volts here
        const long blocks = long(seconds * FS / 256);
        double acc = 0; long n = 0;
        for (long b = 0; b < blocks; ++b) {
            if (jack >= 0)
                for (int i = 0; i < 256; ++i)
                    in[jack][i] = float(dbToLin(dbv) * std::sqrt(2.0) * std::sin(2 * kPi * freq * double(phase + i) / FS));
            phase += 256;
            e->process(ip, op, 256);
            if (b > blocks * 2 / 5)
                for (int i = 0; i < 256; ++i) {
                    const double v = out[o][i] * kVoltsPerFullScale;
                    acc += v * v; ++n;
                    if (rec) rec->push_back(float(v));
                }
        }
        return linToDb(std::sqrt(acc / std::max(n, 1L)));
    }
    void press(Command c) { e->send(c); }
    void set(int ch, int c, double v) { ctl.set(chCtl(ch, c), float(v)); }
    void rewind() { press(CMD_STOP); run(0.05); tape.position = 0; }
};

// Level of one frequency in a buffer (dBV rms).
static double tone(const std::vector<float>& x, double f) {
    double re = 0, im = 0, wsum = 0;
    const size_t n = x.size();
    for (size_t i = 0; i < n; ++i) {
        const double w = 0.5 - 0.5 * std::cos(2 * kPi * i / (n - 1));
        re += w * x[i] * std::cos(2 * kPi * f * i / FS);
        im += w * x[i] * std::sin(2 * kPi * f * i / FS);
        wsum += w;
    }
    return linToDb(std::sqrt(2.0) * std::sqrt(re * re + im * im) / wsum);
}

static double eqGain(double hi, double lo, double f) {
    Equalizer eq;
    eq.set(hi, lo, 96000);
    double acc = 0, ref = 0;
    for (int i = 0; i < 96000; ++i) {
        const double x = std::sin(2 * kPi * f * i / 96000.0);
        const double y = eq.process(x);
        if (i > 48000) { acc += y * y; ref += x * x; }
    }
    return 10 * std::log10(acc / ref);
}

int main() {
    std::printf("EQ network (R110-R115, C108-C110)\n");
    for (double f : {50.0, 100.0, 200.0, 1000.0, 10000.0, 16000.0})
        std::printf("    %6.0f Hz: low max %+6.1f  low min %+6.1f | high max %+6.1f  high min %+6.1f | flat %+5.2f dB\n", f,
                    eqGain(.5, 1, f), eqGain(.5, 0, f), eqGain(1, .5, f), eqGain(0, .5, f), eqGain(.5, .5, f));
    check("flat at 1 kHz with both knobs centred", eqGain(.5, .5, 1000), -0.05, 0.05);
    // The spec sheet rounds to "+/-10 dB"; the schematic values give more, and
    // the model follows the schematic.
    check("LOW full boost at 100 Hz", eqGain(.5, 1, 100), 8, 15);
    check("LOW full cut at 100 Hz", eqGain(.5, 0, 100), -15, -8);
    check("HIGH full boost at 10 kHz", eqGain(1, .5, 10000), 7, 15);
    check("HIGH full cut at 10 kHz", eqGain(0, .5, 10000), -15, -7);

    std::printf("Preamp and gain staging (level diagram)\n");
    check("MIC trim range, dB", linToDb(TrimStage::midbandGain(1, 220e3, 68) / TrimStage::midbandGain(0, 220e3, 68)), 40, 45);
    check("GUITAR trim range, dB", linToDb(TrimStage::midbandGain(1, 470e3, 100) / TrimStage::midbandGain(0, 470e3, 100)), 38, 42);
    {
        Bench b;
        b.set(0, FADER, 0.75); b.set(0, PAN, 0.0); b.ctl.set(MASTER, 0.75f);
        const double line = b.run(0.6, IN_ML1, 1000, -10);
        check("LINE -10 dBV, trim down, faders 7.5 -> LINE OUT dBV", line, -13, -8);
        b.set(0, TRIM, 1.0);
        const double mic = b.run(0.6, IN_ML1, 1000, -50);
        check("MIC -50 dBV, trim up, same faders -> LINE OUT dBV", mic, -12, -5);
        const double x = b.run(0.6, IN_XLR_L, 1000, -60);
        check("XLR -60 dBV matches the 1/4\" MIC level, dB diff", x - mic, -2, 2);
        b.set(0, TRIM, 0.0);
        const double hard = b.run(0.6, IN_ML1, 1000, -10, OUT_LINE_R);
        check("pan hard left: right side is silent, dBV", hard, -200, -75);
    }

    std::printf("MIC/LINE preamp when pushed (NJM2068 output swing, datasheet graph)\n");
    {
        // The same primitives the engine uses for the preamp output: the TRIM stage, then the asymmetric clip.
        const double fs = 96000, f = 1000; const int N = 96000;
        auto run = [&](double inVolts, double& peakPos, double& peakNeg, double& thd, double& evenShare) {
            TrimStage t; t.configure(220e3, 68, 22e-6); t.set(1.0, fs);
            std::vector<double> y(N);
            for (int i = 0; i < N; ++i)
                y[i] = softClipAsym(t.process(inVolts * std::sin(2 * kPi * f * i / fs)), kNjm2068SwingPos, kNjm2068SwingNeg);
            auto mag = [&](int h) { double re = 0, im = 0; for (int i = N / 2; i < N; ++i) { const double ph = 2 * kPi * f * h * i / fs; re += y[i] * std::cos(ph); im += y[i] * std::sin(ph); } return std::hypot(re, im) * 2 / (N / 2); };
            peakPos = 0; peakNeg = 0; for (int i = N / 2; i < N; ++i) { peakPos = std::max(peakPos, y[i]); peakNeg = std::max(peakNeg, -y[i]); }
            double all = 0, even = 0; for (int h = 2; h <= 9; ++h) { const double m = mag(h); all += m * m; if (h % 2 == 0) even += m * m; }
            thd = 100 * std::sqrt(all) / mag(1); evenShare = all > 0 ? even / all : 0;
        };
        double pp, pn, thd, ev;
        check("swing limit, positive peak, V (datasheet graph, +/-4.5 V supply)", kNjm2068SwingPos, 3.6, 4.0);
        check("swing limit, negative peak, V (datasheet graph, +/-4.5 V supply)", kNjm2068SwingNeg, 2.8, 3.2);
        run(dbToLin(-45) * std::sqrt(2.0), pp, pn, thd, ev);     // service manual THD point: 15 dB over nominal MIC level, trim up
        check("MIC at the spec distortion point (-45 dBV in, trim up): preamp THD, % (spec 0.05)", thd, 0, 0.05);
        run(0.1, pp, pn, thd, ev);                               // 100 mV into a full-gain preamp: well past the rails
        check("pushed hard: positive peak reaches the +VOM limit, V", pp, 3.6, 3.85);
        check("pushed hard: negative peak reaches the -VOM limit, V", pn, 2.85, 3.05);
        check("pushed hard: the two peaks differ (asymmetric clipping), V", pp - pn, 0.5, 1.1);
        check("pushed hard: it is distorting, THD %", thd, 10, 60);
        // Just past the onset of clipping only one side is flattened, which makes even harmonics.
        // (Driven much harder the wave becomes a two-level square wave plus a DC offset, which has none.)
        run(0.026, pp, pn, thd, ev);
        check("just clipping (26 mV in): distortion, %", thd, 3, 12);
        check("just clipping: even harmonics are most of the distortion, share of power", ev, 0.4, 1.0);
    }

    std::printf("EQ, bus and master stages when pushed (NJM4565 output swing, datasheet graph)\n");
    {
        check("swing limit, positive peak, V (datasheet graph at 400 ohm, corrected to a light load)", kNjm4565SwingPos, 3.7, 4.1);
        check("swing limit, negative peak, V (datasheet graph at 400 ohm, corrected to a light load)", kNjm4565SwingNeg, 3.0, 3.4);
        // Service manual: maximum output level +5 dBV (1.8 V rms). It has to fit inside the swing of the stage that delivers it;
        // the load-corrected estimate gives it room to spare, the 400 ohm reading (2.6 V) had almost none.
        const double specPeak = dbToLin(5) * std::sqrt(2.0);
        check("manual's maximum line level (+5 dBV) fits inside the weaker swing, headroom V", kNjm4565SwingNeg - specPeak, 0, 1.0);
        check("nominal level (-10 dBV) passes untouched, V error", njm4565Clip(dbToLin(-10) * std::sqrt(2.0)) - dbToLin(-10) * std::sqrt(2.0), 0, 0);
        double pp = 0, pn = 0;
        for (int i = 0; i < 4800; ++i) { const double y = njm4565Clip(6.0 * std::sin(2 * kPi * i / 4800.0)); pp = std::max(pp, y); pn = std::max(pn, -y); }
        check("driven hard: positive peak, V", pp, 3.7, 3.95);
        check("driven hard: negative peak, V", pn, 3.0, 3.25);
    }

    std::printf("Tape (service manual 3-3)\n");
    auto record = [](Bench& b, double f, double dbv, double secs) {
        b.rewind();
        b.set(0, REC_FN, REC_DIRECT);
        b.press(CMD_RECORD_PLAY);
        b.run(secs, IN_ML1, f, dbv);
        b.press(CMD_STOP);
        b.run(0.05);
        b.set(0, REC_FN, REC_SAFE);
    };
    auto playback = [](Bench& b, double secs, std::vector<float>& cap) {
        b.rewind();
        b.press(CMD_PLAY);
        b.run(secs, -1, 0, -200, OUT_SYNC, &cap);
        b.press(CMD_STOP);
    };
    // Listen to track 1 on TAPE CUE OUT.
    auto playTrack1 = [](Bench& b, double secs, std::vector<float>& cap) {
        b.rewind();
        b.ctl.set(E2_SELECT, 1);
        b.set(0, EFF2, 1.0);
        b.press(CMD_PLAY);
        b.run(secs, -1, 0, -200, OUT_FX2, &cap);
        b.press(CMD_STOP);
        b.ctl.set(E2_SELECT, 0);
    };
    auto response = [&](int dbx, double f, double recDbv) {
        Bench b;
        b.ctl.set(DBX_SW, float(dbx));
        b.set(0, FADER, 0.75);
        record(b, f, recDbv, 3.0);
        std::vector<float> cap;
        playTrack1(b, 2.6, cap);
        double p = 0;
        for (float v : cap) p += double(v) * v;
        return linToDb(std::sqrt(p / cap.size()));
    };
    // -10 dBV at MIC/LINE with trim down and fader 7.5 is the "0" record level.
    {
        const double ref = response(DBX_OFF, 1000, -30);
        for (double f : {63.0, 125.0, 6300.0, 10000.0, 14000.0}) {
            char name[64];
            std::snprintf(name, sizeof name, "dbx off, %g Hz re 1 kHz at -20 VU", f);
            check(name, response(DBX_OFF, f, -30) - ref, f > 12000 ? -8 : -4, 4);
        }
        const double refN = response(DBX_ON, 1000, -30);
        const struct { double f, lo, hi; } in[] = {{63, -6, 6}, {125, -4, 5}, {6300, -4, 4}, {10000, -4, 4}, {14000, -7, 6}};
        for (auto& k : in) {
            char name[64];
            std::snprintf(name, sizeof name, "dbx on, %g Hz re 1 kHz", k.f);
            check(name, response(DBX_ON, k.f, -30) - refN, k.lo, k.hi);
        }
    }
    for (int dbx : {DBX_OFF, DBX_ON}) {
        Bench b;
        b.ctl.set(DBX_SW, float(dbx));
        b.set(0, FADER, 0.75);
        record(b, 1000, -10, 3.0);
        std::vector<float> cap;
        playTrack1(b, 2.8, cap);
        // Wow and flutter smear the tone, so sum the energy around each harmonic.
        auto band = [&](double f) {
            double p = 0;
            for (double d = -12; d <= 12; d += 1.0) p += std::pow(10, tone(cap, f + d) / 10);
            return 10 * std::log10(p / 1.5);
        };
        const double f1 = band(1000), h3 = band(3000), h2 = band(2000);
        const double thd = 100 * std::sqrt(std::pow(10, (h3 - f1) / 10) + std::pow(10, (h2 - f1) / 10));
        std::printf("    dbx %s: fundamental %.1f dBV at TAPE CUE OUT\n", dbx == DBX_ON ? "on " : "off", f1);
        check(dbx == DBX_ON ? "THD at reference level, dbx on, %" : "THD at reference level, dbx off, %", thd, 0.05, 2.0);
    }
    {
        double noise[2];
        int k = 0;
        for (int dbx : {DBX_OFF, DBX_ON}) {
            Bench b;
            b.ctl.set(DBX_SW, float(dbx));
            std::vector<float> cap;
            playback(b, 2.0, cap);            // blank tape, track 4 on SYNC OUT
            double p = 0;
            for (float v : cap) p += double(v) * v;
            noise[k++] = linToDb(std::sqrt(p / cap.size())) - (-10);
        }
        check("blank tape noise, dbx off, dB re reference", noise[0], -55, -45);
        check("blank tape noise, dbx on, dB re reference", noise[1], -110, -75);
    }

    std::printf("Recorder behaviour\n");
    {
        Bench b;
        b.ctl.set(DBX_SW, DBX_ON);
        b.set(0, FADER, 0.75);
        record(b, 440, -10, 3.0);
        check("tape used after a 3 s take, s", b.tape.used / kTapeRate, 2.7, 3.2);
        // Bounce track 1 -> track 4 through the stereo bus.
        b.rewind();
        b.set(0, INPUT_SEL, INPUT_TAPE); b.set(0, PAN, 1.0); b.ctl.set(MASTER, 0.75f);
        b.set(3, REC_FN, REC_BUS);
        b.press(CMD_RECORD_PLAY);
        b.run(3.0);
        b.press(CMD_STOP);
        b.run(0.05);
        b.set(3, REC_FN, REC_SAFE);
        auto rms = [&](int t) {
            double p = 0;
            const long a = long(1.0 * kTapeRate), z = long(2.5 * kTapeRate);
            for (long i = a; i < z; ++i) p += double(b.tape.get(t, i)) * b.tape.get(t, i);
            return linToDb(std::sqrt(p / (z - a)));
        };
        check("bounce 1 -> 4 at nominal settings: level change, dB", rms(3) - rms(0), -3, 3);
        check("untouched track 2 stays blank, dB", rms(1), -300, -100);

        // Protect tabs.
        b.tape.protect = true;
        const float before = b.tape.get(0, 48000);
        record(b, 1000, -10, 2.0);
        check("record-protected tape is not altered", b.tape.get(0, 48000) - before, 0, 0);
        b.tape.protect = false;

        // Zero return.
        b.rewind();
        b.press(CMD_PLAY); b.run(2.0); b.press(CMD_COUNTER_RESET); b.run(3.0); b.press(CMD_STOP);
        const double zeroAt = b.tape.position;
        b.ctl.set(ZERO_RETURN, 1); b.press(CMD_REW); b.run(3.0);
        check("zero return stops at 000 (error, s)", (b.tape.position - zeroAt + 3.0 * kTapeRate) / kTapeRate, -0.7, 0.3);
        check("...and the transport has stopped", b.e->status.transport.load(), T_STOP, T_STOP);

        const StereoMix mix = renderMixdown(b.ctl, b.tape, FS);
        check("mixdown render length, s", mix.data.size() / 2.0 / FS, 3.0, 8.0);
        std::string err;
        check("write FLAC mixdown", writeStereo("/tmp/p414_test.flac", mix, EXPORT_FLAC24, false, err), 1, 1);
        check("save tape", b.tape.save("/tmp/p414_test.p414", err), 1, 1);
        Tape t2;
        check("load tape", t2.load("/tmp/p414_test.p414", err), 1, 1);
        check("loaded tape matches", t2.used - b.tape.used + std::fabs(t2.get(0, 60000) - b.tape.get(0, 60000)), 0, 0);
        std::remove("/tmp/p414_test.p414");
        std::remove("/tmp/p414_test.flac");
    }
    std::printf("Four at once, pitch, punch-in\n");
    {
        Bench b;
        b.ctl.set(DBX_SW, DBX_ON);
        const double freqs[4] = {300, 700, 1100, 1900};
        for (int t = 0; t < 4; ++t) {
            b.set(t, FADER, 0.75); b.set(t, REC_FN, REC_DIRECT);
            b.e->patched[IN_ML1 + t] = true; b.e->inputGain[IN_ML1 + t] = 1.0f;
        }
        b.press(CMD_RECORD_PLAY);
        std::vector<float> sink(256);
        long n = 0;
        auto feed = [&](double secs, bool all) {
            const float* ip[NUM_IN] = {};
            float* op[NUM_OUT] = {};
            for (int t = 0; t < (all ? NUM_IN : 4); ++t) ip[t] = b.in[t].data();
            for (int o = 0; o < NUM_OUT; ++o) op[o] = b.out[o].data();
            for (long k = 0; k < long(secs * FS / 256); ++k) {
                for (int t = 0; t < 4; ++t)
                    for (int i = 0; i < 256; ++i)
                        b.in[t][i] = float(dbToLin(-10) * std::sqrt(2.0) * std::sin(2 * kPi * freqs[t] * (n + i) / FS));
                n += 256;
                b.e->process(ip, op, 256);
            }
        };
        feed(3.0, false);
        b.press(CMD_STOP); b.run(0.05);
        auto trackTone = [&](int t, double f) {
            std::vector<float> v(48000);
            for (int i = 0; i < 48000; ++i) v[i] = b.tape.get(t, 48000 + i);
            double p = 0;
            for (double d = -8; d <= 8; d += 1.0) p += std::pow(10, tone(v, f + d) / 10);
            return 10 * std::log10(p);
        };
        double worst = 100;
        for (int t = 0; t < 4; ++t)
            for (int o = 0; o < 4; ++o)
                if (o != t) worst = std::min(worst, trackTone(t, freqs[t]) - trackTone(t, freqs[o]));
        check("4 tracks recorded at once, worst separation, dB", worst, 40, 300);

        // CPU load: everything patched and recording.
        for (int i = 0; i < NUM_IN; ++i) b.e->patched[i] = true;
        b.rewind();
        b.press(CMD_RECORD_PLAY);
        const auto t0 = std::chrono::steady_clock::now();
        feed(10.0, true);
        const double used = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        check("CPU load recording 4 tracks, % of real time", used * 10.0, 0, 50);
        b.press(CMD_STOP); b.run(0.05);
    }
    {
        Bench b;
        b.ctl.set(DBX_SW, DBX_OFF);
        b.set(0, FADER, 0.75);
        record(b, 1000, -10, 4.0);
        b.ctl.set(PITCH, 1.0f);
        std::vector<float> cap;
        playTrack1(b, 3.0, cap);
        double best = 0, at = -300;
        for (double f = 960; f <= 1140; f += 2) { const double l = tone(cap, f); if (l > at) { at = l; best = f; } }
        check("PITCH fully right: 1 kHz plays back at, Hz", best, 1090, 1110);
        b.ctl.set(PITCH, 0.5f);

        // Punch in over the middle of the take with silence, then check both sides.
        auto level = [&](double from, double to) {
            double p = 0;
            const long a = long(from * kTapeRate), z = long(to * kTapeRate);
            for (long i = a; i < z; ++i) p += double(b.tape.get(0, i)) * b.tape.get(0, i);
            return linToDb(std::sqrt(p / (z - a)));
        };
        b.rewind();
        b.press(CMD_PLAY); b.run(1.0);
        b.set(0, REC_FN, REC_DIRECT);
        b.press(CMD_PUNCH); b.run(1.0);
        const double out = b.tape.position / kTapeRate;   // where the heads are at punch-out
        b.press(CMD_PUNCH_TOGGLE); b.run(0.5);
        b.press(CMD_STOP); b.run(0.05);
        check("punch-in: audio before the punch is kept, dB", level(0.3, 0.9), -4, 4);
        check("punch-in: punched section is replaced, dB", level(1.3, 1.9), -200, -25);
        check("punch-out: erase-head gap after the punch, dB", level(out + 0.02, out + 0.10), -200, -40);
        check("punch-out: audio after the gap is kept, dB", level(2.3, 2.8), -4, 4);
    }
    std::printf("Direct monitoring (live inputs muted in the monitor mix)\n");
    {
        Bench b;
        b.set(0, FADER, 0.8); b.ctl.set(MASTER, 0.8f); b.ctl.set(MONITOR_LEVEL, 0.8f); b.set(0, PAN, 0.0);
        const double liveOn = b.run(1.0, IN_ML1, 1000, -50, OUT_PHONES_L);
        const double lineOn = b.run(1.0, IN_ML1, 1000, -50, OUT_LINE_L);
        b.e->muteLiveMonitor = true;
        const double phonesMuted = b.run(1.0, IN_ML1, 1000, -50, OUT_PHONES_L);
        const double monMuted = b.run(1.0, IN_ML1, 1000, -50, OUT_MON_L);
        const double lineMuted = b.run(1.0, IN_ML1, 1000, -50, OUT_LINE_L);
        check("normally the live input is heard in PHONES, dBV", liveOn, -45, -20);
        check("muted: PHONES carry no live input, dBV", phonesMuted, -300, -120);
        check("muted: MON OUT carries no live input, dBV", monMuted, -300, -120);
        check("muted: LINE OUT still carries it (level change, dB)", lineMuted - lineOn, -0.3, 0.3);
        // a take on track 1 still records, and the tape is still heard
        b.e->muteLiveMonitor = false;
        b.rewind();
        b.set(0, REC_FN, REC_DIRECT); b.e->muteLiveMonitor = true;
        b.press(CMD_RECORD_PLAY); b.press(CMD_PLAY);
        b.run(2.0, IN_ML1, 1000, -50, OUT_PHONES_L);
        b.press(CMD_STOP); b.run(0.05);
        b.set(0, REC_FN, REC_SAFE); b.set(0, INPUT_SEL, INPUT_TAPE);
        b.tape.position = 0; b.press(CMD_PLAY);
        const double tapeHeard = b.run(1.0, -1, 1000, -200, OUT_PHONES_L);
        check("muted: the recording was still made and the tape is heard, dBV", tapeHeard, -50, -15);
    }
    std::printf("Chunked tape store\n");
    {
        Tape t;
        t.create(90);
        auto resident = [&] { long n = 0; for (auto& v : t.chunks) for (float* c : v) n += c != nullptr; return n; };
        check("blank C-90 holds no memory, chunks", resident(), 0, 0);
        check("unwritten tape reads as silence", t.get(2, 1000000) + t.read(2, 1000000.3), 0, 0);
        // a ramp written across a chunk boundary reads back like a contiguous tape
        const long edge = Tape::kChunk;
        for (long i = edge - 40; i < edge + 40; ++i) t.put(1, i, float(std::sin(i * 0.05)));
        check("only the touched chunks exist, chunks", resident(), 2, 2);
        double worst = 0;
        for (long i = edge - 30; i < edge + 30; ++i) {
            double want = 0;            // same 12-point read done sample by sample
            for (double f : {0.0, 0.37}) {
                const double v = t.read(1, i + f);
                const double ref = std::sin((i + f) * 0.05);
                worst = std::max(worst, std::fabs(v - ref));
                (void)want;
            }
        }
        check("sinc read across a chunk boundary, error", worst, 0, 0.003);
        t.put(3, 5, 0.f);
        check("writing silence to a blank chunk allocates nothing, chunks", resident(), 2, 2);
        Tape v;
        v.borrow(t);
        check("borrowed view sees the same samples", v.get(1, edge + 3) - t.get(1, edge + 3), 0, 0);
        v.release();
        check("releasing a borrowed view leaves the tape intact", t.get(1, edge + 3) == 0.f ? 1 : 0, 0, 0);
    }
    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "All checks passed", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
