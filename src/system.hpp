// Which runner the game runs under, and its graphics settings, for the presence's hover text.
#pragma once

#include "config.hpp"
#include "presence.hpp"

namespace nrp::system {

// The runner and graphics settings that do not change while the game runs (read once).
System detect(const Config& config);

// The same with what changes (the window's size) brought up to date.
void refresh(System& system, const Config& config);

} // namespace nrp::system
