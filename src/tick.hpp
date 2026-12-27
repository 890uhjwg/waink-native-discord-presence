// A tick on the game's script thread, with no script extender.
//
// Natives the game's own scripts call many times a frame are detoured. A call whose return address
// is in the title (its script VM, so a script is current and natives may be called) runs the tick
// first, at most once per interval and on one thread at a time. Calls from other mods come from
// outside the title and pass straight through. This is how Alexr03's x3 mods tick
// (github.com/Alexr03/x3GPS, MIT).
//
// A function can be detoured by one mod only: these natives must be ones no other mod detours. The
// defaults avoid every native the x3 mods and PandaMart detour; the settings file can change them.
#pragma once

#include <cstdint>
#include <vector>

namespace nrp::tick {

using Callback = void (*)();

// Detours the handlers of `natives` (at most 8). Returns how many were detoured.
int install(const std::vector<std::uint64_t>& natives, Callback on_tick, unsigned interval_ms);

// GetTickCount64() of the last call of a detoured native by a game script; 0 before the first. While
// the game is paused no script runs, so this stops moving.
std::uint64_t last_script_call();

} // namespace nrp::tick
