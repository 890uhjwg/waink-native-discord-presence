// [experimental] catalogue = 1: every radio station, song and podcast episode the mod meets, written
// once each to waink-native-discord-presence-catalogue.tsv beside the DLL, for naming and cataloguing later.
// The file is kept across sessions: what it holds already is not written again.
#pragma once

#include <cstdint>
#include <set>
#include <string>

namespace nrp::catalogue {

struct Entry {
    std::uint32_t station = 0;    // the station's name hash
    std::string station_name;     // what [radio] calls it; empty when it has no name yet
    std::string title, artist;    // as the radio wheel shows them; both empty for the station alone
    std::uint32_t labels[2] = {}; // the text labels' hashes, joaat("<id>S") and joaat("<id>A")
};

// The number behind a radio text label: n where joaat(n followed by `suffix`) is `label`, for n below
// 1000000; -1 when there is none.
int label_id(std::uint32_t label, char suffix);

// What makes two entries the same: the station and the text.
std::string key(std::uint32_t station, const std::string& title, const std::string& artist);

// The file's first lines, and one line for an entry (tab-separated; tabs and line breaks inside a field
// become spaces). `when` is the local time it was first met.
std::string header();
std::string line(const Entry& e, const std::string& when);

// The keys of the entries in a file written before.
std::set<std::string> keys_of(const std::string& text);

class File {
public:
    // Reads what the file holds already; a new file starts with header().
    void open(const std::wstring& path);
    // Writes the entry when it is new. False when it was there already, or could not be written.
    bool add(const Entry& e);
    std::size_t size() const { return keys_.size(); }

private:
    std::wstring path_;
    std::set<std::string> keys_;
    bool open_ = false;
};

} // namespace nrp::catalogue
