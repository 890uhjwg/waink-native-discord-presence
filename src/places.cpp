#include "places.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace nrp::places {

namespace {

struct Landmark {
    float x, y;
    int district;
};

#include "places.inc"

constexpr int kNearest = 6;           // landmarks that vote
constexpr float kReach = 3500.0f;     // metres: farther landmarks do not vote
constexpr float kSoften = 60.0f;      // metres added to each distance, so one landmark next to you does not outvote the rest

} // namespace

const District* find(float x, float y)
{
    struct Near {
        float d2;
        int district;
    } nearest[kNearest];
    int found = 0;
    for (const Landmark& l : kLandmarks) {
        const float dx = l.x - x, dy = l.y - y, d2 = dx * dx + dy * dy;
        if (d2 > kReach * kReach)
            continue;
        if (found < kNearest) {
            nearest[found++] = {d2, l.district};
        } else {
            Near* worst = std::max_element(nearest, nearest + kNearest, [](const Near& a, const Near& b) { return a.d2 < b.d2; });
            if (d2 < worst->d2)
                *worst = {d2, l.district};
        }
    }
    if (!found)
        return nullptr;
    constexpr std::size_t kCount = sizeof kDistricts / sizeof kDistricts[0];
    float votes[kCount] = {};
    for (int i = 0; i < found; ++i) {
        const float d = std::sqrt(nearest[i].d2) + kSoften;
        votes[nearest[i].district] += 1.0f / (d * d);
    }
    const std::size_t best = static_cast<std::size_t>(std::max_element(votes, votes + kCount) - votes);
    return &kDistricts[best];
}

} // namespace nrp::places
