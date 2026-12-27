// Vehicle names by model (x3Vice's list, MIT). Pure.
#pragma once

#include <cstdint>

namespace nrp::vehicles {

// The name of the model GET_ENTITY_MODEL gives (64 bits on GTA VI), or nullptr when not known.
const char* find(std::uint64_t model);

} // namespace nrp::vehicles
