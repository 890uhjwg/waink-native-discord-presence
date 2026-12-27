// Telling which runner the game runs under, and reading its graphics settings, from inside the
// game's process. Pure: the process's exe, command line, environment and files come in through
// `Environment`, so the tests can give fakes.
//
// Where each runner keeps what (from their sources and releases):
// - Vodka, larp, LarpCity, Dagorhir: <data>\7952987A\settings.ini (upscaler, upscaler_mode,
//   frame_generation, frame_generator, frame_rate), <data> being %LARP_DATA_DIR%, else <exe dir>\data,
//   else %LOCALAPPDATA%\larp\data; a LARP_* variable overrides its key; LARP_RESOLUTION=WxH.
// - larp-more-better: the TOML file given with --config (else %LARP_CONFIG%, else lmb.toml beside
//   bin\): [display] resolution, [graphics] upscaler, upscaler_mode, ray_reconstruction, fg_multiplier,
//   fg_backend, [meta] launcher_preset. bin\version.json has its version.
// - Clancy: %CLANCY_DATA_DIR%\7952987A\settings.ini (else <root>\data\...) with CLANCY_* overrides;
//   <root>\VERSION.
// - Darner, VIctory: DARNER_MENU_* / VICTORY_MENU_* variables (RES, DLSS, FRAMEGEN, FG_TYPE, PRESET).
// - Mothercore: <root>\VERSION. XCL: nothing.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "presence.hpp"

namespace nrp::runners {

struct Environment {
    std::wstring exe;               // the process's exe, full path
    std::vector<std::wstring> args; // its command line, args[0] the exe
    std::function<std::string(const char* name)> env;           // a variable, "" when unset
    std::function<std::string(const std::wstring& path)> read;  // a file's text, "" when missing
    std::function<bool(const std::wstring& path)> is_dir;
    std::wstring local_app_data;    // %LOCALAPPDATA%
};

enum class Family { Unknown, Larp, LarpMoreBetter, Clancy, Darner, Victory, Mothercore, Xcl };

struct Runner {
    Family family = Family::Unknown;
    std::string name;
    std::string version;
    std::wstring settings; // the settings file it reads, if any
};

// The runner the game runs under. `named` is the [runner] name setting: "auto" or "" finds it from the
// exe, its command line and environment; a known name (vodka, larp, larp-more-better or lmb,
// LarpCity, Dagorhir, Clancy, Darner, VIctory, Mothercore, XCL) says which one it is; any other
// text is shown as the name, with the settings found as for "auto".
Runner identify(const Environment& e, const std::string& named = "");

// The runner's graphics settings as display text (System's runner fields filled from `runner`).
System read_settings(const Runner& runner, const Environment& e);

// Display text.
std::string title_case(const std::string& setting);                    // "ultra performance" -> "Ultra Performance"
std::string upscaler_text(const std::string& upscaler, const std::string& mode); // "dlss", "balanced" -> "DLSS Balanced"
int multiplier(const std::string& setting);                            // "2x", "2" -> 2; "off", "0" -> 0
std::string framegen_text(const std::string& generator, int multiplier); // "dlss", 2 -> "DLSS FG 2x"
std::string resolution_text(const std::string& setting);               // "3840x2160" -> "3840×2160", "4k" -> "4K"

} // namespace nrp::runners
