// The log file beside the DLL. Every line is flushed at once: when the game crashes, the last line
// written is the last thing that happened.
#pragma once

#include <string>

namespace nrp::log {

void open(const std::wstring& path);
void write(const char* format, ...);

} // namespace nrp::log

#define NRP_LOG(...) ::nrp::log::write(__VA_ARGS__)
