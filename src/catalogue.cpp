#include "catalogue.hpp"

#include <windows.h>

#include <cstdio>
#include <sstream>
#include <vector>

namespace nrp::catalogue {

namespace {

constexpr int kColumns = 8; // first_seen, station_hash, station, title, artist, id, title_label, artist_label

std::string field(const std::string& s)
{
    std::string out = s;
    for (char& c : out)
        if (c == '\t' || c == '\r' || c == '\n')
            c = ' ';
    return out;
}

std::string hex(std::uint32_t v, bool zero_empty)
{
    if (zero_empty && !v)
        return {};
    char text[16];
    std::snprintf(text, sizeof text, "0x%08X", v);
    return text;
}

std::vector<std::string> split(const std::string& s, char by)
{
    std::vector<std::string> parts;
    std::size_t at = 0;
    for (;;) {
        const std::size_t next = s.find(by, at);
        parts.push_back(s.substr(at, next == std::string::npos ? std::string::npos : next - at));
        if (next == std::string::npos)
            return parts;
        at = next + 1;
    }
}

std::string now_local()
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    char text[32];
    std::snprintf(text, sizeof text, "%04u-%02u-%02u %02u:%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
    return text;
}

} // namespace

int label_id(std::uint32_t label, char suffix)
{
    if (!label)
        return -1;
    char digits[8];
    for (int n = 0; n < 1000000; ++n) {
        int len = 0;
        for (int v = n; len == 0 || v; v /= 10)
            digits[len++] = static_cast<char>('0' + v % 10);
        // joaat, lower case: the digits most significant first, then the suffix
        std::uint32_t h = 0;
        auto mix = [&h](char c) {
            h += static_cast<unsigned char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
            h += h << 10;
            h ^= h >> 6;
        };
        for (int i = len - 1; i >= 0; --i)
            mix(digits[i]);
        mix(suffix);
        h += h << 3;
        h ^= h >> 11;
        h += h << 15;
        if (h == label)
            return n;
    }
    return -1;
}

std::string key(std::uint32_t station, const std::string& title, const std::string& artist)
{
    return hex(station, false) + '\t' + field(title) + '\t' + field(artist);
}

std::string header()
{
    return "# waink-native-discord-presence catalogue: each radio station, song and podcast episode met, once each.\n"
           "# A line with no title or artist is the station itself. id is the number of the game's text\n"
           "# labels <id>S (title) and <id>A (artist); the labels' hashes follow it.\n"
           "first_seen\tstation_hash\tstation\ttitle\tartist\tid\ttitle_label\tartist_label\n";
}

std::string line(const Entry& e, const std::string& when)
{
    int id = label_id(e.labels[0], 'S');
    if (id < 0)
        id = label_id(e.labels[1], 'A');
    return field(when) + '\t' + hex(e.station, false) + '\t' + field(e.station_name) + '\t' + field(e.title) + '\t' + field(e.artist) +
        '\t' + (id >= 0 ? std::to_string(id) : std::string()) + '\t' + hex(e.labels[0], true) + '\t' + hex(e.labels[1], true) + '\n';
}

std::set<std::string> keys_of(const std::string& text)
{
    std::set<std::string> keys;
    std::istringstream in(text);
    std::string row;
    while (std::getline(in, row)) {
        if (!row.empty() && row.back() == '\r')
            row.pop_back();
        if (row.empty() || row[0] == '#' || row.rfind("first_seen\t", 0) == 0)
            continue;
        const std::vector<std::string> cols = split(row, '\t');
        if (cols.size() < kColumns - 3) // up to the artist
            continue;
        const std::uint32_t station = static_cast<std::uint32_t>(std::strtoul(cols[1].c_str(), nullptr, 16));
        keys.insert(key(station, cols[3], cols[4]));
    }
    return keys;
}

void File::open(const std::wstring& path)
{
    path_ = path;
    std::string text;
    if (FILE* f = _wfopen(path.c_str(), L"rb")) {
        char buffer[4096];
        for (std::size_t n; (n = std::fread(buffer, 1, sizeof buffer, f)) > 0;)
            text.append(buffer, n);
        std::fclose(f);
    }
    keys_ = keys_of(text);
    if (text.empty()) {
        if (FILE* f = _wfopen(path.c_str(), L"wb")) {
            const std::string h = header();
            std::fwrite(h.data(), 1, h.size(), f);
            std::fclose(f);
        }
    }
    open_ = true;
}

bool File::add(const Entry& e)
{
    if (!open_)
        return false;
    const std::string k = key(e.station, e.title, e.artist);
    if (keys_.count(k))
        return false;
    FILE* f = _wfopen(path_.c_str(), L"ab");
    if (!f)
        return false;
    const std::string row = line(e, now_local());
    const bool ok = std::fwrite(row.data(), 1, row.size(), f) == row.size();
    std::fclose(f);
    if (ok)
        keys_.insert(k);
    return ok;
}

} // namespace nrp::catalogue
