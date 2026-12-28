// The engine reads of build 1.0.2.1 (engine_table.hpp): experimental, used only when the settings
// ask for money, the mission, completion or the song, or for debug = 1.
#pragma once

#include <cstdint>
#include <string>

namespace nrp::engine {

// Checks each feature's functions for their 1.0.2.1 bytes in the running title: a feature whose
// functions differ (another build, or another mod's hook) is off, the others stay on. True when any is on.
bool init();
bool ready(); // any feature on

// The pause flag. Any thread: it is one byte.
bool paused(bool& out);

// On the tick only: the player's cash in each of engine_table::kCashSlots.
bool cash(std::int64_t out[4]);

// Any thread (memory reads only): the completion percentage the menu shows, and the same stat's base
// permutation.
bool progress(float& shown, float& base);

// On the tick only: what the game's get_active_mission_hash returns.
bool mission(std::uint32_t& out);

// On the tick only: what the radio wheel shows for the station at `slot` (GET_PLAYER_RADIO_STATION_INDEX),
// whose name hash must be `station`: the song's title and artist, or a podcast episode and its show. Both
// empty while it plays an ident, a DJ or an advert. `labels` gets the hashes of their text labels,
// joaat("<id>S") and joaat("<id>A"), 0 for none. False when it could not be read.
bool song(int slot, std::uint32_t station, std::string& title, std::string& artist, std::uint32_t labels[2]);

} // namespace nrp::engine
