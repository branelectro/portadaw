#pragma once
#include <string>

namespace ps {

struct Options {
    std::string screenshot;   // render the panel to a PNG and exit
    std::string tape;         // tape file to insert at start-up
    bool noAudio = false;
};

int runApp(const Options& options, int argc, char** argv);

} // namespace ps
