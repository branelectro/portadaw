// JACK client (served by PipeWire on Fedora and most current distros). Every
// jack on the recorder is a real audio port, so any interface can be patched in.
#pragma once
#include <jack/jack.h>
#include <atomic>
#include <string>
#include <vector>
#include "engine.h"

namespace ps {

class Audio {
public:
    ~Audio() { close(); }
    bool open(Engine& engine, std::string& err);
    void close();
    bool running() const { return client_ && !dead_; }
    int sampleRate() const { return rate_; }
    int bufferSize() const { return client_ ? int(jack_get_buffer_size(client_)) : 0; }

    // Ports on other devices that can feed an input jack / take an output jack.
    std::vector<std::string> sources() const;
    std::vector<std::string> sinks() const;
    std::vector<std::string> connections(bool input, int jack) const;
    void connect(bool input, int jack, const std::string& port);
    void disconnect(bool input, int jack, const std::string& port);
    void disconnectAll(bool input, int jack);

    // Round trip through the interface, in frames, for overdub alignment.
    long latency() const;

    // Stop the engine being called while tapes are swapped.
    void suspend();
    void resume() { hold_ = false; }

private:
    static int processCb(jack_nframes_t n, void* arg);
    static void shutdownCb(void* arg);
    std::vector<std::string> list(unsigned long flags) const;

    jack_client_t* client_ = nullptr;
    jack_port_t* in_[NUM_IN] = {};
    jack_port_t* out_[NUM_OUT] = {};
    Engine* engine_ = nullptr;
    int rate_ = 48000;
    std::atomic<bool> hold_{false}, dead_{false};
    std::atomic<unsigned> cycles_{0};
};

} // namespace ps
