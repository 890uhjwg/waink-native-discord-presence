// Reading the game's state on the tick.
#pragma once

#include "snapshot.hpp"

namespace nrp::game {

struct Options {
    bool cash = false;
    bool mission = false;
    bool progress = false;
    bool song = false;
    bool debug = false; // log every change of what is read
};

void configure(const Options& options);

// On the tick: reads the state and keeps it for latest().
void sample();

// Any thread: the state as the tick last read it.
Snapshot latest();

} // namespace nrp::game
