// Native twin of web/test_wasm.mjs: same scenario, same printout, so the browser
// build can be checked against the Linux build.
#include <cmath>
#include <cstdio>
#include "../src/engine.h"
#include "../src/export.h"
extern "C" {
int pd_init(int, double); float* pd_in(int); const float* pd_out(int);
void pd_set(int, float); void pd_send(int); void pd_patch(int, int, float); void pd_process(int);
}
ps::Tape& pd_tape_ref(); ps::Controls& pd_ctl_ref();
using namespace ps;
static long phase = 0;
static double run(double seconds, bool tone, int outJack) {
    double acc = 0; long n = 0;
    const long blocks = long(seconds * 48000 / 128);
    for (long b = 0; b < blocks; ++b) {
        float* in = pd_in(IN_ML1);
        for (int i = 0; i < 128; ++i)
            in[i] = tone ? float(0.5 * std::sin(2 * kPi * 1000.0 * double(phase + i) / 48000)) : 0.f;
        phase += 128;
        pd_process(128);
        if (b > blocks * 2 / 5) {
            const float* o = pd_out(outJack);
            for (int i = 0; i < 128; ++i) acc += double(o[i]) * o[i], ++n;
        }
    }
    return 20 * std::log10(std::sqrt(acc / n) * kVoltsPerFullScale);
}
int main() {
    pd_init(48000, 60);
    pd_patch(IN_ML1, 1, float(sourceVolts(SRC_MIC)));
    pd_set(chCtl(0, FADER), 0.8f); pd_set(MASTER, 0.8f); pd_set(MONITOR_LEVEL, 0.8f);
    pd_set(chCtl(0, PAN), 0.0f);
    std::printf("live    phones L  %.3f dBV\n", run(1.0, true, OUT_PHONES_L));
    pd_set(chCtl(0, REC_FN), REC_DIRECT);
    pd_send(CMD_RECORD_PLAY); pd_send(CMD_PLAY);
    std::printf("record  phones L  %.3f dBV\n", run(3.0, true, OUT_PHONES_L));
    pd_send(CMD_STOP); run(0.1, false, OUT_PHONES_L);
    pd_send(CMD_REW); run(2.0, false, OUT_PHONES_L); pd_send(CMD_STOP); run(0.1, false, OUT_PHONES_L);
    pd_set(chCtl(0, REC_FN), REC_SAFE); pd_set(chCtl(0, INPUT_SEL), INPUT_TAPE);
    pd_send(CMD_PLAY);
    std::printf("tape    phones L  %.3f dBV\n", run(1.5, false, OUT_PHONES_L));
    pd_send(CMD_STOP); run(0.1, false, OUT_PHONES_L);
    const StereoMix mix = renderMixdown(pd_ctl_ref(), pd_tape_ref(), 48000);
    double acc[2] = {0, 0};
    for (size_t i = 0; i < mix.data.size(); ++i) acc[i & 1] += double(mix.data[i]) * mix.data[i];
    const double n = mix.data.size() / 2.0;
    std::printf("export  frames %zu  L %.3f dBFS  R %.3f dBFS\n", mix.data.size() / 2,
                10 * std::log10(acc[0] / n), 10 * std::log10(acc[1] / n));
    return 0;
}
