#include "weather_table.hpp"

#include <algorithm>
#include <cstring>
#include <unordered_map>

namespace nrp::weather_table {

namespace {

// The parameters twins share: every word but the hash (0) and the angle (4).
bool same_parameters(const Entry& a, const Entry& b)
{
    for (std::size_t i = 1; i < kDefinitionWords; ++i)
        if (i != 4 && a.definition[i] != b.definition[i])
            return false;
    return true;
}

std::int32_t rel32(const pe::Image& image, std::size_t rva) { return static_cast<std::int32_t>(image.u32(rva)); }

} // namespace

std::vector<std::uint32_t> resolve(const std::vector<Entry>& entries, const std::vector<std::uint32_t>& known)
{
    auto is_known = [&](std::uint32_t h) { return h && std::find(known.begin(), known.end(), h) != known.end(); };
    // The named types' own entries, whose definitions the variants are matched against.
    std::vector<const Entry*> named;
    for (const Entry& e : entries)
        if (is_known(e.hash) && e.definition_read)
            named.push_back(&e);
    std::vector<std::uint32_t> out(entries.size(), 0);
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const Entry& e = entries[i];
        if (is_known(e.hash)) {
            out[i] = e.hash;
        } else if (e.definition_read && is_known(e.definition[0])) {
            out[i] = e.definition[0];
        } else if (e.definition_read) {
            for (const Entry* n : named)
                if (same_parameters(e, *n)) {
                    out[i] = n->hash;
                    break;
                }
        }
    }
    return out;
}

bool locate(const pe::Image& image, std::uint32_t handler_rva, Location& out)
{
    // The handler calls the lock's acquire, then the engine function: try each call in its first bytes.
    for (std::size_t at = handler_rva; at + 5 <= handler_rva + 0x50u; ++at) {
        if (!image.ok(at, 5) || image.bytes[at] != 0xE8)
            continue;
        const std::int64_t target = static_cast<std::int64_t>(at) + 5 + rel32(image, at + 1);
        if (target <= 0 || !image.ok(static_cast<std::size_t>(target), 17))
            continue;
        const std::size_t t = static_cast<std::size_t>(target);
        const std::uint8_t* code = image.bytes + t;
        // mov eax, [rip+d]; mov r9, [rip+d]; imul rax, rax, 38h
        if (code[0] == 0x8B && code[1] == 0x05 && code[6] == 0x4C && code[7] == 0x8B && code[8] == 0x0D && code[13] == 0x48 &&
            code[14] == 0x6B && code[15] == 0xC0 && code[16] == kEntrySize) {
            out.index = static_cast<std::uint32_t>(static_cast<std::int64_t>(t) + 6 + rel32(image, t + 2));
            out.table = static_cast<std::uint32_t>(static_cast<std::int64_t>(t) + 13 + rel32(image, t + 9));
            return out.index && out.table;
        }
    }
    return false;
}

} // namespace nrp::weather_table
