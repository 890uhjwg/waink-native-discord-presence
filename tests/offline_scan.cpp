// The parts that read the title, run on its exe from disk:
//   offline_scan <game folder>\game_scarlett_master.exe
// The handler scan must agree with the handler addresses Alexr03's x3 mods hardcode for build
// 1.0.2.1, the lock finder with their lock, every native this mod calls or detours must be there,
// the detour must be able to move each tick native's first instructions, and the engine table's
// functions must have the bytes it expects.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "engine_table.hpp"
#include "hook.hpp"
#include "pe_scan.hpp"
#include "weather_table.hpp"

namespace {

int g_failed = 0;

void check(bool ok, const char* what)
{
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        ++g_failed;
}

std::vector<std::uint8_t> map_image(const char* path)
{
    std::ifstream file(path, std::ios::binary);
    std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (data.size() < 0x400)
        return {};
    auto u32 = [&](std::size_t at) { std::uint32_t v; std::memcpy(&v, data.data() + at, 4); return v; };
    auto u16 = [&](std::size_t at) { std::uint16_t v; std::memcpy(&v, data.data() + at, 2); return v; };
    const std::size_t nt = u32(0x3C), optional = nt + 24;
    std::vector<std::uint8_t> image(u32(optional + 56), 0);
    const std::size_t headers = u32(optional + 60);
    std::memcpy(image.data(), data.data(), headers);
    const std::size_t sections = u16(nt + 6), first = optional + u16(nt + 20);
    for (std::size_t s = 0; s < sections; ++s) {
        const std::size_t h = first + s * 40;
        const std::uint32_t virtual_size = u32(h + 8), va = u32(h + 12), raw_size = u32(h + 16), raw = u32(h + 20);
        const std::size_t n = std::min<std::size_t>(virtual_size, raw_size);
        if (raw + n <= data.size() && va + n <= image.size())
            std::memcpy(image.data() + va, data.data() + raw, n);
    }
    return image;
}

struct Known {
    const char* name;
    std::uint64_t hash;
    std::uint32_t rva; // as the x3 mods hardcode it; 0 = only has to be there
};

constexpr Known kKnown[] = {
    {"MISC::GET_GAME_TIMER", 0x582C0998B0981713, 0x03E85810},
    {"MISC::GET_FRAME_TIME", 0xEB31C3C7A18DFDD6, 0x03E85740},
    {"PLAYER::PLAYER_ID", 0xBE0F39BFDF49C015, 0x022D3120},
    {"PLAYER::PLAYER_PED_ID", 0x6471F11FF69D8A77, 0x04504480},
    {"ENTITY::DOES_ENTITY_EXIST", 0xD1F0E9882BD42914, 0x03C07510},
    {"ENTITY::GET_ENTITY_COORDS", 0x6C660BB25792A0F9, 0x03C09D00},
    {"ENTITY::GET_ENTITY_MODEL", 0x6DEF2C9A2589560C, 0x03C0A460},
    {"ENTITY::IS_ENTITY_DEAD", 0x18AFB44582A4E077, 0x03C0DDB0},
    {"PED::IS_PED_IN_ANY_VEHICLE", 0xE2DA35F466854298, 0x04BF5E90},
    {"MISC::GET_FRAME_COUNT", 0x030EFF3E882056A7, 0x03E85700},
    {"PLAYER::GET_PLAYER_INDEX", 0x26A8372BB81C7A4F, 0},
    {"PLAYER::VI_GET_PLAYER_CHARACTER_HASH", 0x6BB683FC651CCE47, 0},
    {"PLAYER::GET_PLAYER_WANTED_LEVEL", 0xF6740262543ACD06, 0},
    {"PLAYER::GET_MAX_WANTED_LEVEL", 0x1D4867B52FB3052E, 0},
    {"PLAYER::IS_PLAYER_DEAD", 0x98670C68D163C034, 0},
    {"DLC::GET_IS_LOADING_SCREEN_ACTIVE", 0x6F9A64F38E2B40A7, 0},
    {"STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS", 0xAD6886E212DF34E0, 0},
    {"CAM::IS_SCREEN_FADED_OUT", 0x20D007B80AB8D37F, 0},
    {"CLOCK::GET_CLOCK_HOURS", 0x3D4E6E6637D30DF7, 0},
    {"CLOCK::GET_CLOCK_MINUTES", 0x47DC2440B1E9DDCE, 0},
    {"MISC::_SHOULD_USE_24_HOUR_CLOCK", 0xCBA0BB22FE8830DF, 0},
    {"MISC::GET_CURR_WEATHER_STATE", 0xCBD0EB0DF539864D, 0},
    {"AUDIO::GET_PLAYER_RADIO_STATION_INDEX", 0x3F95236C1750883B, 0},
    {"AUDIO::GET_RADIO_STATION_NAME", 0xFB9357464D7135EA, 0},
    {"PED::GET_VEHICLE_PED_IS_USING", 0xE5D157829F6B52FE, 0x04BF5050},
    {"ENTITY::GET_ENTITY_SPEED", 0x5ACC207E04945AEF, 0x03C0A900},
    {"MISC::SHOULD_USE_METRIC_MEASUREMENTS", 0xFCB571B66B36854D, 0x03E92290},
    // On foot: at the handlers whose argument layouts game.cpp was written from.
    {"WEAPON::GET_CURRENT_PED_WEAPON", 0x465FE2ABC5781BB4, 0x04A82950},
    {"WEAPON::GET_SELECTED_PED_WEAPON", 0xA8FED2547BDA3A0F, 0x04A85C40},
    {"WEAPON::_GET_DEFAULT_UNARMED_WEAPON_HASH", 0x12D191DEF700EF66, 0x04A82C80},
    {"WEAPON::GET_WEAPONTYPE_GROUP", 0xAE6600DA1235EB35, 0x04A87C60},
    {"WEAPON::_IS_WEAPON_BINOCULARS", 0x895EAD2037ACDCF1, 0x04A8AFB0},
    {"WEAPON::_IS_WEAPON_A_FISHING_ROD", 0x1BBEF7CF5A536B85, 0x04A8ADD0},
    {"PED::IS_PED_SWIMMING", 0xED6A4B3D621CD89C, 0x04BD1AB0},
    {"PED::IS_PED_SWIMMING_UNDER_WATER", 0xAC66D0CB3FDB7965, 0x04BD1A30},
    {"PED::IS_PED_IN_PARACHUTE_FREE_FALL", 0xF0E3EDFF82317425, 0x04BD0BF0},
    {"PED::GET_PED_PARACHUTE_STATE", 0x833686498630267D, 0x04BCD4C0},
    {"MOBILE::_IS_CELL_CAM_ACTIVE_FOR_PED", 0xE2EB7E2EB1B8BA6C, 0x04C14130},
    {"PED::IS_PED_RUNNING_MOBILE_PHONE_TASK", 0x7D0DA88AD501AD08, 0x04BD18B0},
    {"PLAYER::IS_PLAYER_FREE_AIMING", 0xB41E31626C906982, 0x04503140},
    {"PED::_IS_PED_AIMING", 0x4A3021953243129D, 0x04BCFC60},
    {"TASK::_GET_SCENARIO_TYPE_OF_POINT_PED_IS_USING", 0xAA78625DD2FA8E44, 0x0445F1E0},
    {"PED::_GET_SCHEDULE_ACTIVITY_OF_PED", 0xCBF4A825090C5505, 0},
    {"PED::_IS_SPORTS_PED_ACTIVE", 0x9F0E5AAAC37EC2B4, 0},
    {"PLAYER::_GET_MINIGAME_INTERACTION_PROGRESS", 0x1B7E4CAC5E23FB0F, 0},
    {"TASK::_IS_PED_RUNNING_ITEM_USE_TASK", 0xB5664A396CABC709, 0x044C0860},
    {"PED::IS_PED_CLIMBING", 0xB74019DCAC1734B0, 0x04BCFF40},
    {"PED::_IS_PED_CLIMBING_LADDER", 0x4972AD4AA69BCBDB, 0x04BCFEC0},
    {"PED::IS_PED_VAULTING", 0x0A8CF4A1EE838F2E, 0x04BD1CD0},
    {"PED::IS_PED_JUMPING", 0xFF5F4068312543A6, 0x04BD0EA0},
    {"TASK::IS_PED_RUNNING", 0xE890D75D3AD79003, 0x044C1430},
    {"TASK::IS_PED_SPRINTING", 0xD3F03E97A81BA832, 0x044C14B0},
    {"PED::IS_PED_USING_ANY_SCENARIO", 0x7F07AEBCA854B5CF, 0x0445FC30},
    {"HUD::_UI_PROMPT_GET_ACTIVE_PROMPT_TEXT", 0x3F87DCBC45A6BB22, 0x0450AF20},
    {"PED::_IS_PED_LYING_DOWN", 0xDD4463DDB0170BA1, 0x04BD1020},
    {"PED::_GET_PED_INTERACTION_ENTITY", 0x277BE279758C4C86, 0x03C0BF10},
    {"ENTITY::_GET_ENTITY_ATTACHED_TO_PED_RIGHT_HAND", 0x562E4C2A72A20A2F, 0x03C09990},
    {"ENTITY::_GET_ENTITY_ATTACHED_TO_PED_LEFT_HAND", 0xECDA45FE2912BC38, 0x03C09920},
    {"ENTITY::GET_ENTITY_ATTACHED_TO", 0x75A99B7EA928EC77, 0x03C09A90},
    {"TASK::GET_ITEM_INTERACTION_STATE", 0x390A1492955C235D, 0x044BEF20},
    {"ENTITY::_IS_ENTITY_IN_ITEM_INTERACTION", 0xDEE7A3A2EA5A5AD9, 0x044C0250},
    {"PED::_GET_PED_HAS_ANY_CARRIED_ENTITY", 0x80307B0A1C8EFD21, 0x04BCC920},
    {"TASK::GET_IS_TASK_ACTIVE", 0x3855BEAA4F89FCCE, 0x044BEC30},
    {"PLAYER::_GET_STANDALONE_INTERACTION_ENTITY", 0x5C2CB31B3FF34ADB, 0x04501E10},
    {"PLAYER::IS_PLAYER_CONTROL_ON", 0xBF3072E0CFFAE89E, 0x04503000},
};

// The default tick natives (config.hpp), and the ones other mods detour, which they must not be.
constexpr std::uint64_t kTick[] = {0xE224B6D0A7FBE8EF, 0x6A8DA5B50C5DE432, 0x20D007B80AB8D37F};
constexpr std::uint64_t kTakenByOthers[] = {
    0x582C0998B0981713, 0xEB31C3C7A18DFDD6, 0x6F1311684178A291, // x3GPS
    0xBE0F39BFDF49C015, 0xD1F0E9882BD42914, 0x18AFB44582A4E077, 0x93551A734004CA67, 0x030EFF3E882056A7, 0x6C660BB25792A0F9, // x3QoL, x3Inferno, x3TV
    0x6471F11FF69D8A77, // PandaMart
};

} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::printf("usage: offline_scan <game_scarlett_master.exe>\n");
        return 2;
    }
    const std::vector<std::uint8_t> bytes = map_image(argv[1]);
    check(!bytes.empty(), "the exe maps");
    if (bytes.empty())
        return 1;
    const nrp::pe::Image image{bytes.data(), bytes.size(), nullptr};
    char line[256];

    const nrp::pe::Handlers handlers = nrp::pe::scan_handlers(image);
    std::snprintf(line, sizeof line, "%zu native handlers found (6829 expected for 1.0.2.1)", handlers.size());
    check(handlers.size() > 6000, line);
    for (const Known& k : kKnown) {
        const auto it = handlers.find(k.hash);
        if (k.rva)
            std::snprintf(line, sizeof line, "%-40s at 0x%08X, as x3 has it", k.name, it == handlers.end() ? 0 : it->second);
        else
            std::snprintf(line, sizeof line, "%-40s at 0x%08X", k.name, it == handlers.end() ? 0 : it->second);
        check(it != handlers.end() && (!k.rva || it->second == k.rva), line);
    }

    const nrp::pe::Lock lock = nrp::pe::find_lock(image, handlers);
    std::snprintf(line, sizeof line, "natives' lock 0x%X, acquire 0x%X, release 0x%X (%d votes); x3: 0xAAD44E0, 0x4B40, 0x4D9DAB0",
        lock.lock, lock.acquire, lock.release, lock.votes);
    check(lock.lock == 0xAAD44E0 && lock.acquire == 0x4B40 && lock.release == 0x4D9DAB0, line);

    for (const std::uint64_t hash : kTick) {
        const auto it = handlers.find(hash);
        const std::size_t n = it == handlers.end() ? 0 : nrp::hook::movable_length(bytes.data() + it->second);
        std::snprintf(line, sizeof line, "tick native 0x%016llX: %zu bytes to move", static_cast<unsigned long long>(hash), n);
        check(n >= 5, line);
        for (const std::uint64_t taken : kTakenByOthers)
            if (taken == hash)
                check(false, "  ...but another mod detours it");
    }
    std::size_t movable = 0;
    for (const auto& [hash, rva] : handlers)
        movable += nrp::hook::movable_length(bytes.data() + rva) >= 5;
    std::snprintf(line, sizeof line, "%zu of %zu handlers could be detoured", movable, handlers.size());
    check(movable * 10 >= handlers.size() * 9, line);

    for (const auto& f : nrp::engine_table::kAll) {
        std::snprintf(line, sizeof line, "engine %-26s at 0x%08X has the 1.0.2.1 bytes", f.name, f.rva);
        check(nrp::engine_table::matches(image, f), line);
    }
    // is_game_paused reads the pause flag the table names.
    std::int32_t disp;
    std::memcpy(&disp, bytes.data() + nrp::engine_table::kIsGamePaused.rva + 2, 4);
    std::snprintf(line, sizeof line, "is_game_paused reads 0x%X (pause flag 0x%X)", nrp::engine_table::kIsGamePaused.rva + 7 + disp,
        nrp::engine_table::kGamePaused);
    check(static_cast<std::uint32_t>(nrp::engine_table::kIsGamePaused.rva + 7 + disp) == nrp::engine_table::kGamePaused, line);
    // stat_id_get_int: push rsi; sub rsp,20h; mov rsi,rcx; mov rcx,[rip+disp] -> the stats interface.
    std::memcpy(&disp, bytes.data() + nrp::engine_table::kStatIdGetInt.rva + 11, 4);
    std::snprintf(line, sizeof line, "stat_id_get_int reads 0x%X (stats interface 0x%X)", nrp::engine_table::kStatIdGetInt.rva + 15 + disp,
        nrp::engine_table::kStatsInterface);
    check(static_cast<std::uint32_t>(nrp::engine_table::kStatIdGetInt.rva + 15 + disp) == nrp::engine_table::kStatsInterface, line);
    // get_player_radio_station_index: sub rsp,28h; mov rcx,[rip+disp] -> the radio manager.
    std::memcpy(&disp, bytes.data() + nrp::engine_table::kGetPlayerRadioStation.rva + 7, 4);
    std::snprintf(line, sizeof line, "get_player_radio_station_index reads 0x%X (radio manager 0x%X)",
        nrp::engine_table::kGetPlayerRadioStation.rva + 11 + disp, nrp::engine_table::kRadioManager);
    check(static_cast<std::uint32_t>(nrp::engine_table::kGetPlayerRadioStation.rva + 11 + disp) == nrp::engine_table::kRadioManager, line);
    // The song and artist label functions format "%dS" and "%dA" (lea rdx,[rip+disp]), as the
    // _FIND_ENTITY_RADIO_SONG_TEXT and _ARTIST_TEXT natives' engine functions do.
    const struct {
        const nrp::engine_table::Function* f;
        const char* format;
    } labels[] = {{&nrp::engine_table::kSongLabel, "%dS"}, {&nrp::engine_table::kArtistLabel, "%dA"}};
    for (const auto& l : labels) {
        std::string found;
        for (std::uint32_t at = l.f->rva; at + 7 <= l.f->rva + 0x80 && found.empty(); ++at) {
            if (bytes[at] != 0x48 || bytes[at + 1] != 0x8D || bytes[at + 2] != 0x15)
                continue;
            std::memcpy(&disp, bytes.data() + at + 3, 4);
            const std::uint32_t target = static_cast<std::uint32_t>(static_cast<std::int64_t>(at) + 7 + disp);
            if (target + 4 <= bytes.size())
                found.assign(reinterpret_cast<const char*>(bytes.data() + target), strnlen(reinterpret_cast<const char*>(bytes.data() + target), 4));
        }
        std::snprintf(line, sizeof line, "%s formats \"%s\" (\"%s\" expected)", l.f->name, found.c_str(), l.format);
        check(found == l.format, line);
    }
    // GET_CURRENT_TRACK_SOUND_NAME's engine function: mov rax,[rax+2F8h]; test rax,rax; je; mov edi,[rax+8].
    {
        const std::uint8_t sound[] = {0x48, 0x8B, 0x80, 0xF8, 0x02, 0x00, 0x00, 0x48, 0x85, 0xC0, 0x74, 0x03, 0x8B, 0x78, 0x08};
        const std::uint32_t at = nrp::engine_table::kSoundTrackName + 0x29;
        std::snprintf(line, sizeof line, "the track's sound at +0x%X, its name at +0x%X (read at 0x%X)", nrp::engine_table::kTrackSound,
            nrp::engine_table::kSoundName, at);
        check(at + sizeof sound <= bytes.size() && std::memcmp(bytes.data() + at, sound, sizeof sound) == 0 && sound[3] == (nrp::engine_table::kTrackSound & 0xFF) &&
                sound[4] == (nrp::engine_table::kTrackSound >> 8) && sound[14] == nrp::engine_table::kSoundName,
            line);
    }
    // The text entry's vtable holds code addresses (the exe's preferred base is 0x140000000).
    std::uint64_t slot0 = 0, slot1 = 0;
    std::memcpy(&slot0, bytes.data() + nrp::engine_table::kTextEntryVtable, 8);
    std::memcpy(&slot1, bytes.data() + nrp::engine_table::kTextEntryVtable + 8, 8);
    std::snprintf(line, sizeof line, "text entry vtable 0x%X: 0x%llX, 0x%llX", nrp::engine_table::kTextEntryVtable,
        static_cast<unsigned long long>(slot0), static_cast<unsigned long long>(slot1));
    check(slot0 == 0x143756740ull && slot1 == 0x143756770ull, line);

    // The weather table, found through GET_CURR_WEATHER_STATE's engine function.
    nrp::weather_table::Location weather;
    const auto curr = handlers.find(0xCBD0EB0DF539864D);
    const bool located = curr != handlers.end() && nrp::weather_table::locate(image, curr->second, weather);
    std::snprintf(line, sizeof line, "weather index at 0x%X, table pointer at 0x%X (0xAB46190, 0xAB45EB8 expected)", weather.index, weather.table);
    check(located && weather.index == 0xAB46190 && weather.table == 0xAB45EB8, line);

    // The IS_THIS_MODEL_A_... natives the mod tells vehicles apart with: each handler calls the lock's
    // acquire, then an engine function that compares the model's vehicle type (+0x1DC) as named here.
    struct ModelCheck {
        const char* what;
        std::uint64_t hash;
        std::vector<std::uint8_t> compare;
    };
    const ModelCheck model_checks[] = {
        {"helicopter (type 5)", 0x6241EB3F464A92E9, {0x83, 0xB8, 0xDC, 0x01, 0x00, 0x00, 0x05}},
        {"plane (type 1)", 0x535078529427C5E3, {0x83, 0xB8, 0xDC, 0x01, 0x00, 0x00, 0x01}},
        {"quad bike (type 2)", 0xEAFCEB0E8164EABF, {0x83, 0xB8, 0xDC, 0x01, 0x00, 0x00, 0x02}},
        {"bicycle (type 8)", 0xD7CA5AE9D45F5198, {0x83, 0xB8, 0xDC, 0x01, 0x00, 0x00, 0x08}},
        {"bike (types 7-8)", 0xDEDA33888CCE42E0, {0x8B, 0x80, 0xDC, 0x01, 0x00, 0x00, 0x83, 0xC0, 0xF9, 0x83, 0xF8, 0x02}},
        {"boat (types 9-11)", 0xA48BC4EA86630383, {0x8B, 0x80, 0xDC, 0x01, 0x00, 0x00, 0x83, 0xC0, 0xF7, 0x83, 0xF8, 0x03}},
        {"train (types 12-13)", 0x3E120E8B03F73707, {0x8B, 0x80, 0xDC, 0x01, 0x00, 0x00, 0x83, 0xE0, 0xFE, 0x83, 0xF8, 0x0C}},
    };
    for (const ModelCheck& m : model_checks) {
        const auto it = handlers.find(m.hash);
        std::uint32_t engine = 0;
        bool compares = false;
        if (it != handlers.end()) {
            for (std::uint32_t at = it->second; at + 5 <= it->second + 0x40 && !engine; ++at) {
                if (bytes[at] != 0xE8)
                    continue;
                std::int32_t rel;
                std::memcpy(&rel, bytes.data() + at + 1, 4);
                const std::uint32_t target = static_cast<std::uint32_t>(static_cast<std::int64_t>(at) + 5 + rel);
                if (target != lock.acquire && target + 0x60 <= bytes.size())
                    engine = target;
            }
            for (std::uint32_t at = engine; engine && at + m.compare.size() <= engine + 0x60 && !compares; ++at)
                compares = std::memcmp(bytes.data() + at, m.compare.data(), m.compare.size()) == 0;
        }
        std::snprintf(line, sizeof line, "model check %-20s 0x%016llX: handler 0x%08X, engine 0x%08X compares the vehicle type", m.what,
            static_cast<unsigned long long>(m.hash), it == handlers.end() ? 0 : it->second, engine);
        check(compares, line);
    }

    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
