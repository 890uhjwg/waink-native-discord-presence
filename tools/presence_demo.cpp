// Sets a sample presence through the Discord client running on this computer, then clears it:
//   presence_demo [seconds=20] [client id]
// It shows on your Discord profile while it runs, as the mod's presence would.
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>

#include "config.hpp"
#include "discord_ipc.hpp"
#include "presence.hpp"

int main(int argc, char** argv)
{
    SetConsoleOutputCP(CP_UTF8);
    const int seconds = argc > 1 ? std::atoi(argv[1]) : 20;
    nrp::Config config;
    if (argc > 2)
        config.client_id = argv[2];

    nrp::Inputs in;
    in.now = 100000;
    in.last_script_call = in.now - 100;
    in.snapshot.player = true;
    in.snapshot.character = 0xD058819F; // Lucia
    in.snapshot.in_vehicle = true;
    in.snapshot.wanted = 3;
    in.snapshot.fps = 60.0f;
    in.system = {"Vodka", "0.7.2", "2560\xC3\x97" "1440", "Very high", "DLSS Quality", "FG 2x"};
    in.started = static_cast<std::int64_t>(std::time(nullptr)) - 754;
    const nrp::Activity activity = nrp::presence::build(in, config);
    std::printf("details: %s\nstate:   %s\nhover:   %s\nimage:   %s\n", activity.details.c_str(), activity.state.c_str(),
        activity.large_text.c_str(), activity.large_image.c_str());

    nrp::discord::Ipc ipc;
    std::string why;
    if (!ipc.connect(config.client_id, why)) {
        std::printf("not connected: %s\n", why.c_str());
        return 1;
    }
    std::printf("connected to Discord as application %s\n", config.client_id.c_str());
    if (!ipc.set_activity(activity, why)) {
        std::printf("SET_ACTIVITY failed: %s\n", why.c_str());
        return 1;
    }
    for (int i = 0; i < seconds * 4; ++i) {
        why.clear();
        if (!ipc.pump(why)) {
            std::printf("lost the connection: %s\n", why.c_str());
            return 1;
        }
        if (!why.empty())
            std::printf("%s\n", why.c_str());
        Sleep(250);
    }
    ipc.clear(why);
    Sleep(500);
    std::printf("cleared\n");
    return 0;
}
