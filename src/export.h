// Mixdown to a stereo file (what the EJECT key does).
#pragma once
#include <functional>
#include <string>
#include "engine.h"

namespace ps {

enum ExportFormat { EXPORT_WAV24, EXPORT_WAV16, EXPORT_FLAC24, EXPORT_MP3 };

struct StereoMix {
    std::vector<float> data;    // interleaved
    int sampleRate = 48000;
};

// Play the tape from the start through the mixer as it is set now and collect
// LINE OUT. Live inputs are silent. The tape is only read.
StereoMix renderMixdown(const Controls& panel, Tape& tape, int sampleRate,
                        const std::function<void(double)>& progress = {});
StereoMix captureToMix(const Capture& capture);
bool writeStereo(const std::string& path, const StereoMix& mix, ExportFormat format, bool normalise, std::string& err);

} // namespace ps
