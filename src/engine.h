// The whole 414mkII: mixer, monitor section, transport and recorder.
#pragma once
#include <array>
#include <atomic>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#include "circuits.h"
#include "tape.h"

namespace ps {

// ---- front and rear panel controls ----------------------------------------
// Knobs and sliders are 0..1 (0 = fully left / down). Switches hold a position.

enum ChannelCtl { EQ_HIGH, EQ_LOW, EFF1, EFF2, PAN, INPUT_SEL, TRIM, FADER, REC_FN, CH_CTLS };
enum Ctl {
    CH_BASE = 0,
    ST56_LEVEL = CH_CTLS * 4, ST78_LEVEL, MONITOR_LEVEL, MON_LR, MON_EFF1, MON_EFF2,
    E2_SELECT, DBX_SW, ZERO_RETURN, PITCH, MASTER, GUITAR_TRIM, POWER,
    NUM_CTLS
};
inline int chCtl(int ch, int c) { return CH_BASE + ch * CH_CTLS + c; }

enum { INPUT_TAPE = 0, INPUT_GUITAR = 1, INPUT_MICLINE = 2 };     // top to bottom
enum { REC_DIRECT = 0, REC_SAFE = 1, REC_BUS = 2 };               // "1" / SAFE / "L" or "R"
enum { DBX_SYNC = 0, DBX_ON = 1, DBX_OFF = 2 };

const char* ctlName(int i);
float ctlDefault(int i);

struct Controls {
    std::atomic<float> v[NUM_CTLS];
    Controls() { reset(); }
    void reset() { for (int i = 0; i < NUM_CTLS; ++i) v[i] = ctlDefault(i); }
    float get(int i) const { return v[i].load(std::memory_order_relaxed); }
    void set(int i, float x) { v[i].store(x, std::memory_order_relaxed); }
};

// ---- jacks -----------------------------------------------------------------

enum InputJack {
    IN_ML1, IN_ML2, IN_ML3, IN_ML4, IN_XLR_L, IN_XLR_R, IN_GUITAR,
    IN_ST56L, IN_ST56R, IN_ST78L, IN_ST78R, IN_SUB_L, IN_SUB_R, NUM_IN
};
enum OutputJack { OUT_LINE_L, OUT_LINE_R, OUT_MON_L, OUT_MON_R, OUT_PHONES_L, OUT_PHONES_R, OUT_FX1, OUT_FX2, OUT_SYNC, NUM_OUT };

extern const char* const kInputId[NUM_IN];
extern const char* const kOutputId[NUM_OUT];
extern const char* const kInputLabel[NUM_IN];
extern const char* const kOutputLabel[NUM_OUT];

constexpr double kVoltsPerFullScale = 1.9953;   // interface output 0 dBFS = +6 dBV

// What is plugged into an input jack; sets how interface levels become volts.
enum SourceKind { SRC_MIC = 0, SRC_LINE = 1, SRC_INSTRUMENT = 2 };
// Volts per digital full scale: a source recorded at -18 dBFS rms arrives at
// -50 dBV (mic), -10 dBV (line) or -30 dBV (instrument).
inline double sourceVolts(int kind) { return kind == SRC_MIC ? dbToLin(-32) : kind == SRC_LINE ? dbToLin(8) : dbToLin(-12); }

enum Command { CMD_STOP, CMD_PLAY, CMD_RECORD_PLAY, CMD_REW, CMD_FFWD, CMD_PAUSE, CMD_PUNCH, CMD_PUNCH_TOGGLE, CMD_COUNTER_RESET };
enum Transport { T_STOP, T_PLAY, T_RECORD, T_REW, T_FFWD };

// State the engine publishes for the panel.
struct Status {
    std::atomic<int> transport{T_STOP};
    std::atomic<bool> paused{false};
    std::atomic<float> meter[4]{};          // rms-calibrated peak, 1.0 = "0" LED
    std::atomic<bool> recording[4]{};
    std::atomic<int> counter{0};
    std::atomic<bool> zeroLed{false};
    std::atomic<bool> zeroSeeking{false};
    std::atomic<double> position{0};        // tape samples
    std::atomic<float> speed{0};            // reel motion, x play speed (signed)
    std::atomic<bool> clip{false};
};

// The 2-track "mixdown deck": LINE OUT captured during the last playback pass.
struct Capture {
    float* data = nullptr;                  // interleaved stereo, calloc'd
    long capacity = 0;                      // frames
    std::atomic<long> frames{0};
    int sampleRate = 48000;
    ~Capture();
    void allocate(int rate, double seconds);
};

class Engine {
public:
    bool armed() const;                      // any RECORD FUNCTION switch off SAFE
    Controls& ctl;
    Status status;
    std::atomic<float> inputGain[NUM_IN];   // volts per digital full scale
    std::atomic<bool> patched[NUM_IN];      // is a cable plugged into the jack?
    std::atomic<long> latencyFrames{0};     // interface round trip, for overdub alignment
    // Direct-monitoring mode (browser build): the monitor section (PHONES, MON OUT) leaves out
    // everything that comes in live (mic/guitar channels, stereo and sub inputs), so the
    // performer hears the interface's own zero-latency monitor instead of a delayed copy.
    // LINE OUT, the sends, the meters and what is recorded are not affected.
    std::atomic<bool> muteLiveMonitor{false};
    Capture* capture = nullptr;

    explicit Engine(Controls& c);
    void prepare(int sampleRate);
    void setTape(Tape* t);                  // only while process() is not running
    Tape* tape() const { return tape_; }
    void send(Command c);                   // any thread (single producer)

    // in/out may hold nullptr for unconnected jacks.
    void process(const float* const in[NUM_IN], float* const out[NUM_OUT], int frames);

private:
    void handle(Command c);
    void updateBlock();
    void startRecording(int t);
    void stopRecording(int t);
    void stopAllRecording();
    bool anyRecording() const { return rec_[0] || rec_[1] || rec_[2] || rec_[3]; }
    void writeTape(const double value[4]);
    double latencyTape() const;
    void startCapture();

    int fs_ = 48000, os_ = 2;
    double fsi_ = 96000;
    Tape* tape_ = nullptr;

    std::array<HalfBand, NUM_IN> up_;
    std::array<HalfBand, NUM_OUT> down_;
    TrimStage mic_[4], guitar_;
    Equalizer eq_[4];
    RecordChannel recCh_[4];
    PlaybackChannel play_[4];
    WowFlutter wow_;
    Rng noise_{4242};

    // per-block derived values
    float c_[NUM_CTLS] = {};
    double fader_[4] = {}, panL_[4] = {}, panR_[4] = {}, eff1_[4] = {}, eff2_[4] = {};
    double st_[2] = {}, master_ = 0, monPot_ = 0;
    double smoothK_ = 0;
    double sFader_[4] = {}, sPanL_[4] = {}, sPanR_[4] = {}, sMaster_ = 0, sMon_ = 0;

    // transport
    int transport_ = T_STOP;
    bool paused_ = false;
    bool rec_[4] = {};
    double fade_[4] = {};                    // record bias ramp
    bool fading_[4] = {};
    double punchStart_[4] = {};
    double writePrev_[4] = {};
    double writeVal_[4] = {};
    double motion_ = 0;                      // current tape speed, x play speed
    bool zeroBraking_ = false;
    long flutterCount_ = 0;

    double tapeOut_[4] = {};                 // normalised TAPE OUT of each track
    std::vector<double> delay_[4];           // TAPE signal delayed by the interface latency
    size_t delayPos_ = 0;
    long delayLen_ = 0;
    double meterEnv_[4] = {};

    static constexpr int kQueue = 64;
    std::atomic<int> qw_{0}, qr_{0};
    int queue_[kQueue] = {};
    long capFrames_ = 0;
    bool capArmed_ = false;
};

} // namespace ps
