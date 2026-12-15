#include "engine.h"
#include <cstdlib>
#ifdef __SSE__
#include <xmmintrin.h>
#include <pmmintrin.h>
#endif

namespace ps {

const char* const kInputId[NUM_IN] = {"mic_line_1", "mic_line_2", "mic_line_3", "mic_line_4", "xlr_l", "xlr_r",
                                      "guitar", "stereo_5", "stereo_6", "stereo_7", "stereo_8", "sub_l", "sub_r"};
const char* const kOutputId[NUM_OUT] = {"line_out_l", "line_out_r", "mon_out_l", "mon_out_r", "phones_l", "phones_r",
                                        "effect_1_send", "effect_2_send", "sync_out"};
const char* const kInputLabel[NUM_IN] = {"MIC/LINE IN 1", "MIC/LINE IN 2", "MIC/LINE IN 3", "MIC/LINE IN 4",
                                         "INPUT L (XLR)", "INPUT R (XLR)", "GUITAR IN", "STEREO INPUT 5-6 L/MONO",
                                         "STEREO INPUT 5-6 R", "STEREO INPUT 7-8 L", "STEREO INPUT 7-8 R",
                                         "SUB IN L", "SUB IN R"};
const char* const kOutputLabel[NUM_OUT] = {"LINE OUT L", "LINE OUT R", "MON OUT L", "MON OUT R", "PHONES L",
                                           "PHONES R", "EFFECT 1 SEND", "EFFECT 2 SEND / TAPE CUE OUT", "SYNC OUT"};

static const char* const kChNames[CH_CTLS] = {"eq_high", "eq_low", "effect1", "effect2", "pan", "input", "trim", "fader", "record_function"};
static const char* const kGlobalNames[NUM_CTLS - ST56_LEVEL] = {
    "level_5_6", "level_7_8", "monitor_level", "monitor_lr", "monitor_effect1", "monitor_effect2",
    "effect2_tapecue", "dbx", "zero_return", "pitch", "master", "guitar_trim", "power"};

const char* ctlName(int i) {
    static char names[NUM_CTLS][32];
    static bool once = [] {
        for (int ch = 0; ch < 4; ++ch)
            for (int c = 0; c < CH_CTLS; ++c) std::snprintf(names[chCtl(ch, c)], 32, "ch%d_%s", ch + 1, kChNames[c]);
        for (int k = ST56_LEVEL; k < NUM_CTLS; ++k) std::snprintf(names[k], 32, "%s", kGlobalNames[k - ST56_LEVEL]);
        return true;
    }();
    (void)once;
    return names[i];
}

float ctlDefault(int i) {
    if (i < ST56_LEVEL) {
        switch (i % CH_CTLS) {
            case EQ_HIGH: case EQ_LOW: case PAN: return 0.5f;
            case INPUT_SEL: return INPUT_MICLINE;
            case REC_FN: return REC_SAFE;
            default: return 0.0f;
        }
    }
    switch (i) {
        case MON_LR: return 1;
        case DBX_SW: return DBX_ON;
        case PITCH: return 0.5f;
        case POWER: return 1;
        default: return 0;
    }
}

Capture::~Capture() { std::free(data); }
void Capture::allocate(int rate, double seconds) {
    std::free(data);
    sampleRate = rate;
    capacity = static_cast<long>(rate * seconds);
    data = static_cast<float*>(std::calloc(capacity * 2, sizeof(float)));
    if (!data) capacity = 0;
    frames = 0;
}

static constexpr double kTapeOutVolts = 0.31623;    // -10 dBV
static constexpr double kRecRefVolts = 0.12589;     // -18 dBV at the record selector = "0"
static constexpr double kHeadGap = 0.12 * kTapeRate; // erase head to record head
static constexpr double kEdge = 0.005 * kTapeRate;
static constexpr double kWindSpeed = 900.0 / 115.0; // "115 sec. with C-60"

Engine::Engine(Controls& c) : ctl(c) {
    for (int i = 0; i < NUM_IN; ++i) {
        inputGain[i] = static_cast<float>(sourceVolts(i <= IN_XLR_R ? SRC_MIC : i == IN_GUITAR ? SRC_INSTRUMENT : SRC_LINE));
        patched[i] = false;
    }
}

void Engine::prepare(int sampleRate) {
    fs_ = sampleRate;
    os_ = sampleRate >= 80000 ? 1 : 2;
    fsi_ = double(fs_) * os_;
    for (int t = 0; t < kTracks; ++t) {
        recCh_[t].init(fsi_);
        play_[t].init(fsi_, t);
        mic_[t].configure(220e3, 68, 22e-6);
        eq_[t] = Equalizer();
        delay_[t].assign(static_cast<size_t>(fsi_), 0.0);
    }
    guitar_.configure(470e3, 100, 10e-6);
    smoothK_ = 1 - std::exp(-1.0 / (0.008 * fsi_));
}

void Engine::setTape(Tape* t) {
    tape_ = t;
    transport_ = T_STOP;
    paused_ = false;
    motion_ = 0;
    for (int i = 0; i < 4; ++i) { rec_[i] = false; status.recording[i] = false; }
    status.transport = T_STOP;
    status.paused = false;
    status.position = t ? t->position : 0;
}

void Engine::send(Command c) {
    const int w = qw_.load(std::memory_order_relaxed);
    const int n = (w + 1) % kQueue;
    if (n == qr_.load(std::memory_order_acquire)) return;
    queue_[w] = c;
    qw_.store(n, std::memory_order_release);
}

bool Engine::armed() const {
    for (int t = 0; t < 4; ++t)
        if (static_cast<int>(ctl.get(chCtl(t, REC_FN))) != REC_SAFE) return true;
    return false;
}

void Engine::startRecording(int t) {
    if (rec_[t] || !tape_ || tape_->protect) return;
    rec_[t] = true;
    fade_[t] = 0;
    writeVal_[t] = 0;
    const double lat = latencyTape();
    writePrev_[t] = std::max(0.0, tape_->position - lat);
    punchStart_[t] = writePrev_[t];
    tape_->dirty = true;
    tape_->prepare(t, static_cast<long>(writePrev_[t]));
    tape_->prepare(t, static_cast<long>(writePrev_[t]) + Tape::kChunk);
}

// Interface round trip expressed as a length of tape.
double Engine::latencyTape() const {
    const double speed = 1.0 + 0.1 * (2.0 * ctl.get(PITCH) - 1.0);
    return (latencyFrames.load() + (os_ == 2 ? HalfBand::delay() : 0)) * kTapeRate / fs_ * speed;
}

// The erase head sits ahead of the record head, so punching out leaves a short
// erased gap after the new material.
void Engine::stopRecording(int t) {
    if (!rec_[t]) return;
    rec_[t] = false;
    if (!tape_) return;
    Tape& tp = *tape_;
    const long at = static_cast<long>(writePrev_[t]);
    const long edge = static_cast<long>(kEdge), gap = static_cast<long>(kHeadGap);
    for (long i = 0; i < edge; ++i) {
        const long k = at - i;
        if (k >= 0 && k < tape_->length && k >= punchStart_[t]) tp.put(t, k, tp.get(t, k) * float(double(i) / edge));
    }
    if (at >= tape_->used - 1) return;                   // nothing after us to erase
    for (long i = 1; i < gap + edge; ++i) {
        const long k = at + i;
        if (k < 0 || k >= tape_->length) break;
        tp.put(t, k, tp.get(t, k) * (i < gap ? 0.0006f : float(double(i - gap) / edge)));   // 65 dB erasure
    }
}

void Engine::stopAllRecording() {
    for (int t = 0; t < 4; ++t) stopRecording(t);
}

void Engine::handle(Command c) {
    if (c == CMD_COUNTER_RESET) {
        if (tape_) tape_->counterZero = tape_->turnsAt(tape_->position);
        return;
    }
    if (!tape_) return;
    zeroBraking_ = false;
    switch (c) {
        case CMD_STOP:
            stopAllRecording();
            transport_ = T_STOP;
            paused_ = false;
            motion_ = 0;
            break;
        case CMD_PAUSE:
            paused_ = !paused_;
            break;
        case CMD_PLAY:
            if (transport_ == T_RECORD) break;
            if (transport_ != T_PLAY) startCapture();
            transport_ = T_PLAY;
            motion_ = 0;
            break;
        case CMD_RECORD_PLAY:
            if (transport_ == T_RECORD) break;
            if (transport_ != T_PLAY) { motion_ = 0; startCapture(); }
            transport_ = T_PLAY;
            [[fallthrough]];
        case CMD_PUNCH:
            if (transport_ != T_PLAY || !armed() || tape_->protect) break;
            transport_ = T_RECORD;
            capArmed_ = false;
            for (int t = 0; t < 4; ++t)
                if (static_cast<int>(ctl.get(chCtl(t, REC_FN))) != REC_SAFE) startRecording(t);
            break;
        case CMD_PUNCH_TOGGLE:
            if (transport_ == T_RECORD) { stopAllRecording(); transport_ = T_PLAY; }
            else if (transport_ == T_PLAY) handle(CMD_PUNCH);
            break;
        case CMD_REW:
        case CMD_FFWD:
            stopAllRecording();
            transport_ = c == CMD_REW ? T_REW : T_FFWD;
            paused_ = false;
            motion_ = 0;
            break;
        default:
            break;
    }
}

// A new playback pass: the mixdown deck starts over.
void Engine::startCapture() {
    if (!capture) return;
    capFrames_ = 0;
    capture->frames = 0;
    capArmed_ = true;
}

void Engine::updateBlock() {
    for (int i = 0; i < NUM_CTLS; ++i) c_[i] = ctl.get(i);
    const double faderLoad = par(100e3, 47e3);
    for (int ch = 0; ch < 4; ++ch) {
        fader_[ch] = loadedPot(taperA(c_[chCtl(ch, FADER)]), 10e3, faderLoad);
        eff1_[ch] = loadedPot(taperA(c_[chCtl(ch, EFF1)]), 10e3, 47e3);
        eff2_[ch] = loadedPot(taperA(c_[chCtl(ch, EFF2)]), 10e3, 47e3);
        panGains(c_[chCtl(ch, PAN)], panL_[ch], panR_[ch]);
        mic_[ch].set(c_[chCtl(ch, TRIM)], fsi_);
        eq_[ch].set(c_[chCtl(ch, EQ_HIGH)], c_[chCtl(ch, EQ_LOW)], fsi_);
    }
    guitar_.set(c_[GUITAR_TRIM], fsi_);
    st_[0] = loadedPot(taperA(c_[ST56_LEVEL]), 10e3, 75e3);
    st_[1] = loadedPot(taperA(c_[ST78_LEVEL]), 10e3, 75e3);
    master_ = loadedPot(taperA(c_[MASTER]), 10e3, faderLoad);
    monPot_ = loadedPot(taperA(c_[MONITOR_LEVEL]), 10e3, 50e3);

    // The record-function switches stay live while the tape is recording.
    if (transport_ == T_RECORD)
        for (int t = 0; t < 4; ++t) {
            const bool want = static_cast<int>(c_[chCtl(t, REC_FN)]) != REC_SAFE;
            if (want && !rec_[t]) { startRecording(t); fade_[t] = 1; }
            else if (!want && rec_[t]) stopRecording(t);
        }
}

void Engine::process(const float* const in[NUM_IN], float* const out[NUM_OUT], int frames) {
#ifdef __SSE__
    _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
    _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#endif
    for (int r = qr_.load(std::memory_order_relaxed); r != qw_.load(std::memory_order_acquire);) {
        handle(static_cast<Command>(queue_[r]));
        r = (r + 1) % kQueue;
        qr_.store(r, std::memory_order_release);
    }
    updateBlock();

    const bool power = c_[POWER] > 0.5f && tape_;
    if (!power) {
        if (tape_ && transport_ != T_STOP) handle(CMD_STOP);
        for (int o = 0; o < NUM_OUT; ++o)
            if (out[o]) std::fill(out[o], out[o] + frames, 0.0f);
        for (int t = 0; t < 4; ++t) { status.meter[t] = 0; status.recording[t] = false; }
        status.transport = T_STOP; status.speed = 0; status.paused = false;
        return;
    }

    const int dbxSw = static_cast<int>(c_[DBX_SW]);
    const double speed = 1.0 + 0.1 * (2.0 * c_[PITCH] - 1.0);
    const long latency = latencyFrames.load() + (os_ == 2 ? HalfBand::delay() : 0);
    delayLen_ = std::min<long>(latency * os_, long(delay_[0].size()) - 1);

    bool isPatched[NUM_IN];
    double gain[NUM_IN];
    for (int i = 0; i < NUM_IN; ++i) {
        isPatched[i] = patched[i].load() && in[i];
        gain[i] = inputGain[i].load();
    }
    const bool muteLive = muteLiveMonitor.load(std::memory_order_relaxed);
    const double noiseScale = std::sqrt(fsi_ / 2 / 20000.0);
    const double xlr = xlrGain();
    float meterPeak[4] = {};
    bool clipped = false;
    const long flutterPeriod = static_cast<long>(fsi_ / 100);
    const double startK = 1 - std::exp(-1.0 / (0.07 * fsi_));
    const double windK = 1 - std::exp(-1.0 / (0.25 * fsi_));
    const double brakeK = 1 - std::exp(-1.0 / (0.06 * fsi_));
    const double meterDecay = std::exp(-1.0 / (0.3 * fsi_));
    const double fadeStep = 1.0 / (0.005 * fsi_);

    for (int f = 0; f < frames; ++f) {
        double jack[2][NUM_IN];
        for (int i = 0; i < NUM_IN; ++i) {
            double a = 0, b = 0;
            if (isPatched[i]) {
                const double x = in[i][f] * gain[i];
                if (os_ == 2) up_[i].up(x, a, b); else a = x;
            }
            jack[0][i] = a; jack[1][i] = b;
        }
        double o[2][NUM_OUT] = {};

        for (int s = 0; s < os_; ++s) {
            const double* J = jack[s];

            // ---- transport --------------------------------------------------
            const bool rolling = (transport_ == T_PLAY || transport_ == T_RECORD) && !paused_;
            const bool winding = transport_ == T_REW || transport_ == T_FFWD;
            const double wow = wow_.next(fsi_);
            if (rolling) {
                motion_ += startK * (speed - motion_);
                tape_->position += kTapeRate / fsi_ * motion_ * wow;
            } else if (winding) {
                const double target = zeroBraking_ ? 0.0 : (transport_ == T_REW ? -kWindSpeed : kWindSpeed);
                motion_ += (zeroBraking_ ? brakeK : windK) * (target - motion_);
                tape_->position += kTapeRate / fsi_ * motion_;
                if (transport_ == T_REW && c_[ZERO_RETURN] > 0.5f && !zeroBraking_ &&
                    tape_->turnsAt(tape_->position) <= tape_->counterZero && motion_ < 0 &&
                    tape_->turnsAt(tape_->position - kTapeRate / fsi_ * motion_) > tape_->counterZero)
                    zeroBraking_ = true;
                if (zeroBraking_ && std::fabs(motion_) < 0.25) { transport_ = T_STOP; motion_ = 0; zeroBraking_ = false; }
            } else {
                motion_ = 0;
            }
            if (transport_ != T_STOP && (tape_->position >= tape_->length - 4 || tape_->position <= 0)) {
                const bool atEnd = tape_->position > 0;
                if (atEnd || transport_ == T_REW) {
                    stopAllRecording();
                    transport_ = T_STOP;
                    motion_ = 0;
                }
            }
            tape_->position = std::clamp(tape_->position, 0.0, double(tape_->length - 4));

            if (++flutterCount_ >= flutterPeriod) {
                flutterCount_ = 0;
                for (auto& p : play_) p.flutterStep(100.0 * flutterPeriod);
            }

            // ---- tape playback ----------------------------------------------
            const bool playing = (transport_ == T_PLAY || transport_ == T_RECORD) && !paused_;
            double head[4] = {};
            if (playing)
                for (int t = 0; t < 4; ++t) head[t] = tape_->read(t, tape_->position);
            double tapeV[4], recTapeV[4];
            const bool recNow = anyRecording();
            for (int t = 0; t < 4; ++t) {
                const bool dbx = dbxSw == DBX_ON || (dbxSw == DBX_SYNC && t < 3);
                if (!rec_[t]) {
                    double n = 0;
                    if (t > 0) n += head[t - 1];
                    if (t < 3) n += head[t + 1];
                    const double y = play_[t].process(head[t], n, dbx);
                    tapeOut_[t] = playing ? y : 0.0;
                }
                // While a track records, its TAPE OUT carries the signal going
                // to tape (filled in from the previous sample below).
                tapeV[t] = softClip(tapeOut_[t] * kTapeOutVolts, kRailSwing);
                delay_[t][delayPos_] = tapeV[t];
                const long n = static_cast<long>(delay_[t].size());
                recTapeV[t] = (recNow && delayLen_ > 0) ? delay_[t][(delayPos_ + n - delayLen_) % n] : tapeV[t];
            }
            delayPos_ = (delayPos_ + 1) % delay_[0].size();

            // ---- input channels ---------------------------------------------
            const double gtr = softClip(guitar_.process(isPatched[IN_GUITAR] ? J[IN_GUITAR] : 0.0), kRailSwing);
            double busL = 0, busR = 0, e1 = 0, e2 = 0, post[4];
            double mbusL = 0, mbusR = 0, me1 = 0, me2 = 0;      // what the monitor section hears
            for (int ch = 0; ch < 4; ++ch) {
                const int xj = (ch & 1) ? IN_XLR_R : IN_XLR_L;
                double mj = 0;
                if (isPatched[IN_ML1 + ch]) mj = J[IN_ML1 + ch];
                else if (isPatched[xj]) mj = J[xj] * xlr;
                double mv = mic_[ch].process(mj + 0.56e-6 * noiseScale * noise_.gauss());
                mv = softClipAsym(mv + 45e-6 * noiseScale * noise_.gauss(), kNjm2068SwingPos, kNjm2068SwingNeg);
                if (mv > 0.95 * kNjm2068SwingPos || mv < -0.95 * kNjm2068SwingNeg) clipped = true;

                const int sel = static_cast<int>(c_[chCtl(ch, INPUT_SEL)]);
                const double src = sel == INPUT_TAPE ? recTapeV[ch] : sel == INPUT_GUITAR ? gtr : mv;

                sFader_[ch] += smoothK_ * (fader_[ch] - sFader_[ch]);
                sPanL_[ch] += smoothK_ * (panL_[ch] - sPanL_[ch]);
                sPanR_[ch] += smoothK_ * (panR_[ch] - sPanR_[ch]);
                post[ch] = softClip(eq_[ch].process(src * sFader_[ch]), kRailSwing);

                busL += post[ch] * sPanL_[ch];
                busR += post[ch] * sPanR_[ch];
                e1 += post[ch] * eff1_[ch];
                const double e2src = static_cast<int>(c_[E2_SELECT]) == 1 ? tapeV[ch] : post[ch];
                e2 += e2src * eff2_[ch];
                if (!(muteLive && sel != INPUT_TAPE)) {
                    mbusL += post[ch] * sPanL_[ch];
                    mbusR += post[ch] * sPanR_[ch];
                    me1 += post[ch] * eff1_[ch];
                    me2 += e2src * eff2_[ch];
                } else if (static_cast<int>(c_[E2_SELECT]) == 1) {
                    me2 += tapeV[ch] * eff2_[ch];               // TAPE CUE is tape, not live
                }
            }

            // ---- stereo and sub inputs ---------------------------------------
            const double l56 = isPatched[IN_ST56L] ? J[IN_ST56L] : 0.0;
            const double r56 = isPatched[IN_ST56R] ? J[IN_ST56R] : l56;       // mono normals across
            double l78 = l56, r78 = r56;                                      // empty 7-8 takes 5-6
            if (isPatched[IN_ST78L] || isPatched[IN_ST78R]) {
                l78 = isPatched[IN_ST78L] ? J[IN_ST78L] : 0.0;
                r78 = isPatched[IN_ST78R] ? J[IN_ST78R] : l78;
            }
            const double liveL = (l56 * st_[0] + l78 * st_[1]) * (47.0 / 75.0) + (isPatched[IN_SUB_L] ? J[IN_SUB_L] : 0.0) * (47.0 / 100.0);
            const double liveR = (r56 * st_[0] + r78 * st_[1]) * (47.0 / 75.0) + (isPatched[IN_SUB_R] ? J[IN_SUB_R] : 0.0) * (47.0 / 100.0);
            busL += liveL; busR += liveR;
            if (!muteLive) { mbusL += liveL; mbusR += liveR; }

            // ---- master, sends ----------------------------------------------
            sMaster_ += smoothK_ * (master_ - sMaster_);
            sMon_ += smoothK_ * (monPot_ - sMon_);
            const double sumL = softClip(-(120.0 / 47.0) * busL, kRailSwing);
            const double sumR = softClip(-(120.0 / 47.0) * busR, kRailSwing);
            const double lineL = softClip(-(180.0 / 47.0) * sumL * sMaster_ + 8e-6 * noiseScale * noise_.gauss(), kRailSwing);
            const double lineR = softClip(-(180.0 / 47.0) * sumR * sMaster_ + 8e-6 * noiseScale * noise_.gauss(), kRailSwing);
            const double fx1 = softClip(2.46 * e1, kRailSwing);
            const double fx2 = softClip(2.46 * e2, kRailSwing);
            // The monitor's own copy of the mix: the same circuit, without the live sources when asked.
            double monL = lineL, monR = lineR, monFx1 = fx1, monFx2 = fx2;
            if (muteLive) {
                monL = softClip(-(180.0 / 47.0) * softClip(-(120.0 / 47.0) * mbusL, kRailSwing) * sMaster_, kRailSwing);
                monR = softClip(-(180.0 / 47.0) * softClip(-(120.0 / 47.0) * mbusR, kRailSwing) * sMaster_, kRailSwing);
                monFx1 = softClip(2.46 * me1, kRailSwing);
                monFx2 = softClip(2.46 * me2, kRailSwing);
            }

            // ---- record selectors, meters, tape write ------------------------
            double value[4] = {};
            for (int t = 0; t < 4; ++t) {
                const int fn = static_cast<int>(c_[chCtl(t, REC_FN)]);
                const double recV = fn == REC_DIRECT ? post[t] : 0.48 * ((t & 1) ? lineR : lineL);
                const double recNorm = recV / kRecRefVolts;
                const bool dbx = dbxSw == DBX_ON || (dbxSw == DBX_SYNC && t < 3);
                if (fn != REC_SAFE || rec_[t]) value[t] = recCh_[t].process(recNorm, dbx);
                if (rec_[t]) tapeOut_[t] = recNorm;
                const double m = std::fabs(fn != REC_SAFE ? recNorm : tapeOut_[t]) * 0.70710678;
                meterEnv_[t] = std::max(m, meterEnv_[t] * meterDecay);
                meterPeak[t] = std::max(meterPeak[t], float(meterEnv_[t]));
            }
            if (playing && recNow) writeTape(value);
            if (recNow)
                for (int t = 0; t < 4; ++t)
                    if (rec_[t]) fade_[t] = std::min(1.0, fade_[t] + fadeStep);

            // ---- monitor section ---------------------------------------------
            double mL = 0, mR = 0;
            int pressed = 0;
            if (c_[MON_LR] > 0.5f) { mL += monL; mR += monR; ++pressed; }
            if (c_[MON_EFF1] > 0.5f) { mL += monFx1; mR += monFx1; ++pressed; }
            if (c_[MON_EFF2] > 0.5f) { mL += monFx2; mR += monFx2; ++pressed; }
            const double mk = sMon_ * 10.1 / (pressed + 1);
            const double phL = softClip(mL * mk, kRailSwing), phR = softClip(mR * mk, kRailSwing);

            double* q = o[s];
            q[OUT_LINE_L] = lineL; q[OUT_LINE_R] = lineR;
            q[OUT_PHONES_L] = phL; q[OUT_PHONES_R] = phR;
            q[OUT_MON_L] = 0.794 * phL; q[OUT_MON_R] = 0.794 * phR;
            q[OUT_FX1] = fx1; q[OUT_FX2] = fx2;
            q[OUT_SYNC] = tapeV[3];
        }

        float line[2] = {0, 0};
        const bool wantCapture = capArmed_ && capture && transport_ == T_PLAY && !paused_;
        for (int k = 0; k < NUM_OUT; ++k) {
            if (!out[k] && !(wantCapture && k <= OUT_LINE_R)) continue;
            const double y = (os_ == 2 ? down_[k].down(o[0][k], o[1][k]) : o[0][k]) / kVoltsPerFullScale;
            const float v = static_cast<float>(std::clamp(y, -1.0, 1.0));
            if (out[k]) out[k][f] = v;
            if (k <= OUT_LINE_R) line[k] = v;
        }
        if (wantCapture && capFrames_ < capture->capacity) {
            capture->data[2 * capFrames_] = line[0];
            capture->data[2 * capFrames_ + 1] = line[1];
            ++capFrames_;
        }
    }

    // ---- publish ------------------------------------------------------------
    if (capture && capArmed_) capture->frames = capFrames_;
    for (int t = 0; t < 4; ++t) {
        status.meter[t] = meterPeak[t];
        status.recording[t] = rec_[t];
    }
    status.transport = transport_;
    status.paused = paused_;
    status.position = tape_->position;
    status.speed = static_cast<float>(motion_);
    const double diff = tape_->turnsAt(tape_->position) - tape_->counterZero;
    const long n = static_cast<long>(std::floor(diff + 0.05));
    status.counter = static_cast<int>(((n % 1000) + 1000) % 1000);
    const bool zr = c_[ZERO_RETURN] > 0.5f;
    status.zeroSeeking = zr && transport_ == T_REW;
    status.zeroLed = zr && transport_ != T_REW && std::fabs(diff) < 4.0;
    if (clipped) status.clip = true;
}

// Lay the signal onto the tape between the previous and current head positions.
// The write point trails the play point by the interface latency so overdubs
// land where the performer heard them.
void Engine::writeTape(const double value[4]) {
    const double lat = latencyTape();
    const double cur = tape_->position - lat;
    for (int t = 0; t < 4; ++t) {
        if (!rec_[t]) continue;
        const double prev = writePrev_[t];
        if (cur <= prev) continue;
        Tape& tp = *tape_;
        for (long k = static_cast<long>(std::floor(prev)) + 1; k <= static_cast<long>(std::floor(cur)); ++k) {
            if (k < 0 || k >= tape_->length) continue;
            const double fr = (k - prev) / (cur - prev);
            const double v = writeVal_[t] + (value[t] - writeVal_[t]) * fr;
            double keep = 1.0 - fade_[t];
            if (k - punchStart_[t] < kHeadGap && punchStart_[t] > 0) keep = std::max(keep, 0.3);
            tp.put(t, k, static_cast<float>(tp.get(t, k) * keep + v * fade_[t]));
            if (k + 1 > tape_->used) tape_->used = k + 1;
        }
        writePrev_[t] = cur;
        writeVal_[t] = value[t];
    }
}

} // namespace ps
