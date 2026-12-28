#include "engine.hpp"

#include <windows.h>

#include <atomic>
#include <cstring>
#include <string>

#include "engine_table.hpp"
#include "podcasts.hpp"
#include "log.hpp"
#include "natives.hpp"

namespace nrp::engine {

namespace {

// Each experimental feature and the engine functions it calls (or whose bytes vouch for an address it
// reads). One that another mod has hooked turns off only the features that need it: VISE hooks the
// radio's and the text's, which leaves money, the mission, completion and the pause flag.
enum Feature { kMoney, kMission, kCompletion, kPauseFlag, kSong, kFeatures };
struct Needs {
    const char* name;
    engine_table::Function functions[5];
    int count;
};
const Needs kNeeds[kFeatures] = {
    {"money", {engine_table::kGetPedInventory, engine_table::kGetCurrencyBalance}, 2},
    {"mission", {engine_table::kGetActiveMission}, 1},
    {"completion", {engine_table::kStatIdGetInt}, 1},
    {"pause flag", {engine_table::kIsGamePaused}, 1},
    {"song", {engine_table::kGetPlayerRadioStation, engine_table::kStationTrack, engine_table::kSongLabel,
                 engine_table::kArtistLabel, engine_table::kFindText},
        5},
};
std::atomic<bool> g_on[kFeatures] = {}; // the pause flag is read by the Discord thread
bool on(Feature f) { return g_on[f].load(std::memory_order_relaxed); }

std::uintptr_t at(std::uint32_t rva) { return natives::title().base + rva; }

bool read_cash(std::int64_t* out)
{
    using GetInventory = std::uint64_t (*)(std::uint32_t);
    using GetBalance = std::int64_t (*)(std::uint64_t, std::uint32_t, std::uint32_t);
    __try {
        const std::uint64_t ped = *reinterpret_cast<const volatile std::uint64_t*>(at(engine_table::kLocalPlayerPed));
        if (ped < 0x10000)
            return false;
        const std::uint32_t entity = *reinterpret_cast<const volatile std::uint32_t*>(ped + engine_table::kPedEntityId);
        const std::uint64_t inventory = reinterpret_cast<GetInventory>(at(engine_table::kGetPedInventory.rva))(entity);
        if (inventory < 0x10000)
            return false;
        const auto balance = reinterpret_cast<GetBalance>(at(engine_table::kGetCurrencyBalance.rva));
        for (int i = 0; i < 4; ++i)
            out[i] = balance(inventory, engine_table::kCurrencyCash, engine_table::kCashSlots[i]);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool read_mission(std::uint32_t* out)
{
    __try {
        *out = reinterpret_cast<std::uint32_t (*)()>(at(engine_table::kGetActiveMission.rva))();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// A stat object from the stats interface's map, or 0. Memory reads only.
std::uintptr_t find_stat(std::uint32_t base, std::uint32_t perm, std::uint32_t prefix)
{
    __try {
        const std::uintptr_t iface = *reinterpret_cast<const volatile std::uint64_t*>(at(engine_table::kStatsInterface));
        if (iface < 0x10000)
            return 0;
        const std::uint32_t groups = *reinterpret_cast<const volatile std::uint32_t*>(iface + 8 + 0x10);
        const std::uintptr_t first = *reinterpret_cast<const volatile std::uint64_t*>(iface + 8 + 0x18);
        if (!groups || groups > (1u << 20) || first < 0x10000)
            return 0;
        for (std::uint32_t g = 0; g < groups; ++g) {
            const auto* group = reinterpret_cast<const volatile std::uint8_t*>(first + std::uintptr_t{g} * 0x190);
            for (int i = 0; i < 16; ++i) {
                if (group[i] & 0x80)
                    continue; // empty or deleted
                const auto* slot = reinterpret_cast<const volatile std::uint32_t*>(group + 0x10 + i * 0x18);
                if (slot[0] == base && slot[1] == perm && slot[2] == prefix)
                    return static_cast<std::uintptr_t>(*reinterpret_cast<const volatile std::uint64_t*>(slot + 4));
            }
        }
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

// A float stat's value, when `object` is still that stat.
bool read_float_stat(std::uintptr_t object, std::uint32_t base, std::uint32_t perm, std::uint32_t prefix, float* out)
{
    __try {
        const auto* id = reinterpret_cast<const volatile std::uint32_t*>(object + 8);
        if (id[0] != base || id[1] != perm || id[2] != prefix)
            return false;
        const std::uintptr_t field = object + 0x18;
        const std::uint32_t bits = *reinterpret_cast<const volatile std::uint32_t*>(field) ^ static_cast<std::uint32_t>(field);
        float value;
        std::memcpy(&value, &bits, sizeof value);
        if (!(value >= 0.0f && value <= 100.0f))
            return false;
        *out = value;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

std::uintptr_t g_progress_shown = 0, g_progress_base = 0;
ULONGLONG g_progress_scanned = 0;

// The game's recursive lock (the natives' lock is one): the owner's thread id is the high half of its
// first qword, its depth at +16.
std::uint32_t held_depth(std::uintptr_t lock)
{
    const auto* l = reinterpret_cast<const volatile std::uint32_t*>(lock);
    return l[1] == GetCurrentThreadId() ? l[4] : 0;
}

struct SongText {
    char title[256];
    char artist[256];
    std::uint32_t labels[2];
};

void copy_text(char* to, std::size_t size, const char* from)
{
    std::size_t n = 0;
    while (n + 1 < size && from[n])
        ++n;
    while (n > 0 && from[n] && (static_cast<unsigned char>(from[n]) & 0xC0) == 0x80) // cut on a character
        --n;
    std::memcpy(to, from, n);
    to[n] = 0;
}

bool g_song_faulted = false;

bool read_song(int slot, std::uint32_t station, SongText* out)
{
    using Track = std::uint64_t (*)(std::uint64_t);
    using Label = void (*)(std::uint32_t*, std::uint64_t);
    using Find = std::uint64_t (*)(std::uint32_t*, std::uint32_t, bool, void*);
    using LockFn = void (*)(std::uintptr_t);
    const pe::Lock& natives_lock = natives::lock();
    const std::uintptr_t nlock = at(natives_lock.lock), tlock = at(engine_table::kTextLock);
    const auto acquire = reinterpret_cast<LockFn>(at(natives_lock.acquire));
    const auto release = reinterpret_cast<LockFn>(at(natives_lock.release));
    const std::uint32_t ndepth = held_depth(nlock), tdepth = held_depth(tlock);
    out->title[0] = out->artist[0] = 0;
    out->labels[0] = out->labels[1] = 0;
    __try {
        const std::uint64_t manager = *reinterpret_cast<const volatile std::uint64_t*>(at(engine_table::kRadioManager));
        if (manager < 0x10000)
            return false;
        const std::uint32_t count = *reinterpret_cast<const volatile std::uint32_t*>(manager + engine_table::kRadioStationCount);
        if (slot < 0 || count > 1024 || static_cast<std::uint32_t>(slot) >= count)
            return false;
        const std::uint64_t p = *reinterpret_cast<const volatile std::uint64_t*>(manager + engine_table::kRadioStations + static_cast<std::uint64_t>(slot) * 8);
        if (p < 0x10000)
            return false;
        const std::uint64_t info = *reinterpret_cast<const volatile std::uint64_t*>(p + engine_table::kStationInfo);
        if (info < 0x10000 || *reinterpret_cast<const volatile std::uint32_t*>(info + engine_table::kStationInfoName) != station)
            return false;
        std::uint32_t* labels = out->labels;
        acquire(nlock);
        if (const std::uint64_t track = reinterpret_cast<Track>(at(engine_table::kStationTrack.rva))(p)) {
            reinterpret_cast<Label>(at(engine_table::kSongLabel.rva))(&labels[0], track);
            reinterpret_cast<Label>(at(engine_table::kArtistLabel.rva))(&labels[1], track);
            // A podcast episode whose track has no markers (Fuck, Marry, Murder's): its sound names it.
            const std::uint64_t sound = *reinterpret_cast<const volatile std::uint64_t*>(track + engine_table::kTrackSound);
            if (!labels[0] && !labels[1] && sound >= 0x10000)
                if (const int episode = podcasts::label(*reinterpret_cast<const volatile std::uint32_t*>(sound + engine_table::kSoundName))) {
                    labels[0] = podcasts::label_hash(episode, 'S');
                    labels[1] = podcasts::label_hash(episode, 'A');
                }
        }
        if (labels[0] || labels[1]) {
            acquire(tlock);
            for (int i = 0; i < 2; ++i) {
                if (!labels[i])
                    continue;
                std::uint32_t state[2] = {0, 0xFFFFFFFFu};
                const std::uint64_t entry = reinterpret_cast<Find>(at(engine_table::kFindText.rva))(state, labels[i], true, nullptr);
                if (entry < 0x10000 || *reinterpret_cast<const volatile std::uint64_t*>(entry) != at(engine_table::kTextEntryVtable))
                    continue;
                const char* text = *reinterpret_cast<const char* const volatile*>(entry + engine_table::kTextEntryText);
                if (text)
                    copy_text(i == 0 ? out->title : out->artist, sizeof out->title, text);
            }
            release(tlock);
        }
        release(nlock);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // Give back what this read took, so neither the scripts nor the text stop.
        for (int i = 0; i < 16 && held_depth(tlock) > tdepth; ++i)
            release(tlock);
        for (int i = 0; i < 16 && held_depth(nlock) > ndepth; ++i)
            release(nlock);
        g_song_faulted = true;
        return false;
    }
}

bool read_paused(bool* out)
{
    __try {
        *out = *reinterpret_cast<const volatile std::uint8_t*>(at(engine_table::kGamePaused)) != 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

} // namespace

bool init()
{
    const pe::Image& image = natives::image();
    // Each function once: the 1.0.2.1 bytes, the 1.0.2.1 code with another mod's hook in it, or neither.
    auto usable = [&](const engine_table::Function& f) {
        return engine_table::matches(image, f) || engine_table::matches_hooked(image, f);
    };
    for (const auto& f : engine_table::kAll) {
        if (engine_table::matches(image, f))
            continue;
        if (engine_table::matches_hooked(image, f)) {
            NRP_LOG("engine: %s has another mod's hook in it, around the 1.0.2.1 code: called through the hook, as the game calls it",
                f.name);
            continue;
        }
        std::string lost;
        for (const Needs& n : kNeeds)
            for (int i = 0; i < n.count; ++i)
                if (n.functions[i].rva == f.rva)
                    lost += std::string(lost.empty() ? "" : ", ") + n.name;
        NRP_LOG("engine: %s is not the 1.0.2.1 code (another build, or changed by another mod): no %s", f.name, lost.c_str());
    }
    std::string in_use, off;
    int count = 0;
    for (int f = 0; f < kFeatures; ++f) {
        bool all = true;
        for (int i = 0; i < kNeeds[f].count; ++i)
            all = all && usable(kNeeds[f].functions[i]);
        g_on[f].store(all, std::memory_order_relaxed);
        std::string& to = all ? in_use : off;
        to += std::string(to.empty() ? "" : ", ") + kNeeds[f].name;
        count += all;
    }
    if (count == kFeatures)
        NRP_LOG("engine: build 1.0.2.1's cash, mission, stats, radio and pause functions are in place");
    else if (count)
        NRP_LOG("engine: in use: %s; off: %s", in_use.c_str(), off.c_str());
    else
        NRP_LOG("engine: not build 1.0.2.1: no money, mission, completion, song or pause flag");
    return count > 0;
}

bool ready()
{
    for (int f = 0; f < kFeatures; ++f)
        if (on(static_cast<Feature>(f)))
            return true;
    return false;
}

bool paused(bool& out) { return on(kPauseFlag) && read_paused(&out); }

bool cash(std::int64_t out[4]) { return on(kMoney) && read_cash(out); }

bool mission(std::uint32_t& out) { return on(kMission) && read_mission(&out); }

bool song(int slot, std::uint32_t station, std::string& title, std::string& artist, std::uint32_t labels[2])
{
    if (!on(kSong) || g_song_faulted)
        return false;
    SongText text;
    const bool ok = read_song(slot, station, &text);
    if (!ok && g_song_faulted) {
        NRP_LOG("engine: reading the radio's song faulted: it is not read again");
        return false;
    }
    title = text.title;
    artist = text.artist;
    labels[0] = text.labels[0];
    labels[1] = text.labels[1];
    return ok;
}

bool progress(float& shown, float& base)
{
    using namespace engine_table;
    if (!on(kCompletion))
        return false;
    if (g_progress_shown && read_float_stat(g_progress_shown, kStatTotalProgress, kStatProgressShown, kStatPrefixSinglePlayer, &shown)) {
        if (!g_progress_base || !read_float_stat(g_progress_base, kStatTotalProgress, 0, kStatPrefixSinglePlayer, &base))
            base = 0.0f;
        return true;
    }
    // Not found yet, or the stat moved: look it up again, at most every ten seconds.
    const ULONGLONG now = GetTickCount64();
    if (g_progress_scanned && now - g_progress_scanned < 10000)
        return false;
    g_progress_scanned = now;
    g_progress_shown = find_stat(kStatTotalProgress, kStatProgressShown, kStatPrefixSinglePlayer);
    g_progress_base = find_stat(kStatTotalProgress, 0, kStatPrefixSinglePlayer);
    if (!g_progress_shown)
        return false;
    NRP_LOG("engine: found the completion stat");
    return read_float_stat(g_progress_shown, kStatTotalProgress, kStatProgressShown, kStatPrefixSinglePlayer, &shown);
}

} // namespace nrp::engine
