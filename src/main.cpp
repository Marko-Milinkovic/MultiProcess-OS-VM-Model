#include "simulator.hpp"

#include <cstring>

int main(int argc, char** argv) {
    bool verbose = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "-v") == 0 || std::strcmp(argv[i], "--verbose") == 0) {
            verbose = true;
        }
    }

    vm::Simulator sim(verbose);
    sim.run();
    sim.print_report();
    return 0;
}
