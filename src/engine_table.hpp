// Engine functions and globals of game build 1.0.2.1 that no script native reads: cash, the active
// mission, the pause flag, the song on the radio. The cash, mission and pause addresses are x3Vice's
// (config/rvas.json, MIT); each function's first bytes were hashed from the 1.0.2.1 exe, so a different
// build, or one of them already hooked by another mod, is refused rather than called.
#pragma once

#include <cstdint>

#include "hook.hpp"
#include "pe_scan.hpp"

namespace nrp::engine_table {

struct Function {
    const char* name;
    std::uint32_t rva;
    std::uint64_t head;          // FNV-1a 64 of its first `length` bytes
    std::uint32_t length = 16;   // more where the first 16 are a common prologue
};

// CPed* of the local player, from x3Vice's local_player_ped.
constexpr std::uint32_t kLocalPlayerPed = 0x0AB56E38;
// The entity id inside a CPed, what get_ped_inventory takes.
constexpr std::uint32_t kPedEntityId = 0x9C;
// Non-zero while the game is paused (also while the pause map's Progress app is open). is_game_paused
// below is `cmp byte ptr [rip -> this], 0; setne al; ret`, so its hash vouches for this address.
constexpr std::uint32_t kGamePaused = 0x07446278;

constexpr Function kGetPedInventory{"get_ped_inventory", 0x050AB0D0, 0x19040791cb894772ULL};      // (u32 entity id) -> CInventory*
constexpr Function kGetCurrencyBalance{"inv_get_currency_balance", 0x00B1EF00, 0x8566efb0a5c5354eULL}; // (inv, u32 currency, u32 slot) -> i64
constexpr Function kGetActiveMission{"get_active_mission_hash", 0x0289E1E0, 0x8523d8861c36fa99ULL};  // () -> u32
constexpr Function kIsGamePaused{"is_game_paused", 0x04F7B6A0, 0x8927be1847a7f527ULL};             // () -> bool

// The stats interface: stat_id_get_int starts `push rsi; sub rsp,20h; mov rsi,rcx; mov rcx,[rip -> this]`,
// inside the bytes its hash covers, so the hash vouches for this address too. The interface holds the
// stat map at +8: a SwissTable with its group count at +0x10 and its groups at +0x18, each 16 control
// bytes then 16 slots of {u32 base, u32 permutation, u32 prefix, pad, stat*}. A stat keeps its value at
// +0x18, XORed with that field's own address.
constexpr Function kStatIdGetInt{"stat_id_get_int", 0x00CA3610, 0x2816a35d141d9a4dULL};
constexpr std::uint32_t kStatsInterface = 0x0A922F98;

// The radio manager: get_player_radio_station_index starts `sub rsp,28h; mov rcx,[rip -> this]`, inside
// the bytes its hash covers. It keeps the stations at +0x40, in the order GET_PLAYER_RADIO_STATION_INDEX
// numbers them, and their count at +0x840. A station's name hash is at [station +0x360] +8.
constexpr Function kGetPlayerRadioStation{"get_player_radio_station_index", 0x04C07EA0, 0xc4cb188b37a44037ULL};
constexpr std::uint32_t kRadioManager = 0x0AB5CDF8;
constexpr std::uint32_t kRadioStations = 0x40;
constexpr std::uint32_t kRadioStationCount = 0x840;
constexpr std::uint32_t kStationInfo = 0x360;
constexpr std::uint32_t kStationInfoName = 0x8;

// What the radio wheel shows, the way AUDIO::_FIND_ENTITY_RADIO_SONG_TEXT and _ARTIST_TEXT get it, but
// from the station rather than from a vehicle (so it works on foot, with headphones): station_track gives
// the station's track; song_label and artist_label write the hash of its text label, "<id>S" and "<id>A",
// where the id is the one the track's markers give at the time it has played to (so a station that is one
// long mix still names each song), or 0 for idents, DJs and adverts. Called holding the natives' lock, as
// those natives do.
constexpr Function kStationTrack{"radio_station_track", 0x05103000, 0xf38c62e82d7aa499ULL, 0x40}; // (station) -> track
constexpr Function kSongLabel{"radio_song_label", 0x04C0BC70, 0xef0f6bbe3f5c94f1ULL, 0x40};      // (u32* out, track)
constexpr Function kArtistLabel{"radio_artist_label", 0x04C0BDA0, 0x84c9c6d2679b4910ULL, 0x40};  // (u32* out, track)

// The text of a label hash, from the text blocks loaded: what HUD::DOES_TEXT_LABEL_EXIST asks, holding the
// text lock. find_text(u32 state[2] = {0, ~0u}, hash, true, nullptr) gives the label's entry; an entry of
// the plain kind (this vtable) keeps its UTF-8 text at +8.
constexpr Function kFindText{"find_text", 0x037580D0, 0x361bc6221972c225ULL, 0x60};
constexpr std::uint32_t kTextLock = 0x0AB444B8;
constexpr std::uint32_t kTextEntryVtable = 0x06501A20;
constexpr std::uint32_t kTextEntryText = 0x8;
// The track's sound: [track+0x2F8] is its entry in the station's list of sounds, the name hash at +8
// (as GET_CURRENT_TRACK_SOUND_NAME's engine function, 0x144C08F20, reads them).
constexpr std::uint32_t kSoundTrackName = 0x04C08F20;
constexpr std::uint32_t kTrackSound = 0x2F8;
constexpr std::uint32_t kSoundName = 0x8;

// The game's script thread function: it runs each script and makes the scripts' native calls. VISE
// replaces its first 19 bytes with a jump into vise_core.dll, which then runs the scripts itself; the
// tick (tick.cpp) counts the calls of whatever module that jump leads to as the game's scripts'. The
// bytes after the first 19 are the same with or without such a jump, so they say the build is 1.0.2.1.
constexpr std::uint32_t kScriptThreadRun = 0x03DE2550;
constexpr std::uint8_t kScriptThreadRunHead[19] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57,
    0x55, 0x53, 0x48, 0x81, 0xEC, 0xD8, 0x04, 0x00, 0x00}; // push r15..rbx; sub rsp, 4D8h
constexpr std::uint8_t kScriptThreadRunBody[19] = {0xC5, 0xF9, 0x7F, 0xB4, 0x24, 0xC0, 0x04, 0x00, 0x00, 0x80,
    0x79, 0x10, 0x01, 0x0F, 0x85, 0xF8, 0x57, 0x00, 0x00}; // vmovdqa [rsp+4C0h], xmm6; cmp byte [rcx+10h], 1; jne

constexpr Function kAll[] = {kGetPedInventory, kGetCurrencyBalance, kGetActiveMission, kIsGamePaused, kStatIdGetInt,
    kGetPlayerRadioStation, kStationTrack, kSongLabel, kArtistLabel, kFindText};

// "Total Progress Made" (the name x3Vice's stat list gives the base hash), under the single-player
// prefix. The permutation 0xAE6E9C22 is what the menu shows, rounded: 16.83 when it read 17%. The base
// permutation (0) held 13.86 then; it is logged with debug = 1 to compare.
constexpr std::uint32_t kStatTotalProgress = 0xD3526971;
constexpr std::uint32_t kStatProgressShown = 0xAE6E9C22;
constexpr std::uint32_t kStatPrefixSinglePlayer = 0x5B5EEFFE;

// joaat("CURRENCY_CASH") and the inventory slots that hold it, as x3Vice names them. Which slot is
// which of the HUD's amounts is still to be checked in the game (debug = 1 logs each).
constexpr std::uint32_t kCurrencyCash = 0x7C407083;
constexpr std::uint32_t kCashSlots[4] = {
    0x96F2DE61, // pocket
    0x545AA73A, // wallet
    0x3CC9BCDC, // bank
    0xA1768710, // safe
};

// Whether the function's first bytes are the 1.0.2.1 ones.
inline bool matches(const pe::Image& image, const Function& f)
{
    return image.ok(f.rva, f.length) && pe::fnv1a64(image.bytes + f.rva, f.length) == f.head;
}

// Each function's first 1.0.2.1 bytes (64, or as many as its hash covers when that is more), from
// tools/engine_bytes.py, for when its hash does not match: another mod's hook may have written a jump
// over a few of them (VISE puts one 25 bytes into find_text) and left the rest the 1.0.2.1 code.
struct Original {
    std::uint32_t rva;
    std::uint32_t size;
    const char* bytes;
};
constexpr Original kOriginal[] = {
    {0x050AB0D0, 64, // get_ped_inventory
        "\x48\x83\xEC\x28\xE8\x17\x00\x00\x00\x48\x85\xC0\x74\x09\x48\x8B\x40\x18\x48\x83\xC4\x28\xC3\x31\xC0\xEB\xF7\xCC\xCC\xCC\xCC\xCC\x89\xC8\x25\x00\x00\x3E\x00\x3D\x00\x00\x06\x00\x75\x3A\x81\xE1\xFF\xFF\x01\x00\x0F\xAF\x0D\xC1\x3D\xB1\x05\x48\x8B\x05\xC6\x3D"},
    {0x00B1EF00, 64, // inv_get_currency_balance
        "\x56\x57\x53\x48\x81\xEC\xA0\x00\x00\x00\x48\x89\xCE\x89\x54\x24\x2C\x48\xC7\x44\x24\x30\x00\x00\x00\x00\x44\x89\xC7\x8B\x49\x0C\x48\x8B\x56\x10\xE8\x47\xA3\x60\xFF\x85\xC0\x74\x71\x89\xF9\xE8\x0C\x9E\x81\x02\x48\x85\xC0\x74\x65\x48\x8D\x7C\x24\x47\x48\x83"},
    {0x0289E1E0, 64, // get_active_mission_hash
        "\x56\x57\x48\x83\xEC\x38\x48\x8D\x7C\x24\x2C\xBA\x0C\x5A\x2D\x70\x45\x31\xC0\x41\xB9\x8B\x02\x09\xD6\x31\xF6\x48\x89\xF9\xE8\xCD\x25\x8E\xFD\xE8\xD8\x7A\x83\xFE\x84\xC0\xB8\xFE\xEF\x5E\x5B\xB9\xE1\xDF\x4E\x99\x0F\x45\xC8\x89\x4F\x08\x48\x89\xF9\xE8\xEE\x23"},
    {0x04F7B6A0, 64, // is_game_paused
        "\x80\x3D\xD1\xAB\x4C\x02\x00\x0F\x95\xC0\xC3\xCC\xCC\xCC\xCC\xCC\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x81\xEC\x88\x02\x00\x00\xC5\xF8\x29\xB4\x24\x70\x02\x00\x00\x48\x8B\x41\x08\x48\x89\xCF\x89\xD3\x48\x83\xE0\xF0\x8B\x88\x9C\x00\x00\x00\x48"},
    {0x00CA3610, 64, // stat_id_get_int
        "\x56\x48\x83\xEC\x20\x48\x89\xCE\x48\x8B\x0D\x79\xF9\xC7\x09\x48\x8B\x01\xFF\x50\x40\x48\x8B\x08\x48\x89\xF2\x4C\x8B\x41\x60\x48\x89\xC1\x48\x83\xC4\x20\x5E\x49\xFF\xE0\xCC\xCC\xCC\xCC\xCC\xCC\x48\x83\xEC\x38\x44\x8B\x42\x08\x48\x8D\x44\x24\x28\x48\x8B\x0D"},
    {0x04C07EA0, 64, // get_player_radio_station_index
        "\x48\x83\xEC\x28\x48\x8B\x0D\x4D\x4F\xF5\x05\xE8\x50\xF3\x51\xFB\x48\x85\xC0\x74\x13\x48\x8B\x0D\x3C\x4F\xF5\x05\x48\x89\xC2\x48\x83\xC4\x28\xE9\x28\xA1\xBE\xFC\xB8\xFF\x00\x00\x00\x48\x83\xC4\x28\xC3\xCC\xCC\xCC\xCC\xCC\xCC\xCC\xCC\xCC\xCC\xCC\xCC\xCC\xCC"},
    {0x05103000, 64, // radio_station_track
        "\xE9\x2B\x00\x00\x00\xCC\xCC\xCC\xCC\xCC\xCC\xCC\xCC\xCC\xCC\xCC\x48\x83\xEC\x28\xE8\x27\xDE\x13\xFB\x48\x85\xC0\x74\x0C\x48\x8B\x80\xC0\x01\x00\x00\x48\x83\xC4\x28\xC3\x31\xC0\xEB\xF7\xCC\xCC\x56\x48\x83\xEC\x30\x8B\x05\xF1\x5A\xD0\x01\x65\x48\x8B\x14\x25"},
    {0x04C0BC70, 64, // radio_song_label
        "\x56\x57\x48\x83\xEC\x38\x48\x89\xCE\x48\x85\xD2\x74\x1C\x48\x89\xD1\x48\x89\xD7\xE8\xA7\x6F\x85\xFD\x85\xC0\x74\x0D\x48\x89\xF9\xE8\x9B\x6F\x85\xFD\x83\xF8\x01\x75\x0D\xC7\x06\x00\x00\x00\x00\x48\x83\xC4\x38\x5F\x5E\xC3\x48\x89\xF9\xE8\x81\x6F\x85\xFD\x48"},
    {0x04C0BDA0, 64, // radio_artist_label
        "\x56\x57\x48\x83\xEC\x38\x48\x89\xCE\x48\x85\xD2\x74\x1C\x48\x89\xD1\x48\x89\xD7\xE8\x77\x6E\x85\xFD\x85\xC0\x74\x0D\x48\x89\xF9\xE8\x6B\x6E\x85\xFD\x83\xF8\x01\x75\x0D\xC7\x06\x00\x00\x00\x00\x48\x83\xC4\x38\x5F\x5E\xC3\x48\x89\xF9\xE8\x51\x6E\x85\xFD\x48"},
    {0x037580D0, 96, // find_text
        "\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x83\xEC\x78\xC5\xF9\x7F\x74\x24\x60\x4C\x89\xCE\x44\x89\xC5\x89\xD3\x48\x89\xCF\x4D\x85\xC9\x74\x08\x48\x89\xF1\xE8\xB2\xB0\x25\xFD\x44\x8B\x37\x44\x8B\x7F\x04\x44\x89\xF1\x44\x89\xFA\xE8\x90\x1D\xC9\x01\x84\xC0\x75\x11\x4C\x8B\x35\xBD\xC3\x3E\x07\x4D\x89\xF7\x4C\x89\x37\x49\xC1\xEF\x20\x44\x89\xF1\x44\x89\xFA\xE8\x70\x1D\xC9\x01"},
};

// Whether the function is the 1.0.2.1 code with other mods' hooks in it: every byte that differs is in a
// jump they wrote (or its padding), and at least 32 others are the same. The game calls it through those
// hooks, so the mod can too.
inline bool matches_hooked(const pe::Image& image, const Function& f)
{
    for (const Original& o : kOriginal)
        if (o.rva == f.rva)
            return image.ok(o.rva, o.size) &&
                   hook::only_hooks_differ(image.bytes + o.rva, reinterpret_cast<const std::uint8_t*>(o.bytes), o.size, 32);
    return false;
}

} // namespace nrp::engine_table
