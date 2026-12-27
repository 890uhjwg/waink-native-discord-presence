// Naming the weather. Pure: the tests run it on made-up tables and on the exe from disk.
//
// GET_CURR_WEATHER_STATE gives the hashes of the weather the game blends from and to, and how far it
// is. Those are entries of the engine's weather table, 168 on build 1.0.2.1. Only 15 of them have
// names anyone knows (HIGHPRESSURE, SUNNY, RAIN...): the rest are variants. But every entry points at
// a definition, and a variant's definition has the same parameters as one of the named types (apart
// from one angle): definition 16, a variant the game uses in the evening, is HIGHPRESSURE's twin. So
// an entry is named after the named type whose definition it matches.
//
// The table's place is read from the game's own code: the engine function behind
// GET_CURR_WEATHER_STATE starts `mov eax, [current index]; mov r9, [table]; imul rax, rax, 38h`.
#pragma once

#include <cstdint>
#include <vector>

#include "pe_scan.hpp"

namespace nrp::weather_table {

constexpr std::size_t kEntrySize = 0x38;       // one table entry; its hash at +0
constexpr std::size_t kEntryDefinition = 0x28; // the entry's definition pointer
constexpr std::size_t kDefinitionWords = 10;   // the definition's first dwords: its hash, then its parameters

struct Entry {
    std::uint32_t hash = 0;
    std::uint32_t definition[kDefinitionWords] = {}; // [0] the definition's hash, [4] an angle (differs between twins)
    bool definition_read = false;
};

// Which named type each entry is: its own hash when that is a known name, else the known type whose
// definition has the same parameters, else 0. `known` are the hashes of the names (joaat).
std::vector<std::uint32_t> resolve(const std::vector<Entry>& entries, const std::vector<std::uint32_t>& known);

// From the GET_CURR_WEATHER_STATE handler at `handler_rva`: the RVAs of the current weather index
// (the next index is at +4, the blend at +8) and of the pointer to the table. False when the code is
// not as on 1.0.2.1.
struct Location {
    std::uint32_t index = 0;
    std::uint32_t table = 0;
};
bool locate(const pe::Image& image, std::uint32_t handler_rva, Location& out);

} // namespace nrp::weather_table
