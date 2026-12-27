// waink-native-discord-presence: Grand Theft Auto VI on your Discord profile, from one DLL in the runner's
// mods folder. No script extender, no Discord SDK, no helper program.
//
// The runner loads the DLL before the title is mapped. A thread of its own waits for the title,
// finds its script natives by hash, and detours a few natives the game's scripts call all the time
// to get a tick on the script thread (tick.hpp); the tick reads the game's state (game.hpp). Another
// thread turns that into a presence and sends it to the Discord client over its local pipe.
#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

#include "catalogue.hpp"
#include "config.hpp"
#include "discord_ipc.hpp"
#include "engine.hpp"
#include "game.hpp"
#include "log.hpp"
#include "menu.hpp"
#include "natives.hpp"
#include "places.hpp"
#include "vehicles.hpp"
#include "presence.hpp"
#include "system.hpp"
#include "tick.hpp"
#include "weather.hpp"

namespace {

HMODULE g_self = nullptr;
nrp::Config g_config;
std::int64_t g_started = 0;

std::wstring beside(const wchar_t* file)
{
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(g_self, path, MAX_PATH);
    std::wstring dir(path);
    return dir.substr(0, dir.find_last_of(L'\\') + 1) + file;
}

// When the game's process started, in Unix seconds: the presence's elapsed time counts from there.
std::int64_t process_started()
{
    FILETIME created, exited, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user))
        return 0;
    ULARGE_INTEGER t;
    t.LowPart = created.dwLowDateTime;
    t.HighPart = created.dwHighDateTime;
    return static_cast<std::int64_t>((t.QuadPart - 116444736000000000ULL) / 10000000ULL);
}

// What the game's tick reads, from the settings.
void configure_game()
{
    nrp::game::configure({g_config.money, g_config.mission, g_config.progress, g_config.song || g_config.catalogue, g_config.debug});
}

DWORD WINAPI presence_thread(void*)
{
    nrp::System system = nrp::system::detect(g_config);
    nrp::discord::Ipc ipc;
    nrp::Activity last, last_coarse;
    bool sent = false;
    std::vector<std::uint32_t> known_weather;
    for (const auto& [hash, name] : g_config.weather)
        known_weather.push_back(hash);
    std::uint32_t logged_weather = 0, logged_radio = 0;
    const nrp::places::District* logged_place = nullptr;
    std::uint64_t logged_vehicle = 0;
    nrp::catalogue::File catalogue;
    bool catalogue_open = false;
    auto open_catalogue = [&] {
        if (!g_config.catalogue || catalogue_open)
            return;
        catalogue.open(beside(L"waink-native-discord-presence-catalogue.tsv"));
        catalogue_open = true;
        NRP_LOG("catalogue: waink-native-discord-presence-catalogue.tsv holds %zu stations, songs and episodes", catalogue.size());
    };
    open_catalogue();
    ULONGLONG last_send = 0, next_connect = 0, next_refresh = 0;
    int failures = 0;
    std::string last_problem;
    for (;;) {
        const ULONGLONG now = GetTickCount64();
        if (nrp::menu::changed()) { // the in-game menu wrote the settings file: use it from now on
            g_config = nrp::Config::from(nrp::Ini::load(beside(L"waink-native-discord-presence.ini")));
            configure_game();
            open_catalogue();
            nrp::system::refresh(system, g_config);
            NRP_LOG("settings: changed in the menu, now in use");
        }
        if (now >= next_refresh) {
            nrp::system::refresh(system, g_config);
            next_refresh = now + 5000;
        }
        nrp::Inputs in;
        in.snapshot = nrp::game::latest();
        in.now = now;
        in.last_script_call = nrp::tick::last_script_call();
        in.paused_known = nrp::engine::paused(in.paused);
        in.system = system;
        in.started = g_started;
        if (in.snapshot.weather_read) {
            const std::uint32_t now_type = in.snapshot.weather_blend >= 0.5f ? in.snapshot.weather_to : in.snapshot.weather_from;
            in.weather = nrp::weather::named_type(now_type, known_weather);
            if (g_config.debug && now_type != logged_weather) {
                const auto name = g_config.weather.find(in.weather);
                NRP_LOG("debug: weather type 0x%08X is %s", now_type, name == g_config.weather.end() ? "not known" : name->second.c_str());
                logged_weather = now_type;
            }
        }
        if (g_config.debug && in.snapshot.radio_read && in.snapshot.radio != logged_radio) {
            const auto name = g_config.radio.find(in.snapshot.radio);
            if (in.snapshot.radio)
                NRP_LOG("debug: radio station 0x%08X is %s", in.snapshot.radio,
                    name == g_config.radio.end() ? "not known: add it under [radio]" : name->second.c_str());
            logged_radio = in.snapshot.radio;
        }
        if (g_config.catalogue && in.snapshot.radio_read && in.snapshot.radio) {
            nrp::catalogue::Entry entry;
            entry.station = in.snapshot.radio;
            if (const auto name = g_config.radio.find(entry.station); name != g_config.radio.end())
                entry.station_name = name->second;
            if (in.snapshot.song_read) {
                entry.title = in.snapshot.title;
                entry.artist = in.snapshot.artist;
                entry.labels[0] = in.snapshot.labels[0];
                entry.labels[1] = in.snapshot.labels[1];
            }
            if (catalogue.add(entry)) {
                char hash[16];
                std::snprintf(hash, sizeof hash, "0x%08X", entry.station);
                std::string what = entry.station_name.empty() ? std::string("station ") + hash : entry.station_name;
                if (!entry.title.empty() || !entry.artist.empty())
                    what += ": " + entry.title + (entry.artist.empty() ? "" : " by " + entry.artist);
                NRP_LOG("catalogue: %s", what.c_str());
            }
        }
        if (g_config.debug && in.snapshot.vehicle_read && in.snapshot.vehicle_model != logged_vehicle) {
            const auto mine = g_config.vehicles.find(in.snapshot.vehicle_model);
            const char* known = nrp::vehicles::find(in.snapshot.vehicle_model);
            NRP_LOG("debug: vehicle 0x%016llX is %s", static_cast<unsigned long long>(in.snapshot.vehicle_model),
                mine != g_config.vehicles.end() ? mine->second.c_str() : known ? known : "not known: add it under [vehicles]");
            logged_vehicle = in.snapshot.vehicle_model;
        }
        if (g_config.debug && in.snapshot.position_read) {
            const nrp::places::District* place = nrp::places::find(in.snapshot.x, in.snapshot.y);
            if (place != logged_place) {
                NRP_LOG("debug: at %.0f, %.0f: %s", in.snapshot.x, in.snapshot.y, place ? place->shown : "no district near");
                logged_place = place;
            }
        }
        const nrp::Activity activity = nrp::presence::build(in, g_config);
        const nrp::Activity coarse = nrp::presence::build(in, g_config, true);
        nrp::menu::preview(activity.details, activity.state, activity.large_text);

        std::string why;
        if (!ipc.connected() && now >= next_connect) {
            if (ipc.connect(g_config.client_id, why)) {
                NRP_LOG("discord: connected");
                sent = false;
                failures = 0;
            } else {
                if (failures % 40 == 0) // the first time, then every ten minutes
                    NRP_LOG("discord: %s; trying again every 15 s", why.c_str());
                ++failures;
                next_connect = now + 15000;
            }
        }
        if (ipc.connected()) {
            why.clear();
            if (!ipc.pump(why)) {
                NRP_LOG("discord: %s", why.c_str());
                next_connect = now + 5000;
            } else if (!why.empty() && why != last_problem) {
                NRP_LOG("discord: %s", why.c_str());
                last_problem = why;
            }
        }
        // Discord takes five updates in 20 seconds: one at most every four. The clock and the fps change
        // all the time, so a change in them alone is sent at most every 30.
        const bool changed = !(coarse == last_coarse);
        const bool minor_changed = !(activity == last);
        if (ipc.connected() && (!sent || (changed && now - last_send >= 4000) || (minor_changed && now - last_send >= 30000))) {
            if (ipc.set_activity(activity, why)) {
                if (g_config.debug || !sent)
                    NRP_LOG("discord: \"%s\" / \"%s\" / hover \"%s\"", activity.details.c_str(), activity.state.c_str(),
                        activity.large_text.c_str());
                last = activity;
                last_coarse = coarse;
                sent = true;
                last_send = now;
            } else {
                NRP_LOG("discord: %s", why.c_str());
            }
        }
        nrp::menu::wait(1000); // a second, or less when the menu changes a setting
    }
}

DWORD WINAPI start(void*)
{
    nrp::log::open(beside(L"waink-native-discord-presence.log"));
    g_config = nrp::Config::from(nrp::Ini::load(beside(L"waink-native-discord-presence.ini")));
    g_started = process_started();
    NRP_LOG("waink-native-discord-presence " NRP_VERSION " loaded; Discord application %s%s", g_config.client_id.c_str(),
        g_config.debug ? "; debug on" : "");
    if (HANDLE thread = CreateThread(nullptr, 0, &presence_thread, nullptr, 0, nullptr))
        CloseHandle(thread);
    nrp::menu::start(g_self, beside(L"waink-native-discord-presence.ini"), g_config.menu_key);

    // The runner loads mods before it maps the title: wait for the title, then for its code.
    bool scanned = false;
    for (int i = 0; i < 1200 && !scanned; ++i) { // ten minutes
        for (const nrp::natives::Title& title : nrp::natives::find_titles())
            if ((scanned = nrp::natives::init(title)) != false) {
                NRP_LOG("title at 0x%llX, 0x%zX bytes", static_cast<unsigned long long>(title.base), title.size);
                break;
            }
        if (!scanned)
            Sleep(500);
    }
    if (!scanned) {
        NRP_LOG("no title with script natives was mapped in ten minutes: the presence stays at \"In menus\"");
        return 0;
    }
    // Always, so the menu can turn the experimental parts on during play: it only checks the engine
    // functions' bytes, and they stay off on any build but 1.0.2.1.
    nrp::engine::init();
    nrp::weather::init();
    configure_game();
    const int hooked = nrp::tick::install(g_config.tick_natives, &nrp::game::sample, 250);
    NRP_LOG(hooked ? "tick: %d natives detoured, waiting for a game script to call one" : "tick: no native could be detoured (%d): no game state",
        hooked);
    return 0;
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, void*)
{
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = self;
        DisableThreadLibraryCalls(self);
        if (HANDLE thread = CreateThread(nullptr, 0, &start, nullptr, 0, nullptr))
            CloseHandle(thread);
    }
    return TRUE;
}
