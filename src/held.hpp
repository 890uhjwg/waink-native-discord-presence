// Whether something has held for a while without a break. The task the game runs through a whole
// workout (half a minute and more) also runs for a second or two in other animations, such as
// picking something up: only the long run is a workout.
#pragma once

#include <cstdint>

namespace nrp {

struct HeldFor {
    std::uint64_t ms;                // how long it must hold
    std::uint64_t gap = 1500;        // reads further apart than this start the count again
    std::uint64_t since = 0, last = 0;

    // `on` is what was read at `now` (milliseconds, never 0); true once it has held for `ms`.
    bool update(bool on, std::uint64_t now)
    {
        if (!on) {
            since = 0;
            return false;
        }
        if (since == 0 || now - last > gap)
            since = now;
        last = now;
        return now - since >= ms;
    }
};

} // namespace nrp
