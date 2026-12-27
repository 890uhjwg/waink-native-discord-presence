#include "config.hpp"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "joaat.hpp"

namespace nrp {

namespace {

std::string trim(const std::string& s)
{
    const auto begin = s.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos)
        return {};
    const auto end = s.find_last_not_of(" \t\r\n");
    return s.substr(begin, end - begin + 1);
}

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// A value may be quoted to keep spaces at its ends.
std::string unquote(const std::string& v)
{
    if (v.size() >= 2 && v.front() == '"' && v.back() == '"')
        return v.substr(1, v.size() - 2);
    return v;
}

bool parse_u64(const std::string& text, std::uint64_t& out)
{
    const std::string t = trim(text);
    if (t.empty())
        return false;
    char* end = nullptr;
    out = std::strtoull(t.c_str(), &end, 0);
    return end && *end == '\0';
}

} // namespace

Ini Ini::parse(const std::string& text)
{
    Ini ini;
    std::string body = text;
    if (body.size() >= 3 && static_cast<unsigned char>(body[0]) == 0xEF && static_cast<unsigned char>(body[1]) == 0xBB &&
        static_cast<unsigned char>(body[2]) == 0xBF)
        body.erase(0, 3);
    std::istringstream lines(body);
    std::string line, section;
    while (std::getline(lines, line)) {
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#')
            continue;
        if (line.front() == '[' && line.back() == ']') {
            section = lower(trim(line.substr(1, line.size() - 2)));
            continue;
        }
        const auto equals = line.find('=');
        if (equals == std::string::npos)
            continue;
        ini.sections_[section][lower(trim(line.substr(0, equals)))] = unquote(trim(line.substr(equals + 1)));
    }
    return ini;
}

Ini Ini::load(const std::wstring& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
        return {};
    std::ostringstream text;
    text << file.rdbuf();
    return parse(text.str());
}

const std::string* Ini::find(const std::string& section, const std::string& key) const
{
    const auto s = sections_.find(lower(section));
    if (s == sections_.end())
        return nullptr;
    const auto k = s->second.find(lower(key));
    return k == s->second.end() ? nullptr : &k->second;
}

std::string Ini::get(const std::string& section, const std::string& key, const std::string& otherwise) const
{
    const std::string* v = find(section, key);
    return v ? *v : otherwise;
}

int Ini::get_int(const std::string& section, const std::string& key, int otherwise) const
{
    const std::string* v = find(section, key);
    if (!v || v->empty())
        return otherwise;
    char* end = nullptr;
    const long n = std::strtol(v->c_str(), &end, 0);
    return end && *end == '\0' ? static_cast<int>(n) : otherwise;
}

bool Ini::get_bool(const std::string& section, const std::string& key, bool otherwise) const
{
    const std::string* v = find(section, key);
    if (!v)
        return otherwise;
    const std::string t = lower(*v);
    if (t == "1" || t == "true" || t == "yes" || t == "on")
        return true;
    if (t == "0" || t == "false" || t == "no" || t == "off")
        return false;
    return otherwise;
}

const std::map<std::string, std::string>* Ini::section(const std::string& name) const
{
    const auto s = sections_.find(lower(name));
    return s == sections_.end() ? nullptr : &s->second;
}

std::map<std::uint32_t, std::string> Config::default_weather()
{
    // The weather types of build 1.0.2.1 that have known names; the game's many variants of them are
    // named after the type they match (weather_table.hpp).
    static const char* const kNames[][2] = {
        {"HIGHPRESSURE", "Clear"},        {"SUNNY", "Sunny"},       {"CLEAR", "Clear"},       {"MISTY", "Misty"},
        {"FOG", "Fog"},                     {"FOGGY", "Foggy"},       {"CLOUDS", "Cloudy"},     {"OVERCAST", "Overcast"},
        {"OVERCASTDARK", "Overcast"},       {"DRIZZLE", "Drizzle"},   {"SHOWER", "Showers"},    {"RAIN", "Rain"},
        {"THUNDER", "Thunder"},             {"THUNDERSTORM", "Thunderstorm"}, {"TROPICALSTORM", "Tropical storm"},
        {"HURRICANE", "Hurricane"},         {"HAIL", "Hail"},         {"SANDSTORM", "Sandstorm"},
    };
    std::map<std::uint32_t, std::string> names;
    for (const auto& n : kNames)
        names[joaat(n[0])] = n[1];
    return names;
}

std::map<std::uint32_t, std::string> Config::default_weapons()
{
    // By group, so any weapon reads as its sort until it has a name of its own. The group names are the
    // game's (GROUP_RIFLE, GROUP_SHOTGUN, ... are in its memory); add a weapon's own name by its hash.
    return {
        {joaat("GROUP_PISTOL"), "a pistol"},       {joaat("GROUP_SMG"), "an SMG"},
        {joaat("GROUP_RIFLE"), "a rifle"},         {joaat("GROUP_MG"), "a machine gun"},
        {joaat("GROUP_SHOTGUN"), "a shotgun"},     {joaat("GROUP_SNIPER"), "a sniper rifle"},
        {joaat("GROUP_HEAVY"), "a heavy weapon"},  {joaat("GROUP_LAUNCHER"), "a launcher"},
        {joaat("GROUP_THROWN"), "a throwable"},    {joaat("GROUP_MELEE"), "a melee weapon"},
        {joaat("GROUP_STUNGUN"), "a stun gun"},
    };
}

bool Config::apply_preset(Config& c, const std::string& name)
{
    const Config d; // the lines every preset but simple and xbox shares
    if (name == "xbox") { // as Xbox play shows it: the title, the art and the time played, nothing else
        c.details.clear();
        c.state.clear();
        c.large_text.clear();
        c.small_text.clear();
        c.elapsed = true;
        c.money = c.mission = c.progress = c.song = false;
        return true;
    }
    if (name == "simple") { // only what happens in the game: who, what and where
        c.details = "{character} \xC2\xB7 {activity}";
        c.state = "{location}";
        c.large_text.clear();
        c.money = c.mission = c.progress = c.song = false;
        return true;
    }
    if (name == "standard" || name == "detailed" || name == "full") {
        c.details = d.details;
        c.state = d.state;
        c.large_text = d.large_text;
        c.mission = c.progress = c.song = name != "standard"; // detailed: the song, completion and chapter
        c.money = name == "full";                             // full: the money too
        return true;
    }
    return false;
}

std::map<std::uint32_t, std::string> Config::default_radio()
{
    // The stations of build 1.0.2.1, by the names the game hashes for GET_RADIO_STATION_NAME: "RADIO_" and
    // the station's audio name (Core.RadioStation.flash_fm), less a trailing "_radio" for two of them.
    // What is shown is the station's name as the game's radio wheel and its press give it.
    static const char* const kNames[][2] = {
        // The first station of the list, first on the wheel too.
        {"RADIO_AFROBANK_FM", "AfroBank FM"},
        {"RADIO_FLASH_FM", "Flash FM"},
        {"RADIO_V_ROCK", "V-Rock"},
        {"RADIO_VICE_CITY_FM", "Vice City FM"},
        {"RADIO_EMOTION", "Emotion 98.3"},
        {"RADIO_HONEY_FM", "Honey FM"},
        {"RADIO_KALEIDOSCOPE_FM", "Kaleidoscope FM"},
        {"RADIO_LEONIDA_JAZZ_RADIO", "Leonida Jazz Radio"},
        {"RADIO_LA_OLA", "Radio La Ola"},
        {"RADIO_ON_U", "Radio On-U"},
        {"RADIO_STOCKYARD_FM", "Stockyard FM"},
        {"RADIO_SYMPHONY_FM", "Symphony FM"},
        {"RADIO_THE_CHAMBER", "The Chamber 106.6"},
        {"RADIO_THE_VAULT", "The Vault Radio"},
        {"RADIO_THE_WIPE", "The Wipe"},
        {"RADIO_VCRR", "Vice City Rap Radio"},
        {"RADIO_WKTT", "WKTT"},
        {"RADIO_WWFM", "Worldwide FM"},
        {"RADIO_COCOTEO_FM", "Cocoteo FM"},
        {"RADIO_CIRCOLOCO", "CircoLoco Records Radio"},
        {"RADIO_DIRTY_SOUTH_CLASSICS", "Dirty South Classics"},
        {"RADIO_BACK_COUNTRY", "Back Country Radio"},
        {"RADIO_GLORIANA_BLUES", "Gloriana Blues Radio"},
        // The last station of the list: what the Media Player plays, the podcasts among it.
        {"RADIO_MEDIA_PLAYER", "Media Player"},
    };
    std::map<std::uint32_t, std::string> names;
    for (const auto& n : kNames)
        names[joaat(n[0])] = n[1];
    return names;
}

Config Config::from(const Ini& ini)
{
    Config c;
    // The preset first, so that any line written in the file goes over it.
    const std::string preset = lower(trim(ini.get("discord", "preset", c.layout)));
    if (apply_preset(c, preset))
        c.layout = preset;
    c.client_id = ini.get("discord", "client_id", c.client_id);
    c.details = ini.get("discord", "details", c.details);
    c.state = ini.get("discord", "state", c.state);
    c.large_image = ini.get("discord", "large_image", c.large_image);
    c.large_text = ini.get("discord", "large_text", c.large_text);
    c.small_image = ini.get("discord", "small_image", c.small_image);
    c.small_text = ini.get("discord", "small_text", c.small_text);
    c.elapsed = ini.get_bool("discord", "elapsed", c.elapsed);

    c.wanted_stars = std::clamp(ini.get_int("display", "wanted_stars", c.wanted_stars), 1, 10);
    c.wanted_format = ini.get("display", "wanted_format", c.wanted_format);
    c.fps_format = ini.get("display", "fps_format", c.fps_format);
    c.time_format = lower(trim(ini.get("display", "time_format", c.time_format)));
    c.radio_format = ini.get("display", "radio_format", c.radio_format);
    c.vehicle_format = ini.get("display", "vehicle_format", c.vehicle_format);
    c.speed_format = ini.get("display", "speed_format", c.speed_format);
    c.idle_format = ini.get("display", "idle_format", c.idle_format);
    c.location_format = ini.get("display", "location_format", c.location_format);
    c.speed_units = lower(trim(ini.get("display", "speed_units", c.speed_units)));
    c.temperature_format = ini.get("display", "temperature_format", c.temperature_format);
    c.temperature_units = lower(trim(ini.get("display", "temperature_units", c.temperature_units)));
    c.weapon_format = ini.get("display", "weapon_format", c.weapon_format);
    c.tv_format = ini.get("display", "tv_format", c.tv_format);
    c.gaming_format = ini.get("display", "gaming_format", c.gaming_format);
    c.show_runner = ini.get_bool("display", "show_runner", c.show_runner);
    c.show_graphics = ini.get_bool("display", "show_graphics", c.show_graphics);
    if (const auto* names = ini.section("characters"))
        for (const auto& [key, name] : *names) {
            std::uint64_t hash = 0;
            if (parse_u64(key, hash) && hash <= 0xFFFFFFFFu)
                c.characters[static_cast<std::uint32_t>(hash)] = name;
        }
    if (const auto* weather = ini.section("weather"))
        for (const auto& [key, text] : *weather) {
            std::uint64_t hash = 0;
            c.weather[parse_u64(key, hash) && hash <= 0xFFFFFFFFu ? static_cast<std::uint32_t>(hash) : joaat(key)] = text;
        }
    if (const auto* radio = ini.section("radio"))
        for (const auto& [key, text] : *radio) {
            std::uint64_t hash = 0;
            c.radio[parse_u64(key, hash) && hash <= 0xFFFFFFFFu ? static_cast<std::uint32_t>(hash) : joaat(key)] = text;
        }
    if (const auto* vehicles = ini.section("vehicles"))
        for (const auto& [key, text] : *vehicles) {
            std::uint64_t hash = 0;
            if (parse_u64(key, hash) && hash)
                c.vehicles[hash] = text;
        }
    if (const auto* weapons = ini.section("weapons"))
        for (const auto& [key, text] : *weapons) {
            std::uint64_t hash = 0;
            c.weapons[parse_u64(key, hash) && hash <= 0xFFFFFFFFu ? static_cast<std::uint32_t>(hash) : joaat(key)] = text;
        }
    if (const auto* scenarios = ini.section("scenarios"))
        for (const auto& [key, text] : *scenarios) {
            std::uint64_t hash = 0;
            if (parse_u64(key, hash) && hash && hash <= 0xFFFFFFFFu)
                c.scenarios[static_cast<std::uint32_t>(hash)] = text;
        }
    if (const auto* labels = ini.section("labels"))
        for (const auto& [key, text] : *labels)
            c.labels[key] = text;

    c.runner = ini.get("runner", "name", c.runner);
    c.runner_version = ini.get("runner", "version", c.runner_version);
    c.runner_settings = ini.get("runner", "settings", c.runner_settings);
    c.resolution = ini.get("graphics", "resolution", c.resolution);
    c.preset = ini.get("graphics", "preset", c.preset);
    c.upscaler = ini.get("graphics", "upscaler", c.upscaler);
    c.framegen = ini.get("graphics", "framegen", c.framegen);

    c.money = ini.get_bool("experimental", "money", c.money);
    c.money_format = ini.get("experimental", "money_format", c.money_format);
    c.mission = ini.get_bool("experimental", "mission", c.mission);
    c.mission_format = ini.get("experimental", "mission_format", c.mission_format);
    c.progress = ini.get_bool("experimental", "progress", c.progress);
    c.progress_format = ini.get("experimental", "progress_format", c.progress_format);
    c.song = ini.get_bool("experimental", "song", c.song);
    c.song_format = ini.get("experimental", "song_format", c.song_format);
    c.catalogue = ini.get_bool("experimental", "catalogue", c.catalogue);
    c.short_songs = ini.get_bool("display", "short_songs", c.short_songs);
    c.artist_case = lower(trim(ini.get("display", "artist_case", c.artist_case)));
    c.title_max = ini.get_int("display", "title_max", c.title_max);
    if (const auto* songs = ini.section("songs"))
        for (const auto& [full, shown] : *songs)
            c.song_names[full] = shown; // the parser gives keys in lower case
    if (const auto* artists = ini.section("artists"))
        for (const auto& [full, shown] : *artists)
            c.artist_names[full] = shown;

    if (const std::string* list = ini.find("advanced", "tick_natives")) {
        std::vector<std::uint64_t> natives;
        std::istringstream items(*list);
        std::string item;
        while (std::getline(items, item, ','))
            if (std::uint64_t hash = 0; parse_u64(item, hash) && hash)
                natives.push_back(hash);
        if (!natives.empty())
            c.tick_natives = natives;
    }
    c.debug = ini.get_bool("advanced", "debug", c.debug);
    if (const int key = ini.get_int("advanced", "menu_key", static_cast<int>(c.menu_key)); key >= 0 && key <= 0xFE)
        c.menu_key = static_cast<unsigned>(key);
    return c;
}

} // namespace nrp
