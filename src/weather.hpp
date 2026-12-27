// The weather's name, from the engine's weather table in the running title (see weather_table.hpp).
// Reads memory only, guarded; any thread.
#pragma once

#include <cstdint>
#include <vector>

namespace nrp::weather {

// Finds the table through the GET_CURR_WEATHER_STATE handler. False on a build whose code differs:
// then only the named types' own entries get a name.
bool init();

// The named type the entry with this hash is (its own hash, or the type it is a variant of), or 0.
// `known` are the hashes of the names. The table is read once the game has loaded it, and again when
// an entry turns up that it did not have.
std::uint32_t named_type(std::uint32_t entry_hash, const std::vector<std::uint32_t>& known);

} // namespace nrp::weather
