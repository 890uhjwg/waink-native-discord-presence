// The podcast episodes' text labels, by the sound each one plays. A podcast track usually carries
// markers that give its label, as the music does; Fuck, Marry, Murder's carry none, so the radio wheel
// has no text for them and the mod finds the episode by its sound instead.
//
// The sounds are the Media Player's lists, read in build 1.0.2.1: one list for each show, in the
// order of their folders, and each list in the order of its episodes' files (podcast_fmm_ep01 first),
// as every station's list is. The labels are the show's number and the episode's: 14001S is Eddie Low,
// the first episode of Fuck, Marry, Murder, and 14001A is the show.
#pragma once

#include <cstdint>

namespace nrp::podcasts {

struct Episode {
    std::uint32_t sound; // the hash at [track+0x2F8]+8, what GET_CURRENT_TRACK_SOUND_NAME gives
    int label;           // <label>S is the episode, <label>A the show
};

inline constexpr Episode kEpisodes[] = {
    // Drunk Kings: pod_drunkkings_01_therealdimez to _05_dj_stevie_j
    {0x035291C5, 10001}, {0x2C428095, 10002}, {0x62A17747, 10003}, {0xE7EEAFB7, 10004}, {0xBC344565, 10005},
    // Vice City True Stories: vcts_podcast_s01_ep01, _ep02
    {0x13EE0A98, 11001}, {0x428467BC, 11002},
    // Final Act: pod_finalact_01 to _04
    {0x07A2E422, 12001}, {0xFCC8CE6E, 12002}, {0xAC15AD09, 12003}, {0xD136F74B, 12004},
    // The Safe Trap: podcast_safetrap_ep1 to _ep3
    {0x3DE641DB, 13001}, {0xDBFC7E05, 13002}, {0x6AA41B56, 13003},
    // Fuck, Marry, Murder: podcast_fmm_ep01 to _ep06
    {0x97AD8B4C, 14001}, {0xA8982D21, 14002}, {0xFAF6D1E5, 14003}, {0x61D79FA5, 14004}, {0x70583CA6, 14005}, {0xC587E704, 14006},
};

// The label number of the episode that plays `sound`; 0 for a sound that is not an episode.
constexpr int label(std::uint32_t sound)
{
    for (const Episode& e : kEpisodes)
        if (e.sound == sound)
            return e.label;
    return 0;
}

// joaat("<label><suffix>"), the hash the text tables know a label by.
constexpr std::uint32_t label_hash(int label, char suffix)
{
    char text[16] = {};
    int len = 0;
    char digits[12];
    int n = 0;
    for (int v = label; n == 0 || v; v /= 10)
        digits[n++] = static_cast<char>('0' + v % 10);
    while (n)
        text[len++] = digits[--n];
    text[len++] = suffix;
    std::uint32_t h = 0;
    for (int i = 0; i < len; ++i) {
        const char c = text[i] >= 'A' && text[i] <= 'Z' ? static_cast<char>(text[i] - 'A' + 'a') : text[i];
        h += static_cast<std::uint8_t>(c);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

static_assert(label(0x97AD8B4C) == 14001 && label(0) == 0);

} // namespace nrp::podcasts
