#include <cstdio>
#include <cstring>
#include "gui.h"

int main(int argc, char** argv) {
    ps::Options o;
    for (int i = 1; i < argc; ++i) {
        const char* a = argv[i];
        if (!std::strcmp(a, "--screenshot") && i + 1 < argc) o.screenshot = argv[++i];
        else if (!std::strcmp(a, "--no-audio")) o.noAudio = true;
        else if (!std::strcmp(a, "--no-version")) o.noVersion = true;
        else if (!std::strcmp(a, "--logos") && i + 1 < argc) o.logos = argv[++i];
        else if (!std::strcmp(a, "--help") || !std::strcmp(a, "-h")) {
            std::printf("usage: portadaw414 [tape.p414] [--no-audio] [--screenshot file.png [--no-version]]\n");
            return 0;
        } else if (a[0] != '-') o.tape = a;
    }
    return ps::runApp(o, argc, argv);
}
