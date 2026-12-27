// Changing one setting in the settings file, as the in-game menu does, and leaving the rest of the
// file as it was: its comments, its order, the spacing of each line and its line endings.
#pragma once

#include <string>

namespace nrp::ini_edit {

// The text with [section] key set to value. The section's line for the key is changed (the last,
// which is the one Ini::parse keeps); failing that, a commented-out "; key = ..." line of the section
// is brought back, so the note above it stays with it; failing that, the line goes at the end of the
// section, or in a new section at the end of the file.
std::string set(const std::string& text, const std::string& section, const std::string& key, const std::string& value);

// The text with [section] key commented out ("; key = value"), so its default, or the preset's, applies.
std::string unset(const std::string& text, const std::string& section, const std::string& key);

// The file's bytes; empty when it is not there.
std::string read(const std::wstring& path);

// Writes the file whole: to a file beside it first, then in its place, so it is never left half written.
bool save(const std::wstring& path, const std::string& text);

} // namespace nrp::ini_edit
