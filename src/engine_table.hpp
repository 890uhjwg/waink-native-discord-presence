// Engine functions and globals of game build 1.0.2.1 that no script native reads: cash, the active
// mission, the pause flag, the song on the radio. The cash, mission and pause addresses are x3Vice's
// (config/rvas.json, MIT); each function's first bytes were hashed from the 1.0.2.1 exe, so a different
// build, or one of them already hooked by another mod, is refused rather than called.
#pragma once

#include <cstdint>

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

} // namespace nrp::engine_table
