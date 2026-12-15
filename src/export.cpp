#include "export.h"
#include <memory>
#include <sndfile.h>

namespace ps {

StereoMix renderMixdown(const Controls& panel, Tape& tape, int sampleRate, const std::function<void(double)>& progress) {
    Controls c;
    for (int i = 0; i < NUM_CTLS; ++i) c.set(i, panel.get(i));
    for (int t = 0; t < 4; ++t) c.set(chCtl(t, REC_FN), REC_SAFE);
    c.set(POWER, 1);
    c.set(ZERO_RETURN, 0);

    // A private view of the same tape, so the deck's head position is untouched.
    Tape view;
    view.type = tape.type;
    view.length = tape.length;
    view.used = tape.used;
    for (int t = 0; t < kTracks; ++t) view.data[t] = tape.data[t];

    auto engine = std::make_unique<Engine>(c);
    engine->prepare(sampleRate);
    engine->setTape(&view);
    engine->send(CMD_PLAY);

    StereoMix mix;
    mix.sampleRate = sampleRate;
    const double speed = 1.0 + 0.1 * (2.0 * c.get(PITCH) - 1.0);
    const long total = static_cast<long>((tape.used / kTapeRate / speed + 0.5) * sampleRate);
    mix.data.reserve(total * 2);
    constexpr int kBlock = 512;
    float l[kBlock], r[kBlock];
    const float* in[NUM_IN] = {};
    float* out[NUM_OUT] = {};
    out[OUT_LINE_L] = l;
    out[OUT_LINE_R] = r;
    for (long done = 0; done < total; done += kBlock) {
        const int n = static_cast<int>(std::min<long>(kBlock, total - done));
        engine->process(in, out, n);
        for (int i = 0; i < n; ++i) { mix.data.push_back(l[i]); mix.data.push_back(r[i]); }
        if (progress && (done / kBlock) % 64 == 0) progress(double(done) / total);
    }
    for (auto& d : view.data) d = nullptr;   // borrowed, do not free
    return mix;
}

StereoMix captureToMix(const Capture& capture) {
    StereoMix mix;
    mix.sampleRate = capture.sampleRate;
    const long n = capture.frames.load();
    mix.data.assign(capture.data, capture.data + 2 * n);
    return mix;
}

bool writeStereo(const std::string& path, const StereoMix& mix, ExportFormat format, bool normalise, std::string& err) {
    SF_INFO info{};
    info.channels = 2;
    info.samplerate = mix.sampleRate;
    info.format = format == EXPORT_WAV24    ? (SF_FORMAT_WAV | SF_FORMAT_PCM_24)
                  : format == EXPORT_WAV16  ? (SF_FORMAT_WAV | SF_FORMAT_PCM_16)
                  : format == EXPORT_FLAC24 ? (SF_FORMAT_FLAC | SF_FORMAT_PCM_24)
                                            : (SF_FORMAT_MPEG | SF_FORMAT_MPEG_LAYER_III);
    SNDFILE* f = sf_open(path.c_str(), SFM_WRITE, &info);
    if (!f) { err = sf_strerror(nullptr); return false; }
    sf_command(f, SFC_SET_CLIPPING, nullptr, SF_TRUE);
    float gain = 1.0f;
    if (normalise) {
        float peak = 0;
        for (float v : mix.data) peak = std::max(peak, std::fabs(v));
        if (peak > 1e-5f) gain = static_cast<float>(dbToLin(-1.0)) / peak;
    }
    std::vector<float> buf;
    const size_t total = mix.data.size() / 2;
    bool ok = true;
    for (size_t at = 0; at < total && ok; at += 4096) {
        const size_t n = std::min<size_t>(4096, total - at);
        buf.assign(mix.data.begin() + 2 * at, mix.data.begin() + 2 * (at + n));
        for (float& v : buf) v *= gain;
        ok = sf_writef_float(f, buf.data(), n) == static_cast<sf_count_t>(n);
    }
    if (sf_close(f) != 0) ok = false;
    if (!ok) err = "Writing the file failed (disk full?)";
    return ok;
}

} // namespace ps
