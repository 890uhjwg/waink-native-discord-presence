#include "missions.hpp"

namespace nrp::missions {

namespace {
constexpr Mission kMissions[] = {
#include "missions.inc"
};
} // namespace

const Mission* find(std::uint32_t hash)
{
    if (!hash)
        return nullptr;
    for (const Mission& m : kMissions)
        if (m.script_hash == hash || m.id_hash == hash)
            return &m;
    return nullptr;
}

} // namespace nrp::missions
