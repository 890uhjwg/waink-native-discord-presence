// waink-native-discord-presence.ini beside the DLL. Every setting has a default, so the file is optional.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace nrp {

// A UTF-8 INI file: [section], key = value, ; or # starts a comment line. Keys are case-insensitive.
class Ini {
public:
    static Ini parse(const std::string& text);
    static Ini load(const std::wstring& path); // empty when the file is not there
    const std::string* find(const std::string& section, const std::string& key) const;
    std::string get(const std::string& section, const std::string& key, const std::string& otherwise) const;
    int get_int(const std::string& section, const std::string& key, int otherwise) const;
    bool get_bool(const std::string& section, const std::string& key, bool otherwise) const;
    const std::map<std::string, std::string>* section(const std::string& name) const;

private:
    std::map<std::string, std::map<std::string, std::string>> sections_;
};

struct Config {
    // [discord]
    // [discord] preset: simple, standard, detailed, full or xbox (see apply_preset). It sets the lines and
    // which parts are on; any setting written in the file is then applied over it.
    std::string layout = "standard";
    std::string client_id = "1445160676522856458"; // Discord's own "Grand Theft Auto VI"
    std::string details = "{character} \xC2\xB7 {activity} \xC2\xB7 {location} \xC2\xB7 {radio}";
    std::string state = "{wanted} \xC2\xB7 {progress} \xC2\xB7 {mission} \xC2\xB7 {time_icon} {time} \xC2\xB7 {weather_icon} {weather} {temperature} \xC2\xB7 {money}";
    std::string large_image; // empty for Discord's own picture; cover, logo or a URL. Hover text needs one of those
    std::string large_text = "{runner} · {resolution} · {preset} · {upscaler} · {framegen} · {fps}";
    std::string small_image;
    std::string small_text;
    bool elapsed = true;

    // [display]
    int wanted_stars = 6;
    std::string wanted_format = "\xF0\x9F\x9A\xA8 {stars}";
    std::string fps_format = "{fps} fps";
    std::string radio_format = "\xF0\x9F\x93\xBB {station} · {song}"; // 📻 Flash FM · Give Me All Your Luvin' by MADONNA...
    std::string time_format = "auto"; // auto (as the game shows it), 12h ("6:43 pm") or 24h ("18:43")
    std::string vehicle_format = "{activity} {vehicle} at {speed}"; // moving: Driving Vapid '70 Ganado at 54 mph
    std::string idle_format = "{activity} in {vehicle}"; // stopped: Idling in Vapid '70 Ganado
    std::string location_format = "\xF0\x9F\x93\x8D {location}"; // 📍 Rockridge, Vice City
    std::string speed_format = "{speed} {unit}";
    std::string speed_units = "auto"; // auto (the game's own units setting), mph or kmh
    std::string temperature_format = "{temperature}{unit}"; // 70°F
    std::string temperature_units = "auto"; // auto (as the game shows it), f or c
    std::string weapon_format = "{action} {weapon}"; // Brandishing a shotgun
    std::string tv_format = "Watching {channel}";    // Watching Megamundo
    std::string gaming_format = "Playing {game}";    // Playing DeZombifier, on the console at home
    bool show_runner = true;   // {runner} {runner_name} {runner_version}
    bool show_graphics = true; // {resolution} {preset} {upscaler} {framegen} {fps}
    std::map<std::uint32_t, std::string> characters = {{0x072B3FF4u, "Jason"}, {0xD058819Fu, "Lucia"}};
    std::map<std::string, std::string> labels = {
        {"menus", "In menus"}, {"loading", "Loading"}, {"paused", "Paused"},
        {"wasted", "Wasted"},  {"on_foot", "On foot"}, {"driving", "Driving"}, {"flying", "Flying"}, {"idling", "Idling"},
        {"boating", "Boating"}, {"riding", "Riding"}, {"cycling", "Cycling"}, {"on_train", "On a train"},
        {"sitting", "Sitting"}, {"sleeping", "Sleeping"}, {"working_out", "Working out"}, {"tv", "Watching TV"}, {"gaming", "Playing video games"}, {"swimming", "Swimming"}, {"climbing", "Climbing"}, {"running", "Running"}, {"sprinting", "Sprinting"}, {"diving", "Diving"}, {"skydiving", "Skydiving"},
        {"parachuting", "Parachuting"}, {"camera", "Taking photos"}, {"phone", "On the phone"}, {"fishing", "Fishing"},
        {"binoculars", "Using binoculars"}, {"flashlight", "Using a flashlight"}, {"armed", "Armed"},
        {"brandishing", "Brandishing"},
    };

    // [weather]: a weather type (the joaat of its name) -> what is shown
    std::map<std::uint32_t, std::string> weather = default_weather();
    // [radio]: a radio station (the joaat of its name, RADIO_FLASH_FM) -> what is shown
    std::map<std::uint32_t, std::string> radio = default_radio();
    // [vehicles]: a vehicle model (0x and its 64-bit hash) -> what is shown, over the built-in names
    std::map<std::uint64_t, std::string> vehicles;
    // [weapons]: a weapon's hash, or a weapon group's (joaat("GROUP_PISTOL")), = what is shown
    std::map<std::uint32_t, std::string> weapons = default_weapons();
    // [scenarios]: the hash of a scenario the player is in (the log names it with debug = 1) = what is shown
    std::map<std::uint32_t, std::string> scenarios;

    // [runner] and [graphics]: empty = found by itself where it can be
    std::string runner = "auto";
    std::string runner_version;
    std::string runner_settings; // the runner's settings file, when it is not where the runner keeps it
    std::string resolution;
    std::string preset;
    std::string upscaler;
    std::string framegen;

    // [experimental]: build 1.0.2.1 engine reads, not yet checked in the game
    bool money = false;
    std::string money_format = "\xF0\x9F\x92\xB5 {pocket} \xC2\xB7 \xF0\x9F\x8F\xA6 {wallet_total} \xC2\xB7 \xF0\x9F\x92\xB0 {safe}";
    bool mission = false;
    std::string mission_format = "{chapter}"; // {mission}: the last mission done (the game keeps no record of one under way)
    bool progress = false;
    std::string progress_format = "\xF0\x9F\x93\x96 {percent}%"; // {percent} as the pause menu rounds it, {exact} to two places
    bool song = false; // the song, or the podcast episode, the radio plays: {song} {title} {artist}
    std::string song_format = "{title} by {artist}";
    // [display] Shorter songs: the lead artist, the title less what follows it in brackets, "#402 Family"
    bool short_songs = true;
    std::string artist_case = "title"; // title: "Madonna" for the game's "MADONNA"; as_is: as the game writes it
    int title_max = 40;                // bytes; a longer title is cut at a word and ends in "…" (0: no limit)
    // [songs] and [artists]: the full text as the game writes it (any case) = what is shown instead
    std::map<std::string, std::string> song_names, artist_names;
    // Write every station, song and podcast episode met to waink-native-discord-presence-catalogue.tsv, once each
    bool catalogue = false;

    // [advanced]
    std::vector<std::uint64_t> tick_natives = {
        0xE224B6D0A7FBE8EFULL, // PAD::IS_CONTROL_JUST_PRESSED
        0x6A8DA5B50C5DE432ULL, // PAD::IS_CONTROL_PRESSED
        0x20D007B80AB8D37FULL, // CAM::IS_SCREEN_FADED_OUT
    };
    bool debug = false;
    unsigned menu_key = 0x2D; // [advanced] menu_key: the key that opens the in-game menu, a Windows virtual-key number (45, Insert); 0 for none

    static Config from(const Ini& ini);
    static std::map<std::uint32_t, std::string> default_weather();
    static std::map<std::uint32_t, std::string> default_radio();
    static std::map<std::uint32_t, std::string> default_weapons();
    // Sets the lines and parts of a preset; false (and nothing changed) for a name it does not know.
    static bool apply_preset(Config& c, const std::string& name);
};

} // namespace nrp
