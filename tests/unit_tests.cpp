// Tests of everything that needs no game: templates, the presence, Discord's JSON, the settings
// file, and the detour (on a function of its own).
#include <windows.h>

#include <cstdio>
#include <set>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "catalogue.hpp"
#include "config.hpp"
#include "discord_ipc.hpp"
#include "engine_table.hpp"
#include "held.hpp"
#include "hook.hpp"
#include "ini_edit.hpp"
#include "joaat.hpp"
#include "log.hpp"
#include "missions.hpp"
#include "vehicles.hpp"
#include "places.hpp"
#include "podcasts.hpp"
#include "presence.hpp"
#include "runners.hpp"
#include "shorten.hpp"
#include "weather_table.hpp"

#include <map>

namespace {

int g_failed = 0, g_passed = 0;

void check(bool ok, const char* what, int line)
{
    if (ok) {
        ++g_passed;
        return;
    }
    ++g_failed;
    std::printf("FAILED line %d: %s\n", line, what);
}
#define CHECK(x) check((x), #x, __LINE__)

template <typename A, typename B> void check_eq(const A& a, const B& b, const char* what, int line)
{
    if (a == b) {
        ++g_passed;
        return;
    }
    ++g_failed;
    std::printf("FAILED line %d: %s\n  got:  [%s]\n  want: [%s]\n", line, what, std::string(a).c_str(), std::string(b).c_str());
}
#define CHECK_EQ(a, b) check_eq((a), (b), #a " == " #b, __LINE__)

const std::string kDot = " \xC2\xB7 ";
// The default templates' emojis, each followed by its space.
const std::string kPin = "\xF0\x9F\x93\x8D ";       // 📍 location
const std::string kSiren = "\xF0\x9F\x9A\xA8 ";     // 🚨 wanted
const std::string kBook = "\xF0\x9F\x93\x96 ";      // 📖 progress
const std::string kDone = "\xE2\x9C\x94 ";           // ✔ the last mission done
const std::string kCash = "\xF0\x9F\x92\xB5 ";      // 💵
const std::string kBank = "\xF0\x9F\x8F\xA6 ";      // 🏦
const std::string kStash = "\xF0\x9F\x92\xB0 ";     // 💰
const std::string kHalfPast6 = "\xF0\x9F\x95\xA1 "; // 🕡
const std::string kSun = "\xE2\x98\x80\xEF\xB8\x8F "; // ☀️
const std::string kMoon = "\xF0\x9F\x8C\x99 ";      // 🌙

void templates()
{
    using namespace nrp::presence;
    CHECK_EQ(stars(3, 6), "\xE2\x98\x85\xE2\x98\x85\xE2\x98\x85\xE2\x98\x86\xE2\x98\x86\xE2\x98\x86");
    CHECK_EQ(stars(0, 2), "\xE2\x98\x86\xE2\x98\x86");
    CHECK_EQ(dollars(0), "$0");
    CHECK_EQ(dollars(999), "$999");
    CHECK_EQ(dollars(1000), "$1,000");
    CHECK_EQ(dollars(1234567), "$1,234,567");
    CHECK_EQ(dollars(-25000), "-$25,000");
    CHECK_EQ(fill("{a}" + kDot + "{b}", {{"a", "Lucia"}, {"b", "Driving"}}), "Lucia" + kDot + "Driving");
    CHECK_EQ(fill("{a}" + kDot + "{b}", {{"b", "Driving"}}), "Driving");
    CHECK_EQ(fill("{a}" + kDot + "{b}" + kDot + "{c}", {{"a", "x"}, {"c", "z"}}), "x" + kDot + "z");
    CHECK_EQ(fill("{a}" + kDot + "{b}", {}), "");
    CHECK_EQ(fill("Wanted {stars}", {{"stars", "**"}}), "Wanted **");
    CHECK_EQ(fill("{unclosed", {}), "{unclosed");
    CHECK_EQ(clip("abc", 5), "abc");
    CHECK_EQ(clip("abcdef", 3), "abc");
    CHECK_EQ(clip("ab\xE2\x98\x85", 4), "ab"); // never half a character
    CHECK_EQ(image("cover").substr(0, 38), "https://cdn.discordapp.com/app-icons/1");
    CHECK_EQ(image(""), "");
    CHECK_EQ(image("my_key"), "my_key");
}

nrp::Inputs live(std::uint64_t now = 100000)
{
    nrp::Inputs in;
    in.now = now;
    in.last_script_call = now - 100;
    in.snapshot.player = true;
    in.snapshot.taken = now - 100;
    return in;
}

void activities()
{
    using nrp::presence::activity_key;
    nrp::Inputs none;
    none.now = 5000;
    CHECK_EQ(activity_key(none), "menus");

    nrp::Inputs in = live();
    CHECK_EQ(activity_key(in), "on_foot");
    in.snapshot.in_vehicle = true;
    CHECK_EQ(activity_key(in), "driving"); // the sort of vehicle not known yet
    using K = nrp::VehicleKind;
    const std::pair<K, const char*> kinds[] = {{K::car, "driving"}, {K::helicopter, "flying"}, {K::plane, "flying"}, {K::boat, "boating"},
        {K::motorbike, "riding"}, {K::quad_bike, "riding"}, {K::bicycle, "cycling"}, {K::train, "on_train"}};
    for (const auto& [kind, key] : kinds) {
        in.snapshot.vehicle_kind = kind;
        CHECK_EQ(activity_key(in), key);
    }
    const nrp::Config labels;
    for (const auto& [kind, key] : kinds)
        CHECK(labels.labels.count(key) == 1);
    CHECK_EQ(labels.labels.at("flying"), "Flying");
    in.snapshot.in_vehicle = false;
    CHECK_EQ(activity_key(in), "on_foot"); // out of the helicopter
    in.snapshot.in_vehicle = true;
    in.snapshot.dead = true;
    CHECK_EQ(activity_key(in), "wasted");
    in = live();
    in.snapshot.loading = true;
    CHECK_EQ(activity_key(in), "loading");
    in = live();
    in.snapshot.player = false;
    CHECK_EQ(activity_key(in), "menus");

    in = live();
    in.last_script_call = in.now - 5000; // scripts stopped
    CHECK_EQ(activity_key(in), "paused");
    in.snapshot.faded_out = true;
    CHECK_EQ(activity_key(in), "loading");
    in = live();
    in.paused_known = true;
    in.paused = true;
    CHECK_EQ(activity_key(in), "paused");
}

void build()
{
    nrp::Config config;
    CHECK(config.large_image.empty()); // Discord's own picture by default
    config.large_image = "cover";      // the hover text needs a picture of the mod's
    nrp::Inputs in = live();
    in.snapshot.character = 0xD058819F;
    in.snapshot.in_vehicle = true;
    in.snapshot.wanted = 3;
    in.snapshot.fps = 59.6f;
    in.system = {"Vodka", "0.7.2", "2560\xC3\x97" "1440", "", "DLSS Quality", "FG 2x"};
    in.started = 1766000000;
    nrp::Activity a = nrp::presence::build(in, config);
    CHECK_EQ(a.details, "Lucia" + kDot + "Driving");
    CHECK_EQ(a.state, kSiren + "\xE2\x98\x85\xE2\x98\x85\xE2\x98\x85\xE2\x98\x86\xE2\x98\x86\xE2\x98\x86");
    CHECK_EQ(a.large_text, "Vodka 0.7.2" + kDot + "2560\xC3\x97" "1440" + kDot + "DLSS Quality" + kDot + "FG 2x" + kDot + "60 fps");
    CHECK(a.large_image.find("0788ab1237f5801d9f72af6d34665327") != std::string::npos);
    CHECK(a.small_image.empty() && a.small_text.empty());
    CHECK(a.start == 1766000000);
    in.system.framegen_multiplier = 2;
    config.fps_format = "{fps_output} fps ({fps} rendered)";
    a = nrp::presence::build(in, config);
    CHECK(a.large_text.find("119 fps (60 rendered)") != std::string::npos);
    config.fps_format = nrp::Config{}.fps_format;

    // Paused: the snapshot is old, so no fps; the wanted level stays.
    in.last_script_call = in.now - 10000;
    a = nrp::presence::build(in, config);
    CHECK_EQ(a.details, "Lucia" + kDot + "Paused");
    CHECK(a.large_text.find("fps") == std::string::npos);

    // An unknown character is left out; hover text needs a picture.
    in = live();
    in.snapshot.character = 0x12345678;
    config.large_image.clear();
    a = nrp::presence::build(in, config);
    CHECK_EQ(a.details, "On foot");
    CHECK(a.state.empty());
    CHECK(a.large_text.empty());

    // Money and mission only when switched on.
    in.snapshot.cash_read = true;
    in.snapshot.cash[0] = 120;
    in.snapshot.cash[1] = 1000;
    in.snapshot.cash[2] = 500;
    in.snapshot.cash[3] = 25000;
    in.snapshot.mission_read = true;
    in.snapshot.mission = 0x62131F35; // joaat("INT_PROLO")
    a = nrp::presence::build(in, config);
    CHECK(a.state.empty());
    config.money = true;
    config.mission = true;
    a = nrp::presence::build(in, config);
    CHECK_EQ(a.state, "Chapter 1" + kDot + kCash + "$120" + kDot + kBank + "$1,500" + kDot + kStash + "$25,000");
    in.snapshot.mission = 0x69342474; // Building a Life, chapter 1
    CHECK(nrp::presence::build(in, config).state.find("Chapter 1" + kDot + kCash) == 0);
    // The last mission done, when the format asks for it.
    config.mission_format = "{chapter} \xC2\xB7 \xE2\x9C\x94 {mission}";
    CHECK(nrp::presence::build(in, config).state.find("Chapter 1" + kDot + kDone + "Building a Life") == 0);
    config.mission_format = nrp::Config{}.mission_format;
    // Completion, as the pause menu rounds it, only when switched on.
    in.snapshot.progress_read = true;
    in.snapshot.progress = 16.83f;
    CHECK(nrp::presence::build(in, config).state.find(kBook) == std::string::npos);
    config.progress = true;
    CHECK(nrp::presence::build(in, config).state.find(kBook + "17%" + kDot + "Chapter 1") == 0);
    config.progress_format = "{exact}%";
    CHECK(nrp::presence::build(in, config).state.find("16.83%" + kDot) == 0);

    // Elapsed off.
    config.elapsed = false;
    in.started = 5;
    CHECK(nrp::presence::build(in, config).start == 0);

    // The clock, the weather and the location.
    config = nrp::Config{};
    in = live();
    in.snapshot.character = 0x072B3FF4;
    in.snapshot.clock_read = true;
    in.snapshot.hour = 18;
    in.snapshot.minute = 43;
    in.snapshot.weather_read = true;
    in.weather = nrp::joaat("HIGHPRESSURE");
    in.snapshot.position_read = true;
    in.snapshot.x = -1077.2f; // a Rockridge landmark
    in.snapshot.y = 1086.4f;
    a = nrp::presence::build(in, config);
    CHECK_EQ(a.details, "Jason" + kDot + "On foot" + kDot + kPin + "Rockridge, Vice City");
    // The radio, while it is on and the station is known.
    in.snapshot.radio_read = true;
    in.snapshot.radio = nrp::joaat("RADIO_FLASH_FM");
    CHECK_EQ(nrp::presence::build(in, config).details, "Jason" + kDot + "On foot" + kDot + kPin + "Rockridge, Vice City" + kDot + "\xF0\x9F\x93\xBB Flash FM");
    in.snapshot.radio = 0x12345678; // a station the settings do not name
    CHECK_EQ(nrp::presence::build(in, config).details, "Jason" + kDot + "On foot" + kDot + kPin + "Rockridge, Vice City");
    in.snapshot.radio = nrp::joaat("RADIO_V_ROCK");
    in.last_script_call = in.now - 10000; // paused: no radio
    CHECK(nrp::presence::build(in, config).details.find("V-Rock") == std::string::npos);
    in.last_script_call = in.now - 100;
    in.snapshot.radio = 0x48548C26; // RADIO_MEDIA_PLAYER: where the podcasts play
    CHECK(nrp::presence::build(in, config).details.find("\xF0\x9F\x93\xBB Media Player") != std::string::npos);
    in.snapshot.radio = 0xF2082835; // RADIO_BACK_COUNTRY
    CHECK(nrp::presence::build(in, config).details.find("\xF0\x9F\x93\xBB Back Country Radio") != std::string::npos);
    in.snapshot.radio = 0xBD3EE99F; // RADIO_GLORIANA_BLUES
    CHECK(nrp::presence::build(in, config).details.find("Gloriana Blues Radio") != std::string::npos);
    in.snapshot.radio = 0xF3992334; // RADIO_AFROBANK_FM, the first station of the list
    CHECK(nrp::presence::build(in, config).details.find("\xF0\x9F\x93\xBB AfroBank FM") != std::string::npos);
    in.snapshot.radio = nrp::joaat("RADIO_VCRR");
    CHECK(nrp::presence::build(in, config).details.find("Vice City Rap Radio") != std::string::npos);
    // The song, as the radio wheel shows it, only with [experimental] song = 1.
    in.snapshot.radio = nrp::joaat("RADIO_FLASH_FM");
    in.snapshot.song_read = true;
    in.snapshot.title = "Give Me All Your Luvin'";
    in.snapshot.artist = "MADONNA FT. NICKI MINAJ & M.I.A.";
    CHECK(nrp::presence::build(in, config).details.find("Luvin") == std::string::npos);
    config.song = true;
    CHECK_EQ(nrp::presence::build(in, config).details, "Jason" + kDot + "On foot" + kDot + kPin + "Rockridge, Vice City" + kDot +
        "\xF0\x9F\x93\xBB Flash FM" + kDot + "Give Me All Your Luvin' by Madonna");
    // As the game writes it, with short_songs = 0, and names of one's own.
    config.short_songs = false;
    CHECK(nrp::presence::build(in, config).details.find("Give Me All Your Luvin' by MADONNA FT. NICKI MINAJ & M.I.A.") != std::string::npos);
    config.short_songs = true;
    config.song_names["give me all your luvin'"] = "Luvin'";
    config.artist_names["madonna ft. nicki minaj & m.i.a."] = "Madge";
    CHECK(nrp::presence::build(in, config).details.find("Luvin' by Madge") != std::string::npos);
    config.song_format = "{title_full} / {artist_full}";
    CHECK(nrp::presence::build(in, config).details.find("Give Me All Your Luvin' / MADONNA FT. NICKI MINAJ & M.I.A.") != std::string::npos);
    config = nrp::Config{};
    config.song = true;
    // A podcast: the episode and its show.
    in.snapshot.radio = 0x48548C26;
    in.snapshot.title = "Episode #402 - Family";
    in.snapshot.artist = "Drunk Kings";
    CHECK(nrp::presence::build(in, config).details.find("\xF0\x9F\x93\xBB Media Player" + kDot + "#402 Family by Drunk Kings") != std::string::npos);
    // An ident, a DJ or an advert: the station alone.
    in.snapshot.title.clear();
    in.snapshot.artist.clear();
    CHECK_EQ(nrp::presence::build(in, config).details, "Jason" + kDot + "On foot" + kDot + kPin + "Rockridge, Vice City" + kDot + "\xF0\x9F\x93\xBB Media Player");
    // Only one of the two: that one; and the parts on their own.
    in.snapshot.title = "Under Me Sleng Teng Version";
    config.radio_format = "{station}: {title} ({artist})";
    CHECK(nrp::presence::build(in, config).details.find("Media Player: Under Me Sleng Teng Version ()") != std::string::npos);
    config.radio_format = "{station} · {song}";
    CHECK(nrp::presence::build(in, config).details.find("Media Player" + kDot + "Under Me Sleng Teng Version") != std::string::npos);
    config = nrp::Config{};
    in.snapshot.song_read = false;
    in.snapshot.title.clear();
    in.snapshot.radio = 0;
    // The vehicle and its speed, while in it.
    in.snapshot.in_vehicle = true;
    in.snapshot.vehicle_read = true;
    in.snapshot.vehicle_model = 0x65A46D35B8A9CFADull;
    in.snapshot.speed = 24.1f; // m/s
    CHECK_EQ(nrp::presence::build(in, config).details, "Jason" + kDot + "Driving Vapid '70 Ganado at 54 mph" + kDot + kPin + "Rockridge, Vice City");
    in.snapshot.vehicle_kind = nrp::VehicleKind::helicopter;
    in.snapshot.vehicle_model = 0x1B71D2901009EB57ull;
    CHECK_EQ(nrp::presence::build(in, config).details, "Jason" + kDot + "Flying Buckingham SuperVolito at 54 mph" + kDot + kPin + "Rockridge, Vice City");
    in.snapshot.vehicle_kind = nrp::VehicleKind::car;
    in.snapshot.vehicle_model = 0x65A46D35B8A9CFADull;
    in.snapshot.metric = true;
    CHECK(nrp::presence::build(in, config).details.find("Driving Vapid '70 Ganado at 87 km/h") != std::string::npos);
    config.speed_units = "mph";
    CHECK(nrp::presence::build(in, config).details.find("54 mph") != std::string::npos);
    CHECK(nrp::presence::build(in, config, true).details.find("mph") == std::string::npos); // coarse: no speed
    config.vehicles[0x65A46D35B8A9CFADull] = "Jason's Ganado";
    CHECK(nrp::presence::build(in, config, true).details.find("Jason's Ganado") != std::string::npos);
    in.snapshot.vehicle_model = 0x1234; // not known: the speed alone
    CHECK_EQ(nrp::presence::build(in, config).details, "Jason" + kDot + "Driving at 54 mph" + kDot + kPin + "Rockridge, Vice City");
    // Stopped, as the speed is shown: idling, with no speed.
    in.snapshot.speed = 0.2f;
    CHECK_EQ(nrp::presence::build(in, config).details, "Jason" + kDot + "Idling" + kDot + kPin + "Rockridge, Vice City");
    in.snapshot.vehicle_model = 0x65A46D35B8A9CFADull;
    config.vehicles.clear();
    CHECK_EQ(nrp::presence::build(in, config).details, "Jason" + kDot + "Idling in Vapid '70 Ganado" + kDot + kPin + "Rockridge, Vice City");
    {
        nrp::Inputs moving = in;
        moving.snapshot.speed = 24.1f; // stopping or setting off is a change worth sending at once
        CHECK(!(nrp::presence::build(in, config, true).details == nrp::presence::build(moving, config, true).details));
    }
    config.idle_format = "{activity}: {vehicle}";
    CHECK(nrp::presence::build(in, config).details.find("Idling: Vapid '70 Ganado") != std::string::npos);
    config.labels["idling"] = "Parked";
    CHECK(nrp::presence::build(in, config).details.find("Parked: Vapid '70 Ganado") != std::string::npos);
    config = nrp::Config{};
    // A train: "On a train" alone, moving or not.
    in.snapshot.vehicle_kind = nrp::VehicleKind::train;
    CHECK_EQ(nrp::presence::build(in, config).details, "Jason" + kDot + "On a train" + kDot + kPin + "Rockridge, Vice City");
    in.snapshot.speed = 24.1f;
    CHECK_EQ(nrp::presence::build(in, config).details, "Jason" + kDot + "On a train" + kDot + kPin + "Rockridge, Vice City");
    in.snapshot.vehicle_kind = nrp::VehicleKind::car;
    in.snapshot.in_vehicle = false;
    in.snapshot.metric = false;
    config = nrp::Config{};
    CHECK_EQ(nrp::presence::build(in, config).details, "Jason" + kDot + "On foot" + kDot + kPin + "Rockridge, Vice City");
    CHECK_EQ(a.state, kHalfPast6 + "6:43 pm" + kDot + kSun + "Clear"); // HIGHPRESSURE, "High pressure" in the game's weather app
    // The temperature, as the game's HUD shows it: 21.1 °C is 70 °F.
    in.snapshot.temperature_read = true;
    in.snapshot.temperature = 21.1f;
    CHECK_EQ(nrp::presence::build(in, config).state, kHalfPast6 + "6:43 pm" + kDot + kSun + "Clear 70\xC2\xB0" "F");
    in.snapshot.metric_temperature = true;
    CHECK_EQ(nrp::presence::build(in, config).state, kHalfPast6 + "6:43 pm" + kDot + kSun + "Clear 21\xC2\xB0" "C");
    config.temperature_units = "f";
    config.temperature_format = "{temperature} degrees";
    CHECK_EQ(nrp::presence::build(in, config).state, kHalfPast6 + "6:43 pm" + kDot + kSun + "Clear 70 degrees");
    CHECK_EQ(nrp::presence::build(in, config, true).state, kSun + "Clear"); // it drifts with the clock: sent with it
    config = nrp::Config{};
    in.snapshot.temperature_read = false;
    in.snapshot.metric_temperature = false;
    in.snapshot.clock_24h = true;
    CHECK_EQ(nrp::presence::build(in, config).state, kHalfPast6 + "18:43" + kDot + kSun + "Clear");
    config.time_format = "12h";
    CHECK_EQ(nrp::presence::build(in, config).state, kHalfPast6 + "6:43 pm" + kDot + kSun + "Clear");
    // `coarse` leaves the clock out, so a change of the minute alone can wait.
    CHECK_EQ(nrp::presence::build(in, config, true).state, kSun + "Clear");
    // The clock face nearest the time, and the moon for clear skies at night.
    in.snapshot.hour = 21;
    in.snapshot.minute = 50; // nearest ten o'clock: U+1F559
    CHECK_EQ(nrp::presence::build(in, config).state, "\xF0\x9F\x95\x99 9:50 pm" + kDot + kMoon + "Clear");
    in.snapshot.hour = 0;
    in.snapshot.minute = 5; // twelve o'clock: U+1F55B
    CHECK(nrp::presence::build(in, config).state.find("\xF0\x9F\x95\x9B 12:05 am") == 0);
    in.weather = nrp::joaat("RAIN");
    CHECK(nrp::presence::build(in, config).state.find("\xF0\x9F\x8C\xA7\xEF\xB8\x8F Rain") != std::string::npos);
    in.weather = nrp::joaat("HIGHPRESSURE");
    in.snapshot.hour = 18;
    in.snapshot.minute = 43;
    config.state = "{area} / {region} / {hour}:{minute}";
    CHECK_EQ(nrp::presence::build(in, config).state, "Rockridge / Vice City / 18:43");
    // Weather the settings do not name, and no player: left out.
    config = nrp::Config{};
    in.snapshot.clock_24h = false;
    in.weather = 0x12345678;
    in.snapshot.player = false;
    a = nrp::presence::build(in, config);
    CHECK_EQ(a.state, kHalfPast6 + "6:43 pm");
    CHECK(a.details.find("Rockridge") == std::string::npos);

    // Discord takes 128 bytes a line: a longer one loses whole parts from its end.
    config = nrp::Config{};
    config.state = "{character}";
    for (int i = 0; i < 20; ++i)
        config.state += " \xC2\xB7 part" + std::to_string(i);
    in.snapshot.player = true;
    a = nrp::presence::build(in, config);
    CHECK(a.state.size() <= 128 && a.state.size() > 100);
    CHECK(a.state.find("Jason" + kDot + "part0" + kDot) == 0);
    const std::size_t end = a.state.rfind(kDot);
    CHECK(end != std::string::npos && a.state.substr(end + kDot.size()).rfind("part", 0) == 0 && a.state.size() - end - kDot.size() >= 5);
    // A part too long alone is cut at a whole character and ends in "…".
    config.state = std::string(140, 'x') + "\xC2\xB0";
    a = nrp::presence::build(in, config);
    CHECK(a.state.size() <= 128 && a.state.size() >= 126 && a.state.substr(a.state.size() - 3) == "\xE2\x80\xA6");
    // The defaults with everything on: with the chapter alone, it all fits even when wanted; a longer
    // mission format pushes the money out, whole.
    config = nrp::Config{};
    config.money = config.mission = config.progress = true;
    in.weather = nrp::joaat("HIGHPRESSURE");
    in.snapshot.wanted = 3;
    in.snapshot.cash_read = in.snapshot.mission_read = in.snapshot.progress_read = in.snapshot.temperature_read = true;
    in.snapshot.cash[0] = 0, in.snapshot.cash[1] = 12000, in.snapshot.cash[2] = 634, in.snapshot.cash[3] = 2480;
    in.snapshot.mission = 0x69342474; // Building a Life
    in.snapshot.progress = 17.0f;
    in.snapshot.temperature = 21.1f;
    a = nrp::presence::build(in, config);
    CHECK(a.state.size() <= 128);
    CHECK(a.state.find(kBook + "17%" + kDot + "Chapter 1" + kDot + kHalfPast6 + "6:43 pm" + kDot + kSun + "Clear 70\xC2\xB0" "F") != std::string::npos);
    CHECK(a.state.find(kStash + "$2,480") != std::string::npos);
    config.mission_format = "{chapter} \xC2\xB7 \xE2\x9C\x94 {mission}";
    a = nrp::presence::build(in, config);
    CHECK(a.state.size() <= 128 && a.state.find(kDone + "Building a Life") != std::string::npos && a.state.find(kStash) == std::string::npos);
    config.mission_format = nrp::Config{}.mission_format;
    in.snapshot.wanted = 0;
    a = nrp::presence::build(in, config);
    CHECK_EQ(a.state, kBook + "17%" + kDot + "Chapter 1" + kDot + kHalfPast6 + "6:43 pm" + kDot + kSun + "Clear 70\xC2\xB0" "F" +
        kDot + kCash + "$0" + kDot + kBank + "$12,634" + kDot + kStash + "$2,480");
}

void vehicles()
{
    CHECK_EQ(std::string(nrp::vehicles::find(0x65A46D35B8A9CFADull)), "Vapid '70 Ganado"); // read from the game
    CHECK_EQ(std::string(nrp::vehicles::find(0x04183F18C5BB63B7ull)), "Whiffler Bus");     // "(bus2_dmg)" left out
    CHECK(nrp::vehicles::find(0) == nullptr);
    CHECK(nrp::vehicles::find(0x65A46D35B8A9CFAEull) == nullptr);
    CHECK(nrp::vehicles::find(~0ull) == nullptr);
}

void places()
{
    using nrp::places::find;
    auto shown = [](float x, float y) { const nrp::places::District* d = find(x, y); return std::string(d ? d->shown : "-"); };
    CHECK_EQ(shown(-1077.2f, 1086.4f), "Rockridge, Vice City");
    CHECK_EQ(shown(-4913.3f, -3389.0f), "Watson Bay");
    CHECK_EQ(shown(1965.9f, -292.3f), "Ocean Beach, Vice Beach");
    CHECK_EQ(shown(-279.0f, 2809.3f), "Vice-Dale County");
    CHECK_EQ(shown(-3757.9f, -3555.6f), "Mariana County"); // where the test game's player was at 19:43
    CHECK(find(40000.0f, 40000.0f) == nullptr);
    const nrp::places::District* d = find(-1077.2f, 1086.4f);
    CHECK(d && std::string(d->district) == "Rockridge" && std::string(d->region) == "Vice City");
}

void clock()
{
    using nrp::presence::clock;
    CHECK_EQ(clock(18, 43, false), "6:43 pm");
    CHECK_EQ(clock(0, 5, false), "12:05 am");
    CHECK_EQ(clock(12, 0, false), "12:00 pm");
    CHECK_EQ(clock(9, 7, true), "09:07");
    CHECK_EQ(clock(23, 59, true), "23:59");
}

void weather_names()
{
    using nrp::weather_table::Entry;
    const std::uint32_t high = nrp::joaat("HIGHPRESSURE"), sunny = nrp::joaat("SUNNY");
    auto entry = [](std::uint32_t hash, std::uint32_t definition, std::uint32_t a, std::uint32_t angle) {
        Entry e;
        e.hash = hash;
        e.definition[0] = definition;
        e.definition[1] = a;
        e.definition[4] = angle;
        e.definition_read = true;
        return e;
    };
    std::vector<Entry> entries = {
        entry(high, high, 0x3F800000, 135),   // HIGHPRESSURE itself
        entry(sunny, sunny, 0x40000000, 120), // SUNNY itself
        entry(0xAAAA0001, 0x5CEF9FEA, 0x3F800000, 140), // a variant with HIGHPRESSURE's parameters, at another angle
        entry(0xAAAA0002, 0xA2DB479F, 0x40000000, 75),  // SUNNY's twin
        entry(0xAAAA0003, sunny, 0x12345678, 0),        // a variant on SUNNY's own definition
        entry(0xAAAA0004, 0x6C98F28E, 0x7777, 0),        // like nothing
    };
    Entry unread;
    unread.hash = 0xAAAA0005;
    entries.push_back(unread);
    const std::vector<std::uint32_t> names = nrp::weather_table::resolve(entries, {high, sunny});
    CHECK(names.size() == entries.size());
    CHECK(names[0] == high && names[1] == sunny);
    CHECK(names[2] == high);
    CHECK(names[3] == sunny);
    CHECK(names[4] == sunny);
    CHECK(names[5] == 0 && names[6] == 0);
    // The default names cover the types the game names.
    const nrp::Config d;
    CHECK(d.weather.at(high) == "Clear" && d.weather.at(nrp::joaat("THUNDERSTORM")) == "Thunderstorm");
}

void missions()
{
    const nrp::missions::Mission* m = nrp::missions::find(0xB5DDD565); // the prologue's script
    CHECK(m && std::strcmp(m->name, "Prologue") == 0 && m->chapter == 1);
    CHECK(nrp::missions::find(0x62131F35) == m); // joaat("INT_PROLO")
    CHECK(nrp::missions::find(0) == nullptr);
    CHECK(nrp::missions::find(0x01020304) == nullptr);
}

void json()
{
    using namespace nrp::discord;
    CHECK_EQ(escape("a\"b\\c\nd"), "a\\\"b\\\\c\\nd");
    CHECK_EQ(escape(std::string("x\x01y")), "x\\u0001y");
    CHECK_EQ(escape("\xE2\x98\x85"), "\xE2\x98\x85");

    nrp::Activity a;
    a.details = "Lucia";
    a.start = 42;
    CHECK_EQ(activity_json(a, 7, 1),
        "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":7,\"activity\":{\"details\":\"Lucia\",\"timestamps\":{\"start\":42},\"instance\":false}},"
        "\"nonce\":\"1\"}");
    a = {};
    a.large_image = "cover";
    a.large_text = "Vodka";
    CHECK_EQ(activity_json(a, 7, 2),
        "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":7,\"activity\":{\"assets\":{\"large_image\":\"cover\",\"large_text\":\"Vodka\"},"
        "\"instance\":false}},\"nonce\":\"2\"}");
    CHECK_EQ(clear_json(7, 3), "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":7},\"nonce\":\"3\"}");
}

void ini()
{
    const std::string text = "\xEF\xBB\xBF; comment\n[Discord]\nClient_ID = 123\ndetails = \" {character} \"\n"
                             "# another\n[display]\nwanted_stars = 5\n[characters]\n0x8D58013A = Mandy\n[advanced]\n"
                             "tick_natives = 0x1, 0x2,bogus\ndebug = yes\n[experimental]\nmoney = on\n";
    const nrp::Ini parsed = nrp::Ini::parse(text);
    CHECK_EQ(parsed.get("discord", "client_id", ""), "123");
    const nrp::Config c = nrp::Config::from(parsed);
    CHECK_EQ(c.client_id, "123");
    CHECK_EQ(c.details, " {character} ");
    CHECK_EQ(c.state, nrp::Config{}.state); // untouched
    CHECK(c.wanted_stars == 5);
    CHECK(c.characters.at(0x8D58013A) == "Mandy" && c.characters.at(0x072B3FF4) == "Jason");
    CHECK(c.tick_natives.size() == 2 && c.tick_natives[0] == 1 && c.tick_natives[1] == 2);
    CHECK(c.debug && c.money && !c.mission);
    // The sample file says what the defaults are.
    // Every key of the sample is under its section: none before the first, and the name tables are whole.
    const nrp::Ini sample_ini = nrp::Ini::load(NRP_SAMPLE_INI);
    CHECK(sample_ini.section("") == nullptr || sample_ini.section("")->empty());
    CHECK(sample_ini.section("weather") && sample_ini.section("weather")->size() == nrp::Config::default_weather().size());
    CHECK(sample_ini.section("radio") && sample_ini.section("radio")->size() == nrp::Config::default_radio().size());
    const nrp::Config sample = nrp::Config::from(sample_ini);
    const nrp::Config d;
    CHECK_EQ(sample.client_id, d.client_id);
    CHECK_EQ(sample.details, d.details);
    CHECK_EQ(sample.state, d.state);
    CHECK_EQ(sample.large_image, d.large_image);
    CHECK_EQ(sample.large_text, d.large_text);
    CHECK_EQ(sample.wanted_format, d.wanted_format);
    CHECK_EQ(sample.fps_format, d.fps_format);
    CHECK_EQ(sample.money_format, d.money_format);
    CHECK_EQ(sample.mission_format, d.mission_format);
    CHECK_EQ(sample.runner, d.runner);
    CHECK(sample.small_image.empty() && sample.resolution.empty() && sample.runner_settings.empty());
    CHECK(sample.characters == d.characters && sample.labels == d.labels && sample.tick_natives == d.tick_natives);
    CHECK(sample.weather == d.weather);
    CHECK(sample.radio == d.radio);
    CHECK_EQ(sample.radio_format, d.radio_format);
    CHECK_EQ(sample.mission_format, d.mission_format);
    CHECK_EQ(sample.time_format, d.time_format);
    CHECK_EQ(sample.vehicle_format, d.vehicle_format);
    CHECK_EQ(sample.speed_format, d.speed_format);
    CHECK_EQ(sample.speed_units, d.speed_units);
    CHECK_EQ(sample.progress_format, d.progress_format);
    CHECK_EQ(sample.song_format, d.song_format);
    CHECK(sample.song == d.song && sample.catalogue == d.catalogue);
    CHECK(sample.temperature_format == d.temperature_format && sample.temperature_units == d.temperature_units && sample.state == d.state);
    CHECK(sample.vehicles.empty() && sample.progress == d.progress);
    CHECK(sample.layout == d.layout && sample.weapons == d.weapons && sample.weapon_format == d.weapon_format && sample.scenarios.empty() && sample.tv_format == d.tv_format && sample.gaming_format == d.gaming_format);
    CHECK(sample.show_runner && sample.show_graphics && sample.large_text == d.large_text);
    // [vehicles] by 64-bit hash.
    const nrp::Config cars = nrp::Config::from(nrp::Ini::parse("[vehicles]\n0x65A46D35B8A9CFAD = Jason's Ganado\nganado = no\n"));
    CHECK(cars.vehicles.size() == 1 && cars.vehicles.at(0x65A46D35B8A9CFADull) == "Jason's Ganado");
    // [weather] by name or by hash.
    const nrp::Config w = nrp::Config::from(nrp::Ini::parse("[weather]\nsunny = Clear skies\n0x84AFB8DC = Evening\n"));
    CHECK(w.weather.at(nrp::joaat("SUNNY")) == "Clear skies" && w.weather.at(0x84AFB8DC) == "Evening");
    CHECK(w.weather.at(nrp::joaat("RAIN")) == "Rain");
    CHECK(sample.elapsed == d.elapsed && sample.wanted_stars == d.wanted_stars && sample.money == d.money && sample.mission == d.mission &&
        sample.debug == d.debug);
    const nrp::Config defaults = nrp::Config::from(nrp::Ini::parse(""));
    CHECK_EQ(defaults.client_id, "1445160676522856458");
    CHECK(defaults.tick_natives.size() == 3 && !defaults.debug && !defaults.money);
}

void decoder()
{
    using nrp::hook::movable_length;
    const std::uint8_t a[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00};
    CHECK(movable_length(a) == 6);
    const std::uint8_t b[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0x83, 0x79, 0x10, 0x00};
    CHECK(movable_length(b) == 5);
    const std::uint8_t c[] = {0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x38};
    CHECK(movable_length(c) == 5); // four pushes reach five bytes
    const std::uint8_t d[] = {0x56, 0x57, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00};
    CHECK(movable_length(d) == 9);
    const std::uint8_t hooked[] = {0xE9, 0x00, 0x00, 0x00, 0x00, 0x90};
    CHECK(movable_length(hooked) == 0);
    const std::uint8_t far_jump[] = {0xFF, 0x25, 0, 0, 0, 0};
    CHECK(movable_length(far_jump) == 0);
    const std::uint8_t relative[] = {0x56, 0x48, 0x8D, 0x0D, 0, 0, 0, 0}; // push; lea rcx, [rip+..]: not movable
    CHECK(movable_length(relative) == 0);
}

int (*g_original)(int) = nullptr;
int hooked_add(int x) { return g_original(x) + 1000; }

void detour()
{
    // push rsi; push rdi; sub rsp, 28h; lea eax, [rcx+1]; add rsp, 28h; pop rdi; pop rsi; ret
    const std::uint8_t code[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x8D, 0x41, 0x01, 0x48, 0x83, 0xC4, 0x28, 0x5F, 0x5E, 0xC3};
    auto* page = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    CHECK(page != nullptr);
    if (!page)
        return;
    std::memcpy(page, code, sizeof code);
    auto fn = reinterpret_cast<int (*)(int)>(page);
    CHECK(fn(1) == 2);
    void* original = nullptr;
    CHECK(nrp::hook::detour(page, reinterpret_cast<void*>(&hooked_add), &original));
    g_original = reinterpret_cast<int (*)(int)>(original);
    CHECK(fn(1) == 1002);
    CHECK(g_original(5) == 6);
    CHECK(page[0] == 0xE9);
    // A second detour on the same function is refused: its start is now a jump.
    void* again = nullptr;
    CHECK(!nrp::hook::detour(page, reinterpret_cast<void*>(&hooked_add), &again));
    CHECK(again == nullptr);
}

struct Fake {
    std::wstring exe;
    std::vector<std::wstring> args;
    std::map<std::string, std::string> vars;
    std::map<std::wstring, std::string> files;
    nrp::runners::Environment env() const
    {
        nrp::runners::Environment e;
        e.exe = exe;
        e.args = args.empty() ? std::vector<std::wstring>{exe} : args;
        e.env = [this](const char* name) { const auto it = vars.find(name); return it == vars.end() ? std::string() : it->second; };
        e.read = [this](const std::wstring& path) { const auto it = files.find(path); return it == files.end() ? std::string() : it->second; };
        e.is_dir = [this](const std::wstring& path) {
            for (const auto& [file, text] : files)
                if (file.rfind(path + L"\\", 0) == 0)
                    return true;
            return false;
        };
        e.local_app_data = L"C:\\Users\\u\\AppData\\Local";
        return e;
    }
};

void runners()
{
    using namespace nrp::runners;
    CHECK_EQ(title_case("high_end_pc"), "High End PC");
    CHECK_EQ(title_case("veryhigh"), "Very High");
    CHECK_EQ(upscaler_text("dlss", "balanced"), "DLSS Balanced");
    CHECK_EQ(upscaler_text("dlss-rr", "ultra performance"), "DLSS RR Ultra Performance");
    CHECK_EQ(upscaler_text("xess", "quality"), "XeSS Quality");
    CHECK_EQ(upscaler_text("dlss", "native"), "DLAA");
    CHECK_EQ(upscaler_text("fsr", "native"), "FSR Native");
    CHECK_EQ(upscaler_text("off", "quality"), "");
    CHECK(multiplier("2x") == 2 && multiplier("4") == 4 && multiplier("off") == 0 && multiplier("0") == 0 && multiplier("") == 0);
    CHECK_EQ(framegen_text("dlss_streamline", 2), "DLSS FG 2x");
    CHECK_EQ(framegen_text("fsr", 3), "FSR FG 3x");
    CHECK_EQ(framegen_text("", 2), "FG 2x");
    CHECK_EQ(framegen_text("dlss", 0), "");
    CHECK_EQ(resolution_text("3840x2160"), "3840\xC3\x97" "2160");
    CHECK_EQ(resolution_text("4k"), "4K");
    CHECK_EQ(resolution_text("1080to1440"), "1440p");

    // larp-more-better as the launcher starts it: --config names its TOML file.
    Fake lmb;
    lmb.exe = L"D:\\g\\LarpMoreBetter-0.8.1\\bin\\larp.exe";
    lmb.args = {lmb.exe, L"run", L"D:\\g\\game.exe", L"--execute", L"--console", L"series-x", L"--config", L"D:\\g\\LarpMoreBetter-0.8.1\\lmb.toml"};
    lmb.files[L"D:\\g\\LarpMoreBetter-0.8.1\\bin\\version.json"] =
        "{\n  \"version\": \"0.8.1\",\n  \"release_api\": \"https://example/repos/larp-more-better/larp-more-better/releases/latest\"\n}";
    lmb.files[L"D:\\g\\LarpMoreBetter-0.8.1\\lmb.toml"] =
        "[meta]\nlauncher_preset = \"high_end_pc\"\n[display]\nresolution = \"3840x2160\"\n[graphics]\nfg_backend = \"dlss_streamline\"\n"
        "fg_multiplier = \"2x\"\nray_reconstruction = true\nupscaler = \"dlss\"\nupscaler_mode = \"balanced\"\n[graphics.game]\nhud_scale = \"100%\"\n";
    Runner r = identify(lmb.env());
    CHECK(r.family == Family::LarpMoreBetter);
    CHECK_EQ(r.name, "larp-more-better");
    CHECK_EQ(r.version, "0.8.1");
    nrp::System s = read_settings(r, lmb.env());
    CHECK_EQ(s.resolution, "3840\xC3\x97" "2160");
    CHECK_EQ(s.upscaler, "DLSS RR Balanced");
    CHECK_EQ(s.framegen, "DLSS FG 2x");
    CHECK(s.framegen_multiplier == 2);
    CHECK_EQ(s.preset, "High End PC");

    // Vodka: settings.ini in <exe dir>\data, a LARP_* variable over its key.
    Fake vodka;
    vodka.exe = L"D:\\g\\vodka\\vodka.exe";
    vodka.files[L"D:\\g\\vodka\\data\\7952987A\\settings.ini"] =
        "upscaler = fsr\nupscaler_mode = quality\nframe_generation = 3x\nframe_generator = fsr\nframe_rate = 60\n";
    vodka.vars["LARP_UPSCALER"] = "dlss";
    vodka.vars["LARP_RESOLUTION"] = "2560x1440";
    r = identify(vodka.env());
    CHECK(r.family == Family::Larp);
    CHECK_EQ(r.name, "Vodka");
    CHECK(r.settings == L"D:\\g\\vodka\\data\\7952987A\\settings.ini");
    s = read_settings(r, vodka.env());
    CHECK_EQ(s.upscaler, "DLSS Quality");
    CHECK_EQ(s.framegen, "FSR FG 3x");
    CHECK_EQ(s.resolution, "2560\xC3\x97" "1440");
    // Vodka and Vodka Continued as they write it now: the keys under [picture], after other sections' keys of the same name.
    vodka.vars.clear();
    vodka.files[L"D:\\g\\vodka\\data\\7952987A\\settings.ini"] =
        "; The compatibility layer's settings\n[picture]\ndisplay_mode = borderless\nupscaler = dlss\nupscaler_mode = quality\n"
        "ray_reconstruction = off\nframe_generation = 2x\nframe_generator = dlss\n[untested]\nupscaler = xess\n";
    s = read_settings(identify(vodka.env()), vodka.env());
    CHECK_EQ(s.upscaler, "DLSS Quality");
    CHECK_EQ(s.framegen, "DLSS FG 2x");
    CHECK(s.framegen_multiplier == 2);
    // Ray Reconstruction on, from the file or LARP_RR.
    vodka.files[L"D:\\g\\vodka\\data\\7952987A\\settings.ini"] =
        "[picture]\nupscaler = dlss\nupscaler_mode = balanced\nray_reconstruction = on\nframe_generation = off\n";
    s = read_settings(identify(vodka.env()), vodka.env());
    CHECK_EQ(s.upscaler, "DLSS RR Balanced");
    CHECK_EQ(s.framegen, "");
    vodka.vars["LARP_RR"] = "off";
    CHECK_EQ(read_settings(identify(vodka.env()), vodka.env()).upscaler, "DLSS Balanced");
    vodka.vars.clear();
    // Without <exe dir>\data, %LOCALAPPDATA%\larp\data.
    vodka.files.clear();
    CHECK(identify(vodka.env()).settings == L"C:\\Users\\u\\AppData\\Local\\larp\\data\\7952987A\\settings.ini");

    // Darner, under another exe name, known by its variables.
    Fake darner;
    darner.exe = L"D:\\g\\Darner\\darner-3d-rtx-pareto-residency.exe";
    darner.vars = {{"DARNER_LOG_FILE", "D:\\g\\Darner\\darner.log"}, {"DARNER_MENU_RES", "4k"}, {"DARNER_MENU_DLSS", "performance"},
        {"DARNER_MENU_FRAMEGEN", "4"}, {"DARNER_MENU_FG_TYPE", "auto"}, {"DARNER_MENU_PRESET", "veryhigh"}};
    darner.files[L"D:\\g\\Darner\\darner.log"] = "# console=series-x build=release version=2026.12.20\nmore\n";
    darner.exe = L"D:\\g\\Darner\\play.exe";
    r = identify(darner.env());
    CHECK(r.family == Family::Darner);
    CHECK_EQ(r.version, "2026.12.20");
    s = read_settings(r, darner.env());
    CHECK_EQ(s.resolution, "4K");
    CHECK_EQ(s.upscaler, "DLSS Performance");
    CHECK_EQ(s.framegen, "FG 4x");
    CHECK_EQ(s.preset, "Very High");

    // Named in the settings: a known name picks the runner, any other text is only shown.
    r = identify(lmb.env(), "Vodka");
    CHECK(r.family == Family::Larp && r.name == "Vodka");
    r = identify(vodka.env(), "LMB");
    CHECK(r.family == Family::LarpMoreBetter && r.name == "larp-more-better");
    r = identify(lmb.env(), "My Build");
    CHECK(r.family == Family::LarpMoreBetter && r.name == "My Build");
    r = identify(darner.env(), "auto");
    CHECK(r.family == Family::Darner);

    // Upstream larp: larp.exe with no larp-more-better marks.
    Fake larp;
    larp.exe = L"D:\\g\\larp\\bin\\larp.exe";
    larp.files[L"D:\\g\\larp\\data\\7952987A\\settings.ini"] = "upscaler = off\n";
    r = identify(larp.env());
    CHECK(r.family == Family::Larp && r.name == "larp");
    CHECK(r.settings == L"D:\\g\\larp\\data\\7952987A\\settings.ini");
    CHECK(read_settings(r, larp.env()).upscaler.empty());
}

void short_songs()
{
    using nrp::shorten::artist;
    using nrp::shorten::title;
    // The lead artist, in ordinary capitals: what the radio wheel showed.
    CHECK_EQ(artist("MADONNA FT. NICKI MINAJ & M.I.A.", true), "Madonna");
    CHECK_EQ(artist("CALVIN HARRIS FT. PHARRELL WILLIAMS, KATY PERRY & BIG SEAN", true), "Calvin Harris");
    CHECK_EQ(artist("B.G. FT. HOT BOYS & BIG TYMERS", true), "B.G.");
    CHECK_EQ(artist("5LAN FT. TONYMIX", true), "5LAN");
    CHECK_EQ(artist("JOS\xC3\x89 LUIS RODR\xC3\x8DGUEZ", true), "Jos\xC3\xA9 Luis Rodr\xC3\xADguez");
    CHECK_EQ(artist("DOM DOLLA & SOLOMUN", true), "Dom Dolla & Solomun");
    CHECK_EQ(artist("38 SPECIAL", true), "38 Special");
    CHECK_EQ(artist("HUGH MASEKELA", true), "Hugh Masekela");
    CHECK_EQ(artist("MOSES IDEKA & PHIL", true), "Moses Ideka & Phil");
    CHECK_EQ(artist("M.I.A.", true), "M.I.A.");
    CHECK_EQ(artist("DJ SHADOW", true), "DJ Shadow");
    CHECK_EQ(artist("TLC", true), "TLC");
    CHECK_EQ(artist("A$AP ROCKY", true), "A$AP Rocky");
    CHECK_EQ(artist("JAY-Z", true), "Jay-Z");
    CHECK_EQ(artist("KOOL & THE GANG", true), "Kool & the Gang");
    CHECK_EQ(artist("THE WHO", true), "The Who");
    CHECK_EQ(artist("EARTH, WIND & FIRE", true), "Earth, Wind & Fire"); // a band's name keeps its "&" and comma
    CHECK_EQ(artist("BOOKER T. & THE M.G.'S", true), "Booker T. & the M.G.'S");
    CHECK_EQ(artist("SOMEONE II", true), "Someone II");
    CHECK_EQ(artist("MADONNA FT. NICKI MINAJ", false), "MADONNA");
    // Written in ordinary capitals already (a podcast's show): left as it is.
    CHECK_EQ(artist("Drunk Kings", true), "Drunk Kings");
    CHECK_EQ(artist("The Richard Bastion Show", true), "The Richard Bastion Show");
    CHECK_EQ(artist("", true), "");

    // The title less what follows it in brackets; a podcast's episode, short.
    CHECK_EQ(title("Run No More (A Vuo Mo)", 40), "Run No More");
    CHECK_EQ(title("Episode #402 - Family", 40), "#402 Family");
    CHECK_EQ(title("Episode #021 - Countdown to Lockdown", 40), "#021 Countdown to Lockdown");
    CHECK_EQ(title("I Was In a Titty Bar", 40), "I Was In a Titty Bar");
    CHECK_EQ(title("La valse, M. 72", 40), "La valse, M. 72");
    CHECK_EQ(title("Give Me All Your Luvin'", 40), "Give Me All Your Luvin'");
    CHECK_EQ(title("Under Me Sleng Teng Version", 40), "Under Me Sleng Teng Version");
    CHECK_EQ(title("Song (feat. Someone) [Remastered]", 40), "Song");
    CHECK_EQ(title("(I Can't Get No) Satisfaction", 40), "(I Can't Get No) Satisfaction");
    CHECK_EQ(title("(Remix)", 40), "(Remix)");
    CHECK_EQ(title("Dreams - 2004 Remaster", 40), "Dreams");
    CHECK_EQ(title("Love - Hate", 40), "Love - Hate");
    CHECK_EQ(title("A Very Long Title That Goes On And On Past The Limit", 40), "A Very Long Title That Goes On And On\xE2\x80\xA6");
    CHECK(title("A Very Long Title That Goes On And On Past The Limit", 40).size() <= 40);
    CHECK_EQ(title("A Very Long Title That Goes On And On Past The Limit", 0), "A Very Long Title That Goes On And On Past The Limit");
    CHECK_EQ(title("", 40), "");
}

void catalogue()
{
    using namespace nrp::catalogue;
    // The labels' numbers, from their hashes: what the game's radio wheel showed for Flash FM.
    CHECK(label_id(nrp::joaat("7031S"), 'S') == 7031);
    CHECK(label_id(nrp::joaat("7031A"), 'A') == 7031);
    CHECK(label_id(nrp::joaat("0S"), 'S') == 0);
    CHECK(label_id(nrp::joaat("7031S"), 'A') == -1);
    CHECK(label_id(0, 'S') == -1);

    Entry song;
    song.station = nrp::joaat("RADIO_FLASH_FM");
    song.station_name = "Flash FM";
    song.title = "Give Me All Your Luvin'";
    song.artist = "MADONNA FT. NICKI MINAJ & M.I.A.";
    song.labels[0] = nrp::joaat("7031S");
    song.labels[1] = nrp::joaat("7031A");
    char labels[64];
    std::snprintf(labels, sizeof labels, "\t0x%08X\t0x%08X\n", song.labels[0], song.labels[1]);
    char station[16];
    std::snprintf(station, sizeof station, "0x%08X", song.station);
    CHECK_EQ(line(song, "2026-12-27 18:40"),
        std::string("2026-12-27 18:40\t") + station + "\tFlash FM\tGive Me All Your Luvin'\tMADONNA FT. NICKI MINAJ & M.I.A.\t7031" + labels);
    // A station alone (an ident playing, or a station with no name yet): empty fields.
    Entry alone;
    alone.station = 0xF3992334;
    CHECK_EQ(line(alone, "x"), "x\t0xF3992334\t\t\t\t\t\t\n");
    // Tabs and line breaks in a field would break the columns.
    Entry odd = alone;
    odd.title = "a\tb\nc";
    CHECK(line(odd, "x").find("a b c") != std::string::npos);

    // What a file holds already is known by station and text, whatever else the line says.
    const std::string file = header() + line(song, "2026-12-27 18:40") + line(alone, "2026-12-27 18:41") + "\r\n";
    const std::set<std::string> keys = keys_of(file);
    CHECK(keys.size() == 2);
    CHECK(keys.count(key(song.station, song.title, song.artist)) == 1);
    CHECK(keys.count(key(0xF3992334, "", "")) == 1);
    CHECK(keys.count(key(song.station, "", "")) == 0);
    CHECK(keys_of(header()).empty());

    // The podcast episodes found by their sound, when the track has no markers.
    CHECK(nrp::podcasts::label(0x97AD8B4C) == 14001); // Fuck, Marry, Murder: Eddie Low
    CHECK(nrp::podcasts::label(0xE7EEAFB7) == 10004); // Drunk Kings: Episode #402 - Family
    CHECK(nrp::podcasts::label(0x4EAF720E) == 0);     // a song
    CHECK(nrp::podcasts::label_hash(14001, 'S') == nrp::joaat("14001S"));
    CHECK(nrp::podcasts::label_hash(14001, 'A') == nrp::joaat("14001A"));
    CHECK(nrp::podcasts::label_hash(7, 'S') == nrp::joaat("7S"));
    CHECK(label_id(nrp::podcasts::label_hash(12003, 'S'), 'S') == 12003);
    int episodes = 0;
    for (const auto& e : nrp::podcasts::kEpisodes)
        episodes += e.label > 10000 && e.label < 15000;
    CHECK(episodes == 20);
}

} // namespace

void on_foot()
{
    using nrp::presence::activity_key;
    nrp::Config config;
    config.details = "{activity}";
    config.state = "{weapon}";
    const auto run = [&](const nrp::Inputs& in) { return nrp::presence::build(in, config).details; };

    // Each state on its own.
    const std::pair<void (*)(nrp::Snapshot&), const char*> states[] = {
        {[](nrp::Snapshot& s) { s.running = true; }, "Running"},
        {[](nrp::Snapshot& s) { s.running = s.sprinting = true; }, "Sprinting"},
        {[](nrp::Snapshot& s) { s.climbing = true; s.running = true; }, "Climbing"},
        {[](nrp::Snapshot& s) { s.jumping = true; }, "On foot"}, // too short to show
        {[](nrp::Snapshot& s) { s.scenario = 0x892A5018; }, "Sitting"}, // a chair, as the game showed it
        {[](nrp::Snapshot& s) { s.lying = true; }, "Sleeping"}, // going to sleep in bed, as the game showed it
        {[](nrp::Snapshot& s) { s.working_out = true; }, "Working out"},
        {[](nrp::Snapshot& s) { s.working_out = true; s.scenario = 0x892A5018; }, "Working out"}, // on a bench, not a chair
        {[](nrp::Snapshot& s) { s.scenario = 0x978F91CC; s.in_scenario = true; }, "Sleeping"}, // in bed, as the game showed it
        {[](nrp::Snapshot& s) { s.scenario = 0x978F91CC; s.prompt = "TV (Weazel)"; }, "Watching Weazel"}, // TV in bed
        {[](nrp::Snapshot& s) { s.prompt = "TV (Megamundo)"; s.scenario = 0x40AE8C07; }, "Watching Megamundo"},
        {[](nrp::Snapshot& s) { s.prompt = "Volume (Medium)"; }, "On foot"}, // another prompt
        {[](nrp::Snapshot& s) { s.prompt = "TV ()"; }, "On foot"},
        {[](nrp::Snapshot& s) { s.scenario = 0x40AE8C07; s.in_scenario = true; }, "Sitting"}, // a sofa
        {[](nrp::Snapshot& s) { s.scenario = 0x6C8555B7; }, "On foot"}, // what the game gives standing about
        {[](nrp::Snapshot& s) { s.scenario = 0x12345678; s.in_scenario = true; }, "On foot"}, // not known
        {[](nrp::Snapshot& s) { s.swimming = true; }, "Swimming"},
        {[](nrp::Snapshot& s) { s.swimming = s.underwater = true; }, "Diving"},
        {[](nrp::Snapshot& s) { s.free_fall = true; }, "Skydiving"},
        {[](nrp::Snapshot& s) { s.parachute = 2; }, "Parachuting"},
        {[](nrp::Snapshot& s) { s.parachute = 0; }, "On foot"}, // worn, not open
        {[](nrp::Snapshot& s) { s.phone_camera = true; }, "Taking photos"},
        {[](nrp::Snapshot& s) { s.on_phone = true; }, "On the phone"},
        {[](nrp::Snapshot& s) { s.weapon = 0x1234; s.fishing_rod = true; }, "Fishing"},
        {[](nrp::Snapshot& s) { s.weapon = 0x1234; s.binoculars = true; }, "Using binoculars"},
        {[](nrp::Snapshot& s) { s.weapon = 0x1234; }, "Armed"}, // a weapon with no name and no known group
    };
    for (const auto& [set, want] : states) {
        nrp::Inputs in = live();
        set(in.snapshot);
        CHECK_EQ(run(in), want);
    }

    // A weapon reads as its group, and as its own name once named.
    nrp::Inputs in = live();
    in.snapshot.weapon = 0xDEADBEEF;
    in.snapshot.weapon_group = nrp::joaat("GROUP_SHOTGUN");
    CHECK_EQ(activity_key(in), "armed");
    CHECK_EQ(run(in), "Brandishing a shotgun");
    CHECK_EQ(nrp::presence::build(in, config).state, "a shotgun"); // {weapon}
    config.weapons[0xDEADBEEF] = "the Hawk & Little";
    CHECK_EQ(run(in), "Brandishing the Hawk & Little");
    config.weapons[0xDEADBEEF] = "a Flashlight";
    CHECK_EQ(run(in), "Using a flashlight");
    config.weapon_format = "{action} with {weapon}!";
    config.labels["brandishing"] = "Waving";
    config.weapons[0xDEADBEEF] = "a bat";
    CHECK_EQ(run(in), "Waving with a bat!");

    // Which wins when several are true: the water and the air over what is in hand, the item over the phone.
    in = live();
    in.snapshot.weapon = 0x1234;
    in.snapshot.weapon_group = nrp::joaat("GROUP_PISTOL");
    in.snapshot.swimming = true;
    CHECK_EQ(activity_key(in), "swimming");
    in.snapshot.swimming = false;
    in.snapshot.on_phone = true;
    CHECK_EQ(activity_key(in), "armed");
    in.snapshot.weapon = 0;
    CHECK_EQ(activity_key(in), "phone");
    in.snapshot.on_phone = false;
    in.snapshot.sprinting = true;
    CHECK_EQ(activity_key(in), "sprinting");
    in.snapshot.in_vehicle = true; // none of it counts in a vehicle
    CHECK_EQ(activity_key(in), "driving");

    // Sitting: the phone over the seat, the seat over running; [scenarios] names one, a seat or another.
    in = live();
    in.snapshot.scenario = 0x40AE8C07;
    in.snapshot.on_phone = true;
    CHECK_EQ(activity_key(in), "phone");
    in.snapshot.on_phone = false;
    in.snapshot.running = true;
    CHECK_EQ(activity_key(in), "sitting");
    config.labels["sitting"] = "Taking a seat";
    CHECK_EQ(run(in), "Taking a seat");
    config.scenarios[0x40AE8C07] = "Relaxing on the sofa";
    CHECK_EQ(run(in), "Relaxing on the sofa");
    in.snapshot.scenario = 0x12345678;
    in.snapshot.running = false;
    CHECK_EQ(run(in), "On foot");
    config.scenarios[0x12345678] = "Leaning on a wall";
    CHECK_EQ(run(in), "Leaning on a wall");
    in.snapshot.on_phone = true;
    CHECK_EQ(run(in), "On the phone"); // a named scenario does not hide the phone
    const nrp::Config sc = nrp::Config::from(nrp::Ini::parse("[scenarios]\n0x40AE8C07 = Relaxing on the sofa\nnot a hash = x\n"));
    CHECK(sc.scenarios.size() == 1 && sc.scenarios.at(0x40AE8C07) == "Relaxing on the sofa");

    // The console: its own nameless character holding a rifle is still Jason playing video games.
    in = live();
    in.snapshot.gaming = true;
    in.snapshot.weapon = 0x1234;
    in.snapshot.weapon_group = nrp::joaat("GROUP_RIFLE");
    CHECK_EQ(activity_key(in), "gaming");
    CHECK_EQ(run(in), "Playing video games");
    in.snapshot.console_game = "DeZombifier";
    CHECK_EQ(run(in), "Playing DeZombifier");
    config.gaming_format = "{activity}: {game}";
    CHECK_EQ(run(in), "Playing video games: DeZombifier");
    CHECK_EQ(nrp::Config::from(nrp::Ini::parse("[display]\ngaming_format = On the JoyStation: {game}\n")).gaming_format,
        "On the JoyStation: {game}");
    in.snapshot.in_vehicle = true;
    CHECK_EQ(activity_key(in), "gaming");
    in.snapshot.dead = true;
    CHECK_EQ(activity_key(in), "wasted");

    // A TV: the format and the label, and the phone over it.
    in = live();
    in.snapshot.prompt = "TV (Megamundo)";
    CHECK_EQ(activity_key(in), "tv");
    config.tv_format = "{activity}: {channel}";
    CHECK_EQ(run(in), "Watching TV: Megamundo");
    config.labels["tv"] = "Couch potato";
    CHECK_EQ(run(in), "Couch potato: Megamundo");
    in.snapshot.on_phone = true;
    CHECK_EQ(activity_key(in), "phone");
    CHECK_EQ(nrp::Config::from(nrp::Ini::parse("[display]\ntv_format = On {channel}\n")).tv_format, "On {channel}");

    // [weapons] by hash or by group name; the groups are built in.
    const nrp::Config w = nrp::Config::from(nrp::Ini::parse("[weapons]\n0xDEADBEEF = the Hawk & Little\nGROUP_PISTOL = a handgun\n"));
    CHECK(w.weapons.at(0xDEADBEEF) == "the Hawk & Little" && w.weapons.at(nrp::joaat("GROUP_PISTOL")) == "a handgun");
    CHECK(w.weapons.at(nrp::joaat("GROUP_SNIPER")) == "a sniper rifle");
}

void presets()
{
    using nrp::Config;
    using nrp::Ini;
    nrp::Inputs in = live();
    in.snapshot.character = 0x072B3FF4; // Jason
    in.snapshot.position_read = true, in.snapshot.x = -2321.1f, in.snapshot.y = -5528.8f; // Key Lento
    in.snapshot.wanted = 2;
    in.snapshot.clock_read = true, in.snapshot.hour = 18, in.snapshot.minute = 43;
    in.snapshot.cash_read = true, in.snapshot.cash[1] = 12000;
    in.system.runner = "larp-more-better", in.system.runner_version = "0.8.1", in.system.resolution = "3840x2160";

    // xbox: no text at all, the timer kept.
    const Config xbox = Config::from(Ini::parse("[discord]\npreset = xbox\n"));
    nrp::Activity a = nrp::presence::build(in, xbox);
    CHECK(a.details.empty() && a.state.empty() && a.large_text.empty() && xbox.elapsed && xbox.layout == "xbox");
    CHECK(a.large_image.empty()); // Discord's own picture, the default
    CHECK_EQ(nrp::presence::build(in, Config::from(Ini::parse("[discord]\npreset = xbox\nlarge_image = cover\n"))).large_image,
             nrp::presence::image("cover")); // a chosen picture stays
    // simple: who, what and where.
    a = nrp::presence::build(in, Config::from(Ini::parse("[discord]\npreset = Simple\n")));
    CHECK_EQ(a.details, "Jason" + kDot + "On foot");
    CHECK_EQ(a.state, kPin + "Key Lento");
    CHECK(a.large_text.empty());
    // standard is the default; detailed and full turn the experimental parts on.
    const Config standard = Config::from(Ini::parse("[discord]\npreset = standard\n"));
    CHECK(standard.details == Config{}.details && !standard.song && !standard.money && Config::from(Ini::parse("")).layout == "standard");
    const Config detailed = Config::from(Ini::parse("[discord]\npreset = detailed\n"));
    CHECK(detailed.song && detailed.progress && detailed.mission && !detailed.money);
    const Config full = Config::from(Ini::parse("[discord]\npreset = full\n"));
    CHECK(full.song && full.progress && full.mission && full.money);
    CHECK(nrp::presence::build(in, full).state.find(kBank + "$12,000") != std::string::npos);
    CHECK(nrp::presence::build(in, detailed).state.find(kBank) == std::string::npos);
    // A line written in the file goes over the preset; an unknown preset is the default.
    const Config mine = Config::from(Ini::parse("[discord]\npreset = xbox\nstate = {location}\n[experimental]\nmoney = 1\n"));
    CHECK(mine.details.empty() && mine.state == "{location}" && mine.money);
    const Config unknown = Config::from(Ini::parse("[discord]\npreset = fancy\n"));
    CHECK(unknown.layout == "standard" && unknown.details == Config{}.details);
    // The hover text needs a picture: Discord's own, the default, has none.
    CHECK(nrp::presence::build(in, standard).large_text.empty());
    // show_runner and show_graphics leave those parts out of the hover text.
    const std::string hover = nrp::presence::build(in, Config::from(Ini::parse("[discord]\nlarge_image = cover\n"))).large_text;
    CHECK(hover.find("larp-more-better 0.8.1") != std::string::npos && hover.find("3840x2160") != std::string::npos);
    CHECK_EQ(nrp::presence::build(in, Config::from(Ini::parse("[discord]\nlarge_image = logo\n[display]\nshow_runner = 0\n"))).large_text, "3840x2160");
    CHECK_EQ(nrp::presence::build(in, Config::from(Ini::parse("[discord]\nlarge_image = cover\n[display]\nshow_graphics = 0\n"))).large_text, "larp-more-better 0.8.1");
}

// Working out: task 141 counts only once it has run for 5 seconds without a break.
void held_for()
{
    nrp::HeldFor held{5000};
    bool early = false;                 // read every second: not yet
    for (std::uint64_t t = 1000; t <= 5000; t += 1000)
        early |= held.update(true, t);
    CHECK(!early);
    CHECK(!held.update(true, 5999));
    CHECK(held.update(true, 6000));     // 5 seconds on
    bool through = true;                // and on through the workout, read every second
    for (std::uint64_t t = 7000; t <= 30000; t += 1000)
        through &= held.update(true, t);
    CHECK(through);
    CHECK(!held.update(false, 30250));  // stopped
    // Out and about: a second or two on, then off, again and again, never counts.
    nrp::HeldFor bursts{5000};
    bool ever = false;
    for (std::uint64_t t = 1000; t < 60000; t += 3500) {
        ever |= bursts.update(true, t);
        ever |= bursts.update(true, t + 1000);
        ever |= bursts.update(true, t + 2000);
        ever |= bursts.update(false, t + 2500);
    }
    CHECK(!ever);
    // Not read for a while (in a car): the count starts again rather than carrying on.
    nrp::HeldFor gap{5000};
    gap.update(true, 1000);
    gap.update(true, 2000);
    CHECK(!gap.update(true, 9000));
    CHECK(!gap.update(true, 13000)); // 4 s since starting again, the 4 s gap reads as a break too
    CHECK(!gap.update(true, 14000));
    CHECK(!gap.update(true, 15000));
    CHECK(!gap.update(true, 16000));
    CHECK(!gap.update(true, 17000));
    CHECK(!gap.update(true, 17999));
    CHECK(gap.update(true, 18000));
}

// The in-game menu's edits of the settings file: one line changes, the rest stays as it was.
void ini_edits()
{
    using nrp::ini_edit::set;
    using nrp::ini_edit::unset;
    const std::string text = "; notes\n[discord]\n; How much to show\npreset = standard\nelapsed=1\n\n[experimental]\n; money = 1\n"
                             "; {chapter} is the chapter = not a key\nmission_format = {chapter}\n\n[advanced]\ndebug = 0\n";
    // A line that is there: its value changes, its spacing stays.
    CHECK_EQ(set(text, "discord", "preset", "full"), "; notes\n[discord]\n; How much to show\npreset = full\nelapsed=1\n\n[experimental]\n; money = 1\n"
                                                      "; {chapter} is the chapter = not a key\nmission_format = {chapter}\n\n[advanced]\ndebug = 0\n");
    CHECK(set(text, "discord", "elapsed", "0").find("\nelapsed=0\n") != std::string::npos);
    CHECK(set(text, "DISCORD", "Preset", "xbox").find("\npreset = xbox\n") != std::string::npos); // names in any case
    // A commented-out line comes back where it was, under its note.
    CHECK(set(text, "experimental", "money", "0").find("[experimental]\nmoney = 0\n; {chapter}") != std::string::npos);
    // A note with an = in it is not a key.
    CHECK(set(text, "experimental", "chapter", "1").find("mission_format = {chapter}\nchapter = 1\n\n[advanced]") != std::string::npos);
    // Not there: at the end of its section, before the blank line.
    CHECK(set(text, "discord", "large_image", "logo").find("elapsed=1\nlarge_image = logo\n\n[experimental]") != std::string::npos);
    // An empty value.
    CHECK(set(text, "discord", "preset", "").find("\npreset =\n") != std::string::npos);
    // No such section: a new one at the end.
    CHECK_EQ(set("[a]\nx = 1", "display", "time_format", "24h"), "[a]\nx = 1\n\n[display]\ntime_format = 24h\n");
    CHECK_EQ(set("", "display", "time_format", "24h"), "[display]\ntime_format = 24h\n");
    // Windows line endings stay Windows line endings.
    CHECK_EQ(set("[d]\r\na = 1\r\n", "d", "b", "2"), "[d]\r\na = 1\r\nb = 2\r\n");
    CHECK_EQ(set("[d]\r\na = 1\r\n", "d", "a", "3"), "[d]\r\na = 3\r\n");
    // The last of two lines is the one the parser keeps, so that one changes.
    CHECK_EQ(set("[d]\na = 1\na = 2\n", "d", "a", "3"), "[d]\na = 1\na = 3\n");
    // Another section's key of the same name is left alone.
    CHECK_EQ(set("[a]\ndebug = 0\n[advanced]\ndebug = 0\n", "advanced", "debug", "1"), "[a]\ndebug = 0\n[advanced]\ndebug = 1\n");
    // Unset comments the line out, so the preset decides again; nothing else changes.
    CHECK_EQ(unset("[experimental]\nmoney = 1\nsong = 1\n", "experimental", "money"), "[experimental]\n; money = 1\nsong = 1\n");
    CHECK_EQ(unset("[experimental]\n; money = 1\n", "experimental", "money"), "[experimental]\n; money = 1\n");
    CHECK_EQ(unset("[x]\nmoney = 1\n", "experimental", "money"), "[x]\nmoney = 1\n");

    // On the settings file the mod comes with: each change is one line, and the settings read back as set.
    const std::string sample = nrp::ini_edit::read(NRP_SAMPLE_INI);
    CHECK(!sample.empty());
    auto lines_changed = [](const std::string& a, const std::string& b) {
        auto split = [](const std::string& t) {
            std::vector<std::string> out;
            std::size_t at = 0;
            while (at <= t.size()) {
                const std::size_t nl = t.find('\n', at);
                out.push_back(t.substr(at, nl == std::string::npos ? std::string::npos : nl - at));
                if (nl == std::string::npos)
                    break;
                at = nl + 1;
            }
            return out;
        };
        const auto x = split(a), y = split(b);
        int changed = x.size() > y.size() ? static_cast<int>(x.size() - y.size()) : static_cast<int>(y.size() - x.size());
        for (std::size_t i = 0; i < x.size() && i < y.size(); ++i)
            changed += x[i] != y[i];
        return changed;
    };
    const std::string full = set(sample, "discord", "preset", "full");
    CHECK(lines_changed(sample, full) == 1);
    const nrp::Config as_full = nrp::Config::from(nrp::Ini::parse(full));
    CHECK(as_full.layout == "full" && as_full.money && as_full.song && as_full.mission && as_full.progress);
    const std::string no_money = set(full, "experimental", "money", "0");
    CHECK(lines_changed(full, no_money) == 1);
    CHECK(!nrp::Config::from(nrp::Ini::parse(no_money)).money);
    // The menu's preset row comments the experimental lines out again, so the preset decides them.
    std::string back = set(no_money, "discord", "preset", "full");
    for (const char* key : {"song", "progress", "mission", "money"})
        back = unset(back, "experimental", key);
    CHECK(nrp::Config::from(nrp::Ini::parse(back)).money);
    const std::string clock_24h = set(sample, "display", "time_format", "24h");
    CHECK(lines_changed(sample, clock_24h) == 1);
    CHECK_EQ(nrp::Config::from(nrp::Ini::parse(clock_24h)).time_format, std::string("24h"));
    const std::string picture = set(sample, "discord", "large_image", "");
    CHECK_EQ(nrp::Config::from(nrp::Ini::parse(picture)).large_image, std::string(""));
    CHECK(nrp::Config::from(nrp::Ini::parse(sample)).menu_key == 0x2Du);
    CHECK(nrp::Config::from(nrp::Ini::parse(set(sample, "advanced", "menu_key", "0"))).menu_key == 0u);
}

void log_scrub()
{
    using nrp::log::Mask;
    using nrp::log::scrub;
    const std::vector<Mask> masks = {{"C:\\Users\\Jo\\AppData\\Local", "%LOCALAPPDATA%"}, {"C:\\Users\\Jo\\AppData\\Roaming", "%APPDATA%"},
        {"C:\\Users\\Jo", "%USERPROFILE%"}, {"Jo", "%USERNAME%", true}};
    // The account's folders, longest first.
    CHECK_EQ(scrub("runner: Vodka 1.1.3 (C:\\Users\\Jo\\AppData\\Local\\Vodka Continued\\vodka-continued.exe), settings (none)", masks),
        "runner: Vodka 1.1.3 (%LOCALAPPDATA%\\Vodka Continued\\vodka-continued.exe), settings (none)");
    CHECK_EQ(scrub("settings C:\\Users\\Jo\\Games\\lmb.toml", masks), "settings %USERPROFILE%\\Games\\lmb.toml");
    CHECK_EQ(scrub("in C:\\Users\\Jo", masks), "in %USERPROFILE%");
    // In any case, with either slash.
    CHECK_EQ(scrub("settings c:/users/JO/AppData/Roaming/larp/settings.toml", masks), "settings %APPDATA%/larp/settings.toml");
    // The name as a whole part of another path.
    CHECK_EQ(scrub("D:\\Users\\Jo\\mods and Z:\\home\\jo/mods", masks), "D:\\Users\\%USERNAME%\\mods and Z:\\home\\%USERNAME%/mods");
    // Not the start of a longer name, and not outside a path.
    CHECK_EQ(scrub("C:\\Users\\Joanna\\x and D:\\Jo2\\y", masks), "C:\\Users\\Joanna\\x and D:\\Jo2\\y");
    CHECK_EQ(scrub("Jo is driving a Joby", masks), "Jo is driving a Joby");
    CHECK_EQ(scrub("discord: \"Driving\" / \"Vice City\"", masks), "discord: \"Driving\" / \"Vice City\"");
    // This account's own folders.
    wchar_t profile[1024];
    const DWORD n = GetEnvironmentVariableW(L"USERPROFILE", profile, 1024);
    CHECK(n > 0 && n < 1024);
    std::string mine;
    for (DWORD i = 0; i < n; ++i)
        mine += profile[i] < 0x80 ? static_cast<char>(profile[i]) : '?';
    if (mine.find('?') == std::string::npos) {
        CHECK_EQ(scrub(mine + "\\Desktop\\x.log", nrp::log::account_masks()), "%USERPROFILE%\\Desktop\\x.log");
        CHECK_EQ(scrub(mine + "\\AppData\\Local\\Temp", nrp::log::account_masks()), "%LOCALAPPDATA%\\Temp");
    }
}

void jumps()
{
    using nrp::hook::follow_jumps;
    using nrp::hook::jump_target;
    alignas(16) std::uint8_t code[64] = {};
    const auto at = reinterpret_cast<std::uintptr_t>(code);
    // VISE's: jmp [rip+0] with the address after it.
    const std::uint64_t elsewhere = 0x7FFF42436FA0ULL;
    code[0] = 0xFF;
    code[1] = 0x25;
    std::memcpy(code + 6, &elsewhere, 8);
    CHECK(jump_target(code) == elsewhere);
    // jmp [rip+rel32] through a pointer further on.
    std::memset(code, 0, sizeof code);
    code[0] = 0xFF;
    code[1] = 0x25;
    const std::int32_t to_pointer = 18; // the pointer at 6 + 18 = 24
    std::memcpy(code + 2, &to_pointer, 4);
    std::memcpy(code + 24, &elsewhere, 8);
    CHECK(jump_target(code) == elsewhere);
    // jmp rel32, forwards and backwards.
    std::memset(code, 0, sizeof code);
    code[0] = 0xE9;
    const std::int32_t forwards = 0x20;
    std::memcpy(code + 1, &forwards, 4);
    CHECK(jump_target(code) == at + 5 + 0x20);
    code[40] = 0xE9;
    const std::int32_t backwards = -45;
    std::memcpy(code + 41, &backwards, 4);
    CHECK(jump_target(code + 40) == at);
    // mov rax, imm64; jmp rax.
    std::memset(code, 0, sizeof code);
    code[0] = 0x48;
    code[1] = 0xB8;
    std::memcpy(code + 2, &elsewhere, 8);
    code[10] = 0xFF;
    code[11] = 0xE0;
    CHECK(jump_target(code) == elsewhere);
    // A function's own start is not a jump.
    const std::uint8_t start[] = {0x41, 0x57, 0x41, 0x56, 0x48, 0x81, 0xEC, 0xD8, 0x04, 0x00, 0x00, 0x90};
    CHECK(jump_target(start) == 0);
    // Through a stub: jmp rel32 to a jmp [rip+0] to code that is not a jump.
    std::memset(code, 0x90, sizeof code);
    code[0] = 0xE9;
    const std::int32_t to_stub = 27; // 5 + 27 = 32
    std::memcpy(code + 1, &to_stub, 4);
    code[32] = 0xFF;
    code[33] = 0x25;
    std::memset(code + 34, 0, 4);
    const std::uint64_t end = at + 56;
    std::memcpy(code + 38, &end, 8);
    CHECK(follow_jumps(at) == at + 56);
    CHECK(follow_jumps(at + 56) == at + 56);
    CHECK(follow_jumps(at, 1) == at + 32);
}

void hooked_code()
{
    using nrp::hook::only_hooks_differ;
    namespace et = nrp::engine_table;
    // Every function's stored bytes are the ones its hash was made from.
    for (const auto& f : et::kAll) {
        const et::Original* o = nullptr;
        for (const auto& candidate : et::kOriginal)
            if (candidate.rva == f.rva)
                o = &candidate;
        CHECK(o != nullptr);
        if (o) {
            CHECK(o->size >= f.length && o->size >= 64);
            CHECK(nrp::pe::fnv1a64(reinterpret_cast<const std::uint8_t*>(o->bytes), f.length) == f.head);
        }
    }
    auto original_of = [](std::uint32_t rva) {
        for (const auto& o : et::kOriginal)
            if (o.rva == rva)
                return std::vector<std::uint8_t>(o.bytes, o.bytes + o.size);
        return std::vector<std::uint8_t>();
    };
    // find_text as VISE leaves it: jmp rel32 over two moves, 25 bytes in.
    const std::vector<std::uint8_t> find_text = original_of(et::kFindText.rva);
    CHECK(find_text.size() == 0x60);
    std::vector<std::uint8_t> live = find_text;
    const std::uint8_t vise[5] = {0xE9, 0x12, 0x7F, 0x85, 0xFC};
    std::memcpy(live.data() + 25, vise, 5);
    CHECK(only_hooks_differ(live.data(), find_text.data(), live.size(), 32));
    // Nothing changed is not a hook.
    CHECK(!only_hooks_differ(find_text.data(), find_text.data(), find_text.size(), 32));
    // A changed byte that no jump covers: another build.
    live = find_text;
    live[40] ^= 0x01;
    CHECK(!only_hooks_differ(live.data(), find_text.data(), live.size(), 32));
    // A hook and another change.
    std::memcpy(live.data() + 25, vise, 5);
    CHECK(!only_hooks_differ(live.data(), find_text.data(), live.size(), 32));
    // The script thread function as VISE leaves it: jmp [rip+0], its address, then NOPs over 19 bytes.
    std::vector<std::uint8_t> run(et::kScriptThreadRunHead, et::kScriptThreadRunHead + 19);
    run.insert(run.end(), et::kScriptThreadRunBody, et::kScriptThreadRunBody + 19);
    run.insert(run.end(), find_text.begin(), find_text.begin() + 26); // more unchanged bytes to compare
    std::vector<std::uint8_t> patched = run;
    const std::uint8_t far_jump[19] = {0xFF, 0x25, 0, 0, 0, 0, 0xA0, 0x6F, 0x43, 0x42, 0xFF, 0x7F, 0, 0, 0x90, 0x90, 0x90, 0x90, 0x90};
    std::memcpy(patched.data(), far_jump, 19);
    CHECK(only_hooks_differ(patched.data(), run.data(), run.size(), 32));
    // Too little left unchanged to say it is the same code.
    CHECK(!only_hooks_differ(patched.data(), run.data(), 30, 32));
    // radio_station_track starts with its own jmp rel32: another mod retargeting it changes only the offset.
    const std::vector<std::uint8_t> track = original_of(et::kStationTrack.rva);
    CHECK(track.size() == 0x40 && track[0] == 0xE9);
    live = track;
    live[1] = 0x77;
    live[3] = 0x9A;
    CHECK(only_hooks_differ(live.data(), track.data(), live.size(), 32));
    // An E9 byte the code already had (here in get_ped_inventory's call rel32) does not cover a change after it.
    const std::vector<std::uint8_t> inventory = original_of(et::kGetPedInventory.rva);
    live = inventory;
    live[0x2A] ^= 0x40; // a change with no jump of a mod's in front of it
    CHECK(!only_hooks_differ(live.data(), inventory.data(), live.size(), 32));
}

int main()
{
    templates();
    activities();
    build();
    places();
    vehicles();
    clock();
    weather_names();
    missions();
    json();
    ini();
    decoder();
    detour();
    runners();
    catalogue();
    short_songs();
    on_foot();
    presets();
    held_for();
    ini_edits();
    log_scrub();
    jumps();
    hooked_code();
    std::printf("%d passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
