#pragma once
#include <string>

namespace ps {

struct Options {
    std::string screenshot;   // render the panel to a PNG and exit
    std::string tape;         // tape file to insert at start-up
    std::string logos;        // write the name badges as PNGs with this prefix and exit
    bool noAudio = false;
    bool noVersion = false;   // leave the version off the panel (for the manual's pictures)
};

int runApp(const Options& options, int argc, char** argv);

} // namespace ps
