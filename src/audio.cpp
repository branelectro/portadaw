#include "audio.h"
#include <unistd.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace ps {

bool Audio::open(Engine& engine, std::string& err) {
    engine_ = &engine;
    // Ask PipeWire for a short buffer; the user can override the variable.
    setenv("PIPEWIRE_LATENCY", "128/48000", 0);
    jack_status_t status{};
    client_ = jack_client_open("Portastudio414", JackNoStartServer, &status);
    if (!client_) {
        err = "Could not connect to the audio server (PipeWire or JACK).";
        return false;
    }
    rate_ = static_cast<int>(jack_get_sample_rate(client_));
    engine.prepare(rate_);
    for (int i = 0; i < NUM_IN; ++i)
        in_[i] = jack_port_register(client_, kInputId[i], JACK_DEFAULT_AUDIO_TYPE, JackPortIsInput, 0);
    for (int i = 0; i < NUM_OUT; ++i)
        out_[i] = jack_port_register(client_, kOutputId[i], JACK_DEFAULT_AUDIO_TYPE, JackPortIsOutput, 0);
    for (auto* p : in_)
        if (!p) { err = "Could not create the audio ports."; close(); return false; }
    for (auto* p : out_)
        if (!p) { err = "Could not create the audio ports."; close(); return false; }
    jack_set_process_callback(client_, &Audio::processCb, this);
    jack_on_shutdown(client_, &Audio::shutdownCb, this);
    if (jack_activate(client_) != 0) { err = "Could not start audio processing."; close(); return false; }
    return true;
}

void Audio::close() {
    if (!client_) return;
    jack_deactivate(client_);
    jack_client_close(client_);
    client_ = nullptr;
}

void Audio::shutdownCb(void* arg) { static_cast<Audio*>(arg)->dead_ = true; }

int Audio::processCb(jack_nframes_t n, void* arg) {
    auto* self = static_cast<Audio*>(arg);
    const float* in[NUM_IN];
    float* out[NUM_OUT];
    for (int i = 0; i < NUM_IN; ++i) {
        in[i] = static_cast<const float*>(jack_port_get_buffer(self->in_[i], n));
        self->engine_->patched[i] = jack_port_connected(self->in_[i]) > 0;
    }
    for (int i = 0; i < NUM_OUT; ++i) out[i] = static_cast<float*>(jack_port_get_buffer(self->out_[i], n));
    if (self->hold_.load(std::memory_order_acquire)) {
        for (auto* o : out) std::memset(o, 0, n * sizeof(float));
    } else {
        self->engine_->process(in, out, static_cast<int>(n));
    }
    self->cycles_.fetch_add(1, std::memory_order_release);
    return 0;
}

void Audio::suspend() {
    hold_ = true;
    if (!running()) return;
    const unsigned start = cycles_.load();
    for (int i = 0; i < 200 && cycles_.load() - start < 2; ++i) usleep(2000);
}

std::vector<std::string> Audio::list(unsigned long flags) const {
    std::vector<std::string> r;
    if (!client_) return r;
    const char** ports = jack_get_ports(client_, nullptr, JACK_DEFAULT_AUDIO_TYPE, flags);
    if (!ports) return r;
    const std::string mine = std::string(jack_get_client_name(client_)) + ":";
    for (int i = 0; ports[i]; ++i)
        // Skip our own ports and the level meters of desktop volume tools.
        if (std::strncmp(ports[i], mine.c_str(), mine.size()) != 0 && std::strncmp(ports[i], "GNOME Settings", 14) != 0 &&
            std::strncmp(ports[i], "PulseAudio Volume Control", 25) != 0)
            r.emplace_back(ports[i]);
    jack_free(ports);
    return r;
}

std::vector<std::string> Audio::sources() const { return list(JackPortIsOutput); }
std::vector<std::string> Audio::sinks() const { return list(JackPortIsInput); }

std::vector<std::string> Audio::connections(bool input, int jack) const {
    std::vector<std::string> r;
    if (!client_) return r;
    const char** c = jack_port_get_all_connections(client_, input ? in_[jack] : out_[jack]);
    if (!c) return r;
    for (int i = 0; c[i]; ++i) r.emplace_back(c[i]);
    jack_free(c);
    return r;
}

void Audio::connect(bool input, int jack, const std::string& port) {
    if (!client_ || port.empty() || !jack_port_by_name(client_, port.c_str())) return;
    if (input) jack_connect(client_, port.c_str(), jack_port_name(in_[jack]));
    else jack_connect(client_, jack_port_name(out_[jack]), port.c_str());
}

void Audio::disconnect(bool input, int jack, const std::string& port) {
    if (!client_) return;
    if (input) jack_disconnect(client_, port.c_str(), jack_port_name(in_[jack]));
    else jack_disconnect(client_, jack_port_name(out_[jack]), port.c_str());
}

void Audio::disconnectAll(bool input, int jack) {
    for (const auto& p : connections(input, jack)) disconnect(input, jack, p);
}

long Audio::latency() const {
    if (!client_) return 0;
    long cap = 0, play = 0;
    for (auto* p : in_)
        if (jack_port_connected(p) > 0) {
            jack_latency_range_t r{};
            jack_port_get_latency_range(p, JackCaptureLatency, &r);
            cap = std::max<long>(cap, r.max);
        }
    for (auto* p : out_)
        if (jack_port_connected(p) > 0) {
            jack_latency_range_t r{};
            jack_port_get_latency_range(p, JackPlaybackLatency, &r);
            play = std::max<long>(play, r.max);
        }
    // Guard against servers that report nothing.
    const long buf = jack_get_buffer_size(client_);
    return std::max(cap, cap ? 0 : buf) + std::max(play, play ? 0 : buf);
}

} // namespace ps
