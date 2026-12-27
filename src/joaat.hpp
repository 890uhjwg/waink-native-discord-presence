// RAGE's name hash (Jenkins one-at-a-time, case-insensitive): joaat("HIGHPRESSURE") == 0xF5A87B65.
#pragma once

#include <cstdint>
#include <string_view>

namespace nrp {

constexpr std::uint32_t joaat(std::string_view text)
{
    std::uint32_t h = 0;
    for (const char raw : text) {
        const char c = raw >= 'A' && raw <= 'Z' ? static_cast<char>(raw - 'A' + 'a') : raw;
        h += static_cast<std::uint8_t>(c);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

static_assert(joaat("HIGHPRESSURE") == 0xF5A87B65u);
static_assert(joaat("player_jason") == 0x072B3FF4u);
// Station names found by hash: the Media Player's and the two music stations whose audio names end in "_radio".
static_assert(joaat("RADIO_MEDIA_PLAYER") == 0x48548C26u);
static_assert(joaat("RADIO_AFROBANK_FM") == 0xF3992334u); // the first station of the list
static_assert(joaat("RADIO_BACK_COUNTRY") == 0xF2082835u);
static_assert(joaat("RADIO_GLORIANA_BLUES") == 0xBD3EE99Fu);

} // namespace nrp
