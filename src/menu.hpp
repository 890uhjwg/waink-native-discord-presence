// The in-game settings menu: a panel laid over the game's window, opened with Insert (or
// [advanced] menu_key), driven by the keyboard. Each change is written to the settings file at
// once, and the presence picks it up and sends it to Discord.
#pragma once

#include <windows.h>

#include <string>

namespace nrp::menu {

// Starts the menu on a thread of its own; key 0 leaves it off.
void start(HINSTANCE self, const std::wstring& ini_path, unsigned key);

// True once after the menu has changed the settings file: read it again.
bool changed();

// What the presence is now, shown live at the foot of the menu: the two lines and the hover text.
void preview(const std::string& details, const std::string& state, const std::string& hover);

// Waits up to `ms`, or until the menu changes a setting, so its preview follows at once.
void wait(unsigned ms);

} // namespace nrp::menu
