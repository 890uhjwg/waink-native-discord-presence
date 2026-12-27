#include "pe_scan.hpp"

#include <algorithm>
#include <cstring>
#include <map>
#include <utility>

namespace nrp::pe {

namespace {
constexpr std::size_t kPage = 0x1000;
constexpr std::size_t kPrologue = 96; // the longest prologues save several XMM registers first
constexpr std::uint8_t kGate[4] = {0x83, 0x79, 0x10, 0x00}; // cmp dword ptr [rcx+10h], 0
} // namespace

bool Image::ok(std::size_t rva, std::size_t count) const
{
    if (!bytes || rva > size || count > size - rva)
        return false;
    if (!readable || count == 0)
        return true;
    for (std::size_t page = rva / kPage, last = (rva + count - 1) / kPage; page <= last; ++page)
        if (page >= readable->size() || !(*readable)[page])
            return false;
    return true;
}

std::uint64_t fnv1a64(const std::uint8_t* bytes, std::size_t count)
{
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    for (std::size_t i = 0; i < count; ++i)
        hash = (hash ^ bytes[i]) * 0x100000001b3ULL;
    return hash;
}

std::uint64_t hash_at_entry(const Image& image, std::size_t rva, std::size_t length)
{
    const std::size_t head_length = std::min(kPrologue + 18, length);
    if (head_length < sizeof kGate || !image.ok(rva, head_length))
        return 0;
    const std::uint8_t* head = image.bytes + rva;

    // The gate, wholly within the prologue.
    const std::size_t window = std::min(kPrologue, head_length);
    std::size_t gate_end = 0;
    for (std::size_t i = 0; i + sizeof kGate <= window; ++i)
        if (std::memcmp(head + i, kGate, sizeof kGate) == 0) {
            gate_end = i + sizeof kGate;
            break;
        }
    if (!gate_end)
        return 0;

    // `js rel8` or `js rel32` close behind it.
    std::int64_t target = -1;
    for (std::size_t i = gate_end; i < std::min(gate_end + 12, head_length - 1); ++i) {
        if (head[i] == 0x78) {
            target = static_cast<std::int64_t>(rva + i + 2) + static_cast<std::int8_t>(head[i + 1]);
            break;
        }
        if (head[i] == 0x0F && head[i + 1] == 0x88) {
            if (i + 6 > head_length)
                return 0;
            std::int32_t rel;
            std::memcpy(&rel, head + i + 2, 4);
            target = static_cast<std::int64_t>(rva + i + 6) + rel;
            break;
        }
    }
    if (target < 0 || !image.ok(static_cast<std::size_t>(target), 24))
        return 0;

    // `mov r64, imm64` (REX.W 48 or 49, B8..BF): the native's hash.
    const std::uint8_t* block = image.bytes + target;
    for (std::size_t k = 0; k + 10 <= 24; ++k) {
        if ((block[k] == 0x48 || block[k] == 0x49) && block[k + 1] >= 0xB8 && block[k + 1] <= 0xBF) {
            std::uint64_t imm;
            std::memcpy(&imm, block + k + 2, 8);
            if (imm)
                return imm;
        }
    }
    return 0;
}

Handlers scan_handlers(const Image& image)
{
    Handlers found;
    if (!image.ok(0, 0x400) || image.bytes[0] != 'M' || image.bytes[1] != 'Z')
        return found;
    const std::size_t nt = image.u32(0x3C);
    if (!image.ok(nt, 24 + 240) || image.u32(nt) != 0x00004550)
        return found;
    const std::size_t optional = nt + 24;

    // DataDirectory[3], the exception directory: 12-byte RUNTIME_FUNCTION entries.
    const std::size_t exceptions = image.u32(optional + 112 + 3 * 8), exceptions_size = image.u32(optional + 112 + 3 * 8 + 4);
    for (std::size_t i = 0; i < exceptions_size / 12; ++i) {
        const std::size_t at = exceptions + i * 12;
        if (!image.ok(at, 8))
            break;
        const std::uint32_t begin = image.u32(at), end = image.u32(at + 4);
        if (!begin || end <= begin)
            continue;
        if (const std::uint64_t hash = hash_at_entry(image, begin, end - begin))
            found.try_emplace(hash, begin);
    }

    // Leaf handlers have no unwind data: they start with the gate itself, on a 16-byte boundary.
    const std::size_t sections = image.u16(nt + 6);
    const std::size_t first = optional + image.u16(nt + 20);
    for (std::size_t s = 0; s < sections; ++s) {
        const std::size_t header = first + s * 40;
        if (!image.ok(header, 40))
            break;
        const std::uint32_t virtual_size = image.u32(header + 8), va = image.u32(header + 12), flags = image.u32(header + 36);
        if (!(flags & 0x20000000)) // not executable
            continue;
        const std::size_t end = std::min<std::size_t>(static_cast<std::size_t>(va) + virtual_size, image.size);
        for (std::size_t rva = va; rva + sizeof kGate <= end; rva += 16) {
            if (!image.ok(rva, sizeof kGate)) {
                rva = (rva / kPage + 1) * kPage - 16; // the next page
                continue;
            }
            if (std::memcmp(image.bytes + rva, kGate, sizeof kGate) == 0)
                if (const std::uint64_t hash = hash_at_entry(image, rva, 24))
                    found.try_emplace(hash, static_cast<std::uint32_t>(rva));
        }
    }
    return found;
}

Lock find_lock(const Image& image, const Handlers& handlers)
{
    // (lock, acquire) -> how many handlers call each later target
    std::map<std::pair<std::int64_t, std::int64_t>, std::map<std::int64_t, int>> sites;
    auto rel32 = [&image](std::size_t at) {
        std::int32_t v;
        std::memcpy(&v, image.bytes + at, 4);
        return static_cast<std::int64_t>(v);
    };
    for (const auto& [hash, rva] : handlers) {
        (void)hash;
        constexpr std::size_t kCode = 512;
        if (!image.ok(rva, kCode))
            continue;
        const std::uint8_t* code = image.bytes + rva;
        std::size_t lea = 0, call = 0;
        bool hit = false;
        for (std::size_t i = 0; i < 48 && !hit; ++i) {
            // lea r64, [rip+disp32]: REX.W (48 or 4C), 8D, mod 00 rm 101
            if (!((code[i] == 0x48 || code[i] == 0x4C) && code[i + 1] == 0x8D && (code[i + 2] & 0xC7) == 0x05))
                continue;
            for (std::size_t j = i + 7; j <= i + 15; ++j)
                if (code[j] == 0xE8) {
                    lea = i, call = j, hit = true;
                    break;
                }
        }
        if (!hit)
            continue;
        const std::int64_t lock = static_cast<std::int64_t>(rva + lea + 7) + rel32(rva + lea + 3);
        const std::int64_t acquire = static_cast<std::int64_t>(rva + call + 5) + rel32(rva + call + 1);
        auto& targets = sites[{lock, acquire}];
        std::vector<std::int64_t> seen;
        for (std::size_t k = call + 5; k + 5 < kCode; ++k) {
            if (code[k] != 0xE8 && code[k] != 0xE9)
                continue;
            const std::int64_t to = static_cast<std::int64_t>(rva + k + 5) + rel32(rva + k + 1);
            if (to != acquire && std::find(seen.begin(), seen.end(), to) == seen.end()) {
                seen.push_back(to);
                ++targets[to];
            }
        }
    }
    Lock best;
    int best_site = 0;
    for (const auto& [site, targets] : sites) {
        for (const auto& [to, votes] : targets) {
            if (votes > best_site) {
                best_site = votes;
                best.lock = static_cast<std::uint32_t>(site.first);
                best.acquire = static_cast<std::uint32_t>(site.second);
                best.release = static_cast<std::uint32_t>(to);
                best.votes = votes;
            }
        }
    }
    const auto inside = [&image](std::uint32_t v) { return v > 0 && v < image.size; };
    if (!inside(best.lock) || !inside(best.acquire) || !inside(best.release))
        return {};
    return best;
}

} // namespace nrp::pe
