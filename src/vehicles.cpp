#include "vehicles.hpp"

#include <algorithm>
#include <iterator>

namespace nrp::vehicles {

namespace {

struct Vehicle {
    std::uint64_t model;
    const char* name;
};

#include "vehicles.inc"

} // namespace

const char* find(std::uint64_t model)
{
    const auto it = std::lower_bound(std::begin(kVehicles), std::end(kVehicles), model,
        [](const Vehicle& v, std::uint64_t m) { return v.model < m; });
    return it != std::end(kVehicles) && it->model == model ? it->name : nullptr;
}

} // namespace nrp::vehicles
