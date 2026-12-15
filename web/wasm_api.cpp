// Flat C interface to the engine, for the browser (WebAssembly) build and for a
// native parity test. Everything the AudioWorklet needs goes through here.
#include <cstdlib>
#include <memory>
#include <cmath>
#include "../src/engine.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define API extern "C"
#endif

using namespace ps;

namespace {
constexpr int kMaxFrames = 1024;
Controls g_ctl;
Tape g_tape;
std::unique_ptr<Engine> g_engine;
float g_in[NUM_IN][kMaxFrames];
float g_out[NUM_OUT][kMaxFrames];
float g_status[16];
double g_state[6];
} // namespace

#ifndef __EMSCRIPTEN__
// For the native parity test only.
ps::Tape& pd_tape_ref() { return g_tape; }
ps::Controls& pd_ctl_ref() { return g_ctl; }
#endif

// Starts (or restarts) the machine with a blank C-46, C-60 or C-90.
API int pd_init(int sampleRate, int cassette) {
    g_engine.reset();
    g_tape.create(cassette);
    g_ctl.reset();
    g_engine = std::make_unique<Engine>(g_ctl);
    g_engine->prepare(sampleRate);
    g_engine->setTape(&g_tape);
    return 1;
}

// Put a fresh blank cassette in (stops the transport; controls stay as they are).
API void pd_tape_new(int cassette) {
    g_tape.create(cassette);
    g_engine->setTape(&g_tape);
}

// Deck state that belongs to the tape: type, head position, counter zero, protect, used, length.
API const double* pd_tape_state() {
    g_state[0] = g_tape.type; g_state[1] = g_tape.position; g_state[2] = g_tape.counterZero;
    g_state[3] = g_tape.protect ? 1 : 0; g_state[4] = double(g_tape.used); g_state[5] = double(g_tape.length);
    return g_state;
}
API void pd_tape_protect(int on) { g_tape.protect = on != 0; }
API void pd_tape_restore(double position, double counterZero, int protect, double used) {
    g_tape.position = position; g_tape.counterZero = counterZero; g_tape.protect = protect != 0;
    g_tape.used = static_cast<long>(used);
    g_engine->setTape(&g_tape);     // refresh the published position
}
// ---- tape chunks, for saving to / restoring from browser storage ------------
API int pd_tape_chunks() { return int(g_tape.chunkCount()); }
API int pd_tape_chunk_samples() { return int(Tape::kChunk); }
API long pd_tape_used() { return g_tape.used; }
// Pointer to a chunk's samples, or 0 if that part of the tape is blank.
API const float* pd_tape_chunk(int t, int c) { return g_tape.chunks[t][c]; }
// 1 if the chunk was written since pd_tape_clean(); lets JS save only what changed.
API int pd_tape_changed(int t, int c) { return g_tape.changed[t][c]; }
API void pd_tape_clean(int t, int c) { g_tape.changed[t][c] = 0; }
// Writable chunk to load stored samples into (allocates it).
API float* pd_tape_chunk_for_load(int t, int c) { g_tape.prepare(t, long(c) * Tape::kChunk); return g_tape.chunks[t][c]; }
API int pd_tape_resident_chunks() {
    int n = 0;
    for (auto& v : g_tape.chunks) for (float* c : v) n += c != nullptr;
    return n;
}

API int pd_num_ctls() { return NUM_CTLS; }
API int pd_num_in() { return NUM_IN; }
API int pd_num_out() { return NUM_OUT; }
API const char* pd_ctl_name(int i) { return ctlName(i); }
API float pd_ctl_default(int i) { return ctlDefault(i); }

API float* pd_in(int jack) { return g_in[jack]; }
API const float* pd_out(int jack) { return g_out[jack]; }

API void pd_set(int ctl, float v) { g_ctl.set(ctl, v); }
API float pd_get(int ctl) { return g_ctl.get(ctl); }
API void pd_send(int cmd) { g_engine->send(static_cast<Command>(cmd)); }

// A cable in the jack, and how many volts a full-scale sample stands for.
API void pd_patch(int jack, int plugged, float voltsPerFullScale) {
    g_engine->patched[jack] = plugged != 0;
    g_engine->inputGain[jack] = voltsPerFullScale;
}
// Direct monitoring: leave the live inputs out of the monitor (PHONES / MON OUT) mix.
API void pd_mute_live(int on) { g_engine->muteLiveMonitor = on != 0; }
API void pd_latency(long frames) { g_engine->latencyFrames = frames; }

API void pd_process(int frames) {
    const float* ip[NUM_IN];
    float* op[NUM_OUT];
    for (int i = 0; i < NUM_IN; ++i) ip[i] = g_engine->patched[i] ? g_in[i] : nullptr;
    for (int i = 0; i < NUM_OUT; ++i) op[i] = g_out[i];
    g_engine->process(ip, op, frames);
}

// ---- panel readouts (no engine needed) ---------------------------------------
// Gain of the channel EQ at frequency f (Hz) for the two knob positions, in dB.
API double pd_eq_db(double hi, double lo, double f) {
    Equalizer q;
    q.set(hi, lo, 96000);
    double a = 0, b = 0;
    for (int i = 0; i < 4000; ++i) {
        const double x = std::sin(2 * kPi * f * i / 96000.0), y = q.process(x);
        if (i >= 2080) { a += y * y; b += x * x; }
    }
    return 10 * std::log10(a / b);
}
// TRIM knob gain in dB: which = 0 for the channel TRIMs, 1 for the guitar TRIM.
API double pd_trim_db(int which, double v) {
    return linToDb(which ? TrimStage::midbandGain(v, 470e3, 100) : TrimStage::midbandGain(v, 220e3, 68));
}

// transport, paused, counter, position (s), speed, clip, meters x4, recording x4, zero LED, zero seeking
API const float* pd_status() {
    const Status& s = g_engine->status;
    g_status[0] = float(s.transport.load());
    g_status[1] = s.paused ? 1.f : 0.f;
    g_status[2] = float(s.counter.load());
    g_status[3] = float(s.position.load() / kTapeRate);
    g_status[4] = s.speed.load();
    g_status[5] = s.clip ? 1.f : 0.f;
    for (int i = 0; i < 4; ++i) { g_status[6 + i] = s.meter[i].load(); g_status[10 + i] = s.recording[i] ? 1.f : 0.f; }
    g_status[14] = s.zeroLed ? 1.f : 0.f;
    g_status[15] = s.zeroSeeking ? 1.f : 0.f;
    return g_status;
}
