#include "presence.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "joaat.hpp"
#include "missions.hpp"
#include "places.hpp"
#include "shorten.hpp"
#include "vehicles.hpp"

namespace nrp::presence {

namespace {

constexpr std::uint64_t kPausedAfterMs = 1500; // no script for this long: the game is paused
constexpr const char* kSeparator = " \xC2\xB7 "; // " · "

// Discord's own art for its "Grand Theft Auto VI" application (1445160676522856458).
constexpr const char* kCover = "https://cdn.discordapp.com/app-icons/1445160676522856458/0788ab1237f5801d9f72af6d34665327.png?size=512";
constexpr const char* kLogo = "https://cdn.discordapp.com/app-icons/1445160676522856458/251322eb2a778edc62ecce8d791e3701.png?size=512";

std::string label(const Config& config, const std::string& key)
{
    const auto it = config.labels.find(key);
    return it == config.labels.end() ? key : it->second;
}

std::string trim_separators(std::string s)
{
    const std::string sep = kSeparator;
    std::vector<std::string> parts;
    std::size_t at = 0;
    for (;;) {
        const std::size_t next = s.find(sep, at);
        parts.push_back(s.substr(at, next == std::string::npos ? std::string::npos : next - at));
        if (next == std::string::npos)
            break;
        at = next + sep.size();
    }
    std::string out;
    for (const std::string& part : parts) {
        const auto first = part.find_first_not_of(' ');
        if (first == std::string::npos)
            continue;
        const auto last = part.find_last_not_of(' ');
        if (!out.empty())
            out += sep;
        out += part.substr(first, last - first + 1);
    }
    return out;
}

// Whole " · " parts from the end are left out until the text fits; a part too long alone is cut and
// ends in "…". So a long line loses its last parts, never half of one.
std::string fit(const std::string& text, std::size_t bytes)
{
    if (text.size() <= bytes)
        return text;
    const std::string sep = kSeparator;
    std::string out = text;
    while (out.size() > bytes) {
        const std::size_t last = out.rfind(sep);
        if (last == std::string::npos)
            return clip(out, bytes - 3) + "\xE2\x80\xA6"; // …
        out.erase(last);
    }
    return out;
}

// Runs of spaces as one, and none at the ends: what a template leaves when a placeholder is empty.
std::string squeeze(const std::string& text)
{
    std::string out;
    for (const char c : text)
        if (c != ' ' || (!out.empty() && out.back() != ' '))
            out += c;
    while (!out.empty() && out.back() == ' ')
        out.pop_back();
    return out;
}

// The clock face nearest the time: on the hour U+1F550 (1:00) to U+1F55B (12:00), at half past
// U+1F55C (1:30) to U+1F567 (12:30).
std::string clock_face(int hour, int minute)
{
    int h = hour % 12;
    bool half = false;
    if (minute >= 45)
        h = (h + 1) % 12;
    else if (minute >= 15)
        half = true;
    const int index = (h == 0 ? 11 : h - 1) + (half ? 12 : 0);
    return std::string("\xF0\x9F\x95") + static_cast<char>(0x90 + index);
}

// The emoji for a weather type (the named one it is shown as); clear skies show the moon at night.
std::string weather_icon(std::uint32_t weather, bool night)
{
    struct Icon {
        const char* name;
        const char* day;
        const char* night;
    };
    static const Icon kIcons[] = {
        {"HIGHPRESSURE", "\xE2\x98\x80\xEF\xB8\x8F", "\xF0\x9F\x8C\x99"}, {"SUNNY", "\xE2\x98\x80\xEF\xB8\x8F", "\xF0\x9F\x8C\x99"}, {"CLEAR", "\xE2\x98\x80\xEF\xB8\x8F", "\xF0\x9F\x8C\x99"},
        {"EXTRASUNNY", "\xE2\x98\x80\xEF\xB8\x8F", "\xF0\x9F\x8C\x99"}, {"CLOUDS", "\xE2\x9B\x85", "\xE2\x98\x81\xEF\xB8\x8F"}, {"OVERCAST", "\xE2\x98\x81\xEF\xB8\x8F", "\xE2\x98\x81\xEF\xB8\x8F"},
        {"OVERCASTDARK", "\xE2\x98\x81\xEF\xB8\x8F", "\xE2\x98\x81\xEF\xB8\x8F"}, {"MISTY", "\xF0\x9F\x8C\xAB\xEF\xB8\x8F", "\xF0\x9F\x8C\xAB\xEF\xB8\x8F"}, {"FOG", "\xF0\x9F\x8C\xAB\xEF\xB8\x8F", "\xF0\x9F\x8C\xAB\xEF\xB8\x8F"},
        {"FOGGY", "\xF0\x9F\x8C\xAB\xEF\xB8\x8F", "\xF0\x9F\x8C\xAB\xEF\xB8\x8F"}, {"DRIZZLE", "\xF0\x9F\x8C\xA6\xEF\xB8\x8F", "\xF0\x9F\x8C\xA7\xEF\xB8\x8F"}, {"SHOWER", "\xF0\x9F\x8C\xA6\xEF\xB8\x8F", "\xF0\x9F\x8C\xA7\xEF\xB8\x8F"},
        {"RAIN", "\xF0\x9F\x8C\xA7\xEF\xB8\x8F", "\xF0\x9F\x8C\xA7\xEF\xB8\x8F"}, {"THUNDER", "\xE2\x9B\x88\xEF\xB8\x8F", "\xE2\x9B\x88\xEF\xB8\x8F"}, {"THUNDERSTORM", "\xE2\x9B\x88\xEF\xB8\x8F", "\xE2\x9B\x88\xEF\xB8\x8F"},
        {"TROPICALSTORM", "\xF0\x9F\x8C\x80", "\xF0\x9F\x8C\x80"}, {"HURRICANE", "\xF0\x9F\x8C\x80", "\xF0\x9F\x8C\x80"},
        {"HAIL", "\xF0\x9F\x8C\xA8\xEF\xB8\x8F", "\xF0\x9F\x8C\xA8\xEF\xB8\x8F"}, {"SANDSTORM", "\xF0\x9F\x8C\xAA\xEF\xB8\x8F", "\xF0\x9F\x8C\xAA\xEF\xB8\x8F"},
    };
    for (const Icon& i : kIcons)
        if (joaat(i.name) == weather)
            return night ? i.night : i.day;
    return {};
}

// Discord refuses text shorter than two characters, and longer than 128.
std::string discord_text(const std::string& s)
{
    std::string t = fit(s, 128);
    return t.size() < 2 ? std::string() : t;
}

} // namespace

// Scenarios the game puts the player in on sitting down, seen in the game: a chair, a sofa.
bool is_seat(std::uint32_t scenario)
{
    return scenario == 0x892A5018 || scenario == 0x40AE8C07;
}

// The scenario the game puts the player in, asleep in bed (as it showed on waking up at home).
bool is_bed(std::uint32_t scenario)
{
    return scenario == 0x978F91CC;
}

// At a TV the game's prompt reads "TV (Megamundo)": the channel is what is in the brackets.
std::string tv_channel(const std::string& prompt)
{
    if (prompt.size() < 6 || prompt.compare(0, 4, "TV (") != 0 || prompt.back() != ')')
        return {};
    return prompt.substr(4, prompt.size() - 5);
}

std::string activity_key(const Inputs& in)
{
    if (!in.last_script_call)
        return "menus"; // no script has run yet: the title screen, or the first load
    const bool scripts_stopped = in.now - in.last_script_call > kPausedAfterMs;
    if (in.paused_known && in.paused)
        return "paused";
    if (scripts_stopped)
        return in.snapshot.loading || in.snapshot.faded_out ? "loading" : "paused";
    if (!in.snapshot.player)
        return "menus";
    if (in.snapshot.dead)
        return "wasted";
    if (in.snapshot.loading)
        return "loading";
    if (in.snapshot.gaming)
        return "gaming";
    if (!in.snapshot.in_vehicle) {
        const Snapshot& s = in.snapshot;
        if (s.free_fall)
            return "skydiving";
        if (s.parachute == 1 || s.parachute == 2)
            return "parachuting";
        if (s.underwater)
            return "diving";
        if (s.swimming)
            return "swimming";
        if (s.climbing)
            return "climbing";
        if (s.phone_camera)
            return "camera";
        if (s.fishing_rod)
            return "fishing";
        if (s.binoculars)
            return "binoculars";
        if (s.working_out)
            return "working_out";
        if (s.weapon)
            return "armed";
        if (s.on_phone)
            return "phone";
        if (!tv_channel(s.prompt).empty())
            return "tv";
        if (s.lying || is_bed(s.scenario))
            return "sleeping";
        if (is_seat(s.scenario))
            return "sitting";
        if (s.sprinting)
            return "sprinting";
        if (s.running)
            return "running";
        return "on_foot";
    }
    switch (in.snapshot.vehicle_kind) {
    case VehicleKind::plane:
    case VehicleKind::helicopter: return "flying";
    case VehicleKind::boat: return "boating";
    case VehicleKind::motorbike:
    case VehicleKind::quad_bike: return "riding";
    case VehicleKind::bicycle: return "cycling";
    case VehicleKind::train: return "on_train";
    default: return "driving";
    }
}

std::string fill(const std::string& tmpl, const std::map<std::string, std::string>& values)
{
    std::string out;
    for (std::size_t i = 0; i < tmpl.size();) {
        if (tmpl[i] == '{') {
            const std::size_t close = tmpl.find('}', i);
            if (close != std::string::npos) {
                const auto it = values.find(tmpl.substr(i + 1, close - i - 1));
                if (it != values.end())
                    out += it->second;
                i = close + 1;
                continue;
            }
        }
        out += tmpl[i++];
    }
    return trim_separators(out);
}

std::string stars(int level, int total)
{
    std::string s;
    for (int i = 0; i < total; ++i)
        s += i < level ? "\xE2\x98\x85" : "\xE2\x98\x86"; // ★ ☆
    return s;
}

std::string dollars(std::int64_t amount)
{
    const bool negative = amount < 0;
    std::string digits = std::to_string(negative ? -amount : amount);
    for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3)
        digits.insert(static_cast<std::size_t>(i), ",");
    return (negative ? "-$" : "$") + digits;
}

std::string clip(const std::string& text, std::size_t bytes)
{
    if (text.size() <= bytes)
        return text;
    std::size_t cut = bytes;
    while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) // a continuation byte
        --cut;
    return text.substr(0, cut);
}

std::string image(const std::string& setting)
{
    if (setting == "cover")
        return kCover;
    if (setting == "logo")
        return kLogo;
    return setting;
}

std::string clock(int hour, int minute, bool h24)
{
    char text[16];
    if (h24)
        std::snprintf(text, sizeof text, "%02d:%02d", hour, minute);
    else
        std::snprintf(text, sizeof text, "%d:%02d %s", hour % 12 == 0 ? 12 : hour % 12, minute, hour < 12 ? "am" : "pm");
    return text;
}

Activity build(const Inputs& in, const Config& config, bool coarse)
{
    const Snapshot& s = in.snapshot;
    const std::string key = activity_key(in);
    const bool live = key != "menus" && key != "paused" && key != "loading"; // the snapshot is current

    std::map<std::string, std::string> v;
    v["activity"] = label(config, key);
    if (s.player) {
        const auto who = config.characters.find(s.character);
        if (who != config.characters.end())
            v["character"] = who->second;
    }
    if (s.player && s.wanted > 0) {
        const int level = s.wanted > config.wanted_stars ? config.wanted_stars : s.wanted;
        v["wanted_level"] = std::to_string(s.wanted);
        v["wanted"] = fill(config.wanted_format, {{"stars", stars(level, config.wanted_stars)}, {"level", std::to_string(s.wanted)}});
    }
    if (!coarse && s.clock_read) {
        const bool h24 = config.time_format == "24h" || (config.time_format != "12h" && s.clock_24h);
        v["time"] = clock(s.hour, s.minute, h24);
        v["time_icon"] = clock_face(s.hour, s.minute);
        v["hour"] = std::to_string(s.hour);
        v["minute"] = (s.minute < 10 ? "0" : "") + std::to_string(s.minute);
    }
    if (s.weather_read && in.weather) {
        if (const auto it = config.weather.find(in.weather); it != config.weather.end()) {
            v["weather"] = it->second;
            v["weather_icon"] = weather_icon(in.weather, s.clock_read && (s.hour >= 20 || s.hour < 6));
        }
    }
    if (!coarse && s.temperature_read) {
        const bool c = config.temperature_units == "c" || (config.temperature_units != "f" && s.metric_temperature);
        const std::string number = std::to_string(static_cast<int>(std::lround(c ? s.temperature : s.temperature * 1.8f + 32.0f)));
        v["temperature_value"] = number;
        v["temperature"] = fill(config.temperature_format, {{"temperature", number}, {"unit", c ? "\xC2\xB0" "C" : "\xC2\xB0" "F"}});
    }
    if (live && s.radio_read && s.radio) {
        if (const auto it = config.radio.find(s.radio); it != config.radio.end() && !it->second.empty()) {
            v["station"] = it->second;
            // The song only with [experimental] song = 1 (debug = 1 reads it too, for the log).
            const bool song_on = config.song && s.song_read;
            const std::string title_full = song_on ? s.title : std::string(), artist_full = song_on ? s.artist : std::string();
            std::string title = title_full, artist = artist_full;
            if (config.short_songs) {
                title = shorten::title(title, config.title_max > 0 ? static_cast<std::size_t>(config.title_max) : 0);
                artist = shorten::artist(artist, config.artist_case != "as_is");
            }
            // [songs] and [artists] name what the rules do not shorten well.
            auto lower = [](std::string t) {
                for (char& c : t)
                    if (c >= 'A' && c <= 'Z')
                        c = static_cast<char>(c - 'A' + 'a');
                return t;
            };
            if (const auto named = config.song_names.find(lower(title_full)); !title_full.empty() && named != config.song_names.end())
                title = named->second;
            if (const auto named = config.artist_names.find(lower(artist_full)); !artist_full.empty() && named != config.artist_names.end())
                artist = named->second;
            v["title_full"] = title_full;
            v["artist_full"] = artist_full;
            std::string song = title.empty() ? artist : title;
            if (!title.empty() && !artist.empty())
                song = fill(config.song_format, {{"title", title}, {"artist", artist}, {"title_full", title_full}, {"artist_full", artist_full}});
            v["song"] = song;
            v["title"] = title;
            v["artist"] = artist;
            v["radio"] = fill(config.radio_format, {{"station", it->second}, {"song", song}, {"title", title}, {"artist", artist}, {"title_full", title_full}, {"artist_full", artist_full}});
        }
    }
    if (live && s.in_vehicle && s.vehicle_read) {
        std::string name;
        if (const auto it = config.vehicles.find(s.vehicle_model); it != config.vehicles.end())
            name = it->second;
        else if (const char* known = vehicles::find(s.vehicle_model))
            name = known;
        // Stopped (0 as the speed is shown): "Idling in Vapid '70 Ganado"; moving: "Driving Vapid '70 Ganado
        // at 54 mph". A train shows as "On a train" alone.
        const bool kmh = config.speed_units == "kmh" || (config.speed_units != "mph" && s.metric);
        const int rounded = static_cast<int>(std::lround(s.speed * (kmh ? 3.6f : 2.2369363f)));
        const bool train = key == "on_train";
        const bool idle = rounded == 0 && !train;
        const std::string action = idle ? label(config, "idling") : label(config, key);
        std::string speed;
        if (!coarse && !idle) {
            const std::string number = std::to_string(rounded);
            v["speed_value"] = number;
            speed = fill(config.speed_format, {{"speed", number}, {"unit", kmh ? "km/h" : "mph"}});
            v["speed"] = speed;
        }
        v["action"] = action;
        v["vehicle_name"] = name;
        v["vehicle"] = name;
        if (train)
            v["activity"] = action;
        else if (coarse) // compared, not shown: the speed is left out, idling or not is kept
            v["activity"] = action + (name.empty() ? "" : " " + name);
        else if (idle)
            v["activity"] = name.empty() ? action : squeeze(fill(config.idle_format, {{"activity", action}, {"vehicle", name}}));
        else
            v["activity"] = squeeze(fill(config.vehicle_format, {{"activity", action}, {"vehicle", name}, {"speed", speed}}));
    }
    if (config.progress && s.progress_read) {
        char exact[16];
        std::snprintf(exact, sizeof exact, "%.2f", s.progress);
        v["progress"] = fill(config.progress_format,
            {{"percent", std::to_string(static_cast<int>(std::lround(s.progress)))}, {"exact", exact}});
    }
    if (s.player && s.position_read) {
        if (const places::District* d = places::find(s.x, s.y)) {
            v["area"] = std::strcmp(d->district, "Other") == 0 ? "" : d->district;
            v["region"] = d->region;
            v["location"] = fill(config.location_format, {{"location", d->shown}, {"area", v["area"]}, {"region", d->region}});
        }
    }
    if (live && (key == "sitting" || key == "on_foot" || key == "sleeping" || key == "running" || key == "sprinting"))
        if (const auto it = config.scenarios.find(s.scenario); s.scenario && it != config.scenarios.end() && !it->second.empty())
            v["activity"] = it->second; // [scenarios]: the user's own name for this one
    if (live && key == "gaming" && !s.console_game.empty()) {
        v["game"] = s.console_game;
        v["activity"] = squeeze(fill(config.gaming_format, {{"activity", label(config, "gaming")}, {"game", s.console_game}}));
    }
    if (live && key == "tv") {
        const std::string channel = tv_channel(s.prompt);
        v["channel"] = channel;
        v["activity"] = squeeze(fill(config.tv_format, {{"activity", label(config, "tv")}, {"channel", channel}}));
    }
    if (live && key == "armed") {
        // "Brandishing a shotgun": the weapon's own name if [weapons] has it, else its group's.
        std::string name;
        if (const auto it = config.weapons.find(s.weapon); it != config.weapons.end())
            name = it->second;
        else if (const auto group = config.weapons.find(s.weapon_group); s.weapon_group && group != config.weapons.end())
            name = group->second;
        v["weapon"] = name;
        std::string lower_name = name;
        for (char& c : lower_name)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (name.empty())
            v["activity"] = label(config, "armed");
        else if (lower_name.find("flashlight") != std::string::npos || lower_name.find("torch") != std::string::npos)
            v["activity"] = label(config, "flashlight");
        else {
            const std::string action = label(config, "brandishing");
            v["action"] = action;
            v["activity"] = squeeze(fill(config.weapon_format, {{"activity", action}, {"action", action}, {"weapon", name}}));
        }
    }
    if (!coarse && live && s.fps > 0.5f && config.show_graphics) {
        const std::string fps = std::to_string(static_cast<int>(std::lround(s.fps)));
        const int multiplier = in.system.framegen_multiplier > 1 ? in.system.framegen_multiplier : 1;
        const std::string shown = std::to_string(static_cast<int>(std::lround(s.fps * static_cast<float>(multiplier))));
        v["fps_value"] = fps;
        v["fps"] = fill(config.fps_format, {{"fps", fps}, {"fps_output", shown}});
    }
    if (config.mission && s.mission_read) {
        if (const missions::Mission* m = missions::find(s.mission)) {
            v["mission_name"] = m->name;
            v["chapter"] = m->chapter ? "Chapter " + std::to_string(m->chapter) : "";
            v["mission"] = fill(config.mission_format, {{"mission", m->name}, {"chapter", v["chapter"]}});
        }
    }
    if (config.money && s.cash_read) {
        const std::map<std::string, std::string> cash = {
            {"pocket", dollars(s.cash[0])}, {"wallet", dollars(s.cash[1])}, {"bank", dollars(s.cash[2])},
            {"safe", dollars(s.cash[3])},   {"wallet_total", dollars(s.cash[1] + s.cash[2])},
        };
        v["money"] = fill(config.money_format, cash);
        v.insert(cash.begin(), cash.end());
    }
    const System& sys = in.system;
    if (config.show_runner) {
        v["runner"] = sys.runner_version.empty() ? sys.runner : sys.runner + " " + sys.runner_version;
        v["runner_name"] = sys.runner;
        v["runner_version"] = sys.runner_version;
    }
    if (config.show_graphics) {
        v["resolution"] = sys.resolution;
        v["preset"] = sys.preset;
        v["upscaler"] = sys.upscaler;
        v["framegen"] = sys.framegen;
    }

    Activity a;
    a.details = discord_text(fill(config.details, v));
    a.state = discord_text(fill(config.state, v));
    a.large_image = image(config.large_image);
    a.small_image = image(config.small_image);
    // Hover text needs its picture.
    if (!a.large_image.empty())
        a.large_text = discord_text(fill(config.large_text, v));
    if (!a.small_image.empty())
        a.small_text = discord_text(fill(config.small_text, v));
    if (config.elapsed)
        a.start = in.started;
    return a;
}

} // namespace nrp::presence
