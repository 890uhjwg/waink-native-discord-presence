#include "weather.hpp"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <mutex>
#include <unordered_map>

#include "log.hpp"
#include "natives.hpp"
#include "weather_table.hpp"

namespace nrp::weather {

namespace {

constexpr std::uint64_t kCurrWeatherState = 0xCBD0EB0DF539864D; // MISC::GET_CURR_WEATHER_STATE (Hash*, Hash*, float*)

std::uintptr_t g_table_pointer = 0; // where the title keeps the table's address
std::mutex g_mutex;
std::unordered_map<std::uint32_t, std::uint32_t> g_named; // entry hash -> named type
ULONGLONG g_last_read = 0;

bool copy(const void* from, void* to, std::size_t bytes)
{
    __try {
        std::memcpy(to, from, bytes);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// The table as it is now. The entry count is the word 0x38 bytes before the table pointer.
bool read_table(std::vector<weather_table::Entry>& out)
{
    std::uint32_t count = 0;
    std::uintptr_t table = 0;
    if (!copy(reinterpret_cast<const void*>(g_table_pointer - 0x38), &count, 4) || !copy(reinterpret_cast<const void*>(g_table_pointer), &table, 8))
        return false;
    if (!count || count > 1024 || table < 0x10000)
        return false;
    out.assign(count, {});
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uintptr_t entry = table + i * weather_table::kEntrySize;
        std::uintptr_t definition = 0;
        if (!copy(reinterpret_cast<const void*>(entry), &out[i].hash, 4))
            return false;
        if (copy(reinterpret_cast<const void*>(entry + weather_table::kEntryDefinition), &definition, 8) && definition > 0x10000)
            out[i].definition_read = copy(reinterpret_cast<const void*>(definition), out[i].definition, sizeof out[i].definition);
    }
    return true;
}

} // namespace

bool init()
{
    const std::uintptr_t handler = natives::handler(kCurrWeatherState);
    weather_table::Location where;
    if (!handler || !weather_table::locate(natives::image(), static_cast<std::uint32_t>(handler - natives::title().base), where)) {
        NRP_LOG("weather: the weather table was not found; only the plain weather types will be named");
        return false;
    }
    g_table_pointer = natives::title().base + where.table;
    NRP_LOG("weather: the weather table's pointer is at +0x%X", where.table);
    return true;
}

std::uint32_t named_type(std::uint32_t entry_hash, const std::vector<std::uint32_t>& known)
{
    if (std::find(known.begin(), known.end(), entry_hash) != known.end())
        return entry_hash;
    if (!g_table_pointer || !entry_hash)
        return 0;
    std::lock_guard<std::mutex> hold(g_mutex);
    if (const auto it = g_named.find(entry_hash); it != g_named.end())
        return it->second;
    // Not seen before: read the table again, at most every ten seconds.
    const ULONGLONG now = GetTickCount64();
    if (g_last_read && now - g_last_read < 10000)
        return 0;
    g_last_read = now;
    std::vector<weather_table::Entry> entries;
    if (!read_table(entries))
        return 0;
    const std::vector<std::uint32_t> names = weather_table::resolve(entries, known);
    g_named.clear();
    int direct = 0, matched = 0, unknown = 0;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        g_named[entries[i].hash] = names[i];
        (names[i] == 0 ? unknown : names[i] == entries[i].hash ? direct : matched)++;
    }
    NRP_LOG("weather: %zu weather types: %d by name, %d by their parameters, %d unknown", entries.size(), direct, matched, unknown);
    const auto it = g_named.find(entry_hash);
    return it == g_named.end() ? 0 : it->second;
}

} // namespace nrp::weather
