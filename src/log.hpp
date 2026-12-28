// The log file beside the DLL. Every line is flushed at once: when the game crashes, the last line
// written is the last thing that happened.
//
// Players attach the log to bug reports, so it never names their Windows account: its folders are
// written as %LOCALAPPDATA%, %APPDATA% and %USERPROFILE%, and its name inside any other path as
// %USERNAME%, the way Explorer's address bar takes them.
#pragma once

#include <string>
#include <vector>

namespace nrp::log {

void open(const std::wstring& path);
void write(const char* format, ...);

// One thing the log does not write as it is: text (matched in any case, with either slash) and what
// goes in its place. A part matches only as a whole path part: after a slash, and not followed by
// more of a name.
struct Mask {
    std::string text, with;
    bool part = false;
};

// The masks for this Windows account, longest first.
std::vector<Mask> account_masks();
// line with masks applied; masks longest first, as account_masks gives them.
std::string scrub(const std::string& line, const std::vector<Mask>& masks);

} // namespace nrp::log

#define NRP_LOG(...) ::nrp::log::write(__VA_ARGS__)
