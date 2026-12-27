// Story missions by hash (missions.inc, generated from x3Vice's list).
#pragma once

#include <cstdint>

namespace nrp::missions {

struct Mission {
    std::uint32_t script_hash;
    std::uint32_t id_hash; // joaat of the mission id, such as INT_PROLO
    const char* name;
    int chapter; // 1..5, 0 outside them
};

// The mission whose script hash or id hash is `hash`, or null.
const Mission* find(std::uint32_t hash);

} // namespace nrp::missions
