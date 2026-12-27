// The rough location: which of Leonida's districts a position is in, from community-placed
// landmarks ("GTA VI Landmarks Data" by gtadb.org and contributors, CC BY 4.0). Pure.
#pragma once

namespace nrp::places {

struct District {
    const char* shown;    // as the presence shows it: "Rockridge, Vice City", "Port Gellhorn", "Vice-Dale County"
    const char* district; // "Rockridge"
    const char* region;   // "Vice City", "Vice Beach", "Towns", "Keys & Islands", "Counties & Wilderness"
};

// The district most of the landmarks nearest (x, y) are in, or nullptr when none is within a few
// kilometres (out at sea, or where no landmark has been placed).
const District* find(float x, float y);

} // namespace nrp::places
