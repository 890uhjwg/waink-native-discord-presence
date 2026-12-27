// What Discord is told: built from the snapshot, the runner and graphics info, and the settings.
// Pure functions, so the tests can run them.
#pragma once

#include <cstdint>
#include <map>
#include <string>

#include "config.hpp"
#include "snapshot.hpp"

namespace nrp {

// The runner and graphics settings, as found or as the settings file gives them. Empty = unknown.
struct System {
    std::string runner;
    std::string runner_version;
    std::string resolution;
    std::string preset;
    std::string upscaler;
    std::string framegen;
    int framegen_multiplier = 0; // 2 for "2x"; 0 = off or unknown
};

struct Activity {
    std::string details, state;
    std::string large_image, large_text, small_image, small_text;
    std::int64_t start = 0; // Unix seconds; 0 = none
    bool operator==(const Activity&) const = default;
};

struct Inputs {
    Snapshot snapshot;
    std::uint64_t now = 0;              // GetTickCount64()
    std::uint64_t last_script_call = 0; // tick::last_script_call()
    bool paused_known = false;          // the engine's pause flag could be read
    bool paused = false;
    System system;
    std::int64_t started = 0;           // Unix seconds the game started
    std::uint32_t weather = 0;          // the named weather type it is now (Config::weather's keys), 0 = unknown
};

namespace presence {

// The "{activity}" label key: menus, loading, paused, wasted, on_foot, or for a vehicle driving, flying,
// boating, riding (a motorbike or quad bike), cycling or on_train.
std::string activity_key(const Inputs& in);

// Fills a template: "{name}" is replaced by values[name] (unknown names by nothing), then the parts
// between " · " that are left empty are dropped, so "{a} · {b}" with an empty b is just a.
std::string fill(const std::string& tmpl, const std::map<std::string, std::string>& values);

std::string stars(int level, int total); // ★★★☆☆☆
std::string dollars(std::int64_t amount); // $1,234,567
std::string clock(int hour, int minute, bool h24); // "6:43 pm", "18:43"

// At most `bytes` bytes, cut at a whole UTF-8 character.
std::string clip(const std::string& text, std::size_t bytes);

// The large/small image setting as Discord takes it: "cover" and "logo" are Discord's own art for
// GTA VI, anything else is passed on (an asset key or a URL).
std::string image(const std::string& setting);

// `coarse` leaves out what changes all the time (the clock and the fps), to tell a change worth
// sending at once from one that can wait.
Activity build(const Inputs& in, const Config& config, bool coarse = false);

} // namespace presence

} // namespace nrp
