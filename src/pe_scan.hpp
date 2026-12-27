// Finding the title's script natives in its own code, for whatever build is running.
//
// Every native handler starts (within its prologue) with the profiler gate
// `cmp dword ptr [rcx+10h], 0` and then `js`; the `js` target loads the native's own 64-bit hash
// with `mov r64, imm64`. Walking the image's .pdata function list (and, for leaf handlers that have
// no .pdata entry, every 16th byte of its code) and reading that hash gives hash -> handler.
// The method is x3Vice's (src/natives.rs, github.com/Alexr03/x3Vice, MIT), itself after VISE's
// core_dll.cpp (github.com/letilav0/VISE, MIT).
//
// Nothing here touches the process: it reads a view of a mapped image, so the tests run it on the
// title's exe read from disk.
#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace nrp::pe {

// A mapped image: bytes[rva] for rva < size. `readable`, when given, has one entry per 4 KiB page
// and says which may be read (a runner can leave pages of the title unmapped).
struct Image {
    const std::uint8_t* bytes = nullptr;
    std::size_t size = 0;
    const std::vector<bool>* readable = nullptr;

    bool ok(std::size_t rva, std::size_t count) const;
    std::uint32_t u32(std::size_t rva) const { return *reinterpret_cast<const std::uint32_t*>(bytes + rva); }
    std::uint16_t u16(std::size_t rva) const { return *reinterpret_cast<const std::uint16_t*>(bytes + rva); }
};

using Handlers = std::unordered_map<std::uint64_t, std::uint32_t>; // native hash -> handler RVA

// The hash the handler at `rva` loads, or 0 when the code there is not a native handler. `length`
// is the function's length, so the next function's gate is never taken for this one's.
std::uint64_t hash_at_entry(const Image& image, std::size_t rva, std::size_t length);

// Every native handler of the image.
Handlers scan_handlers(const Image& image);

// The lock every native handler takes first: handlers start with `lea r64, [rip+lock]` and
// `call acquire`, and the call most of them make after that is the release.
struct Lock {
    std::uint32_t lock = 0, acquire = 0, release = 0;
    int votes = 0;
};
Lock find_lock(const Image& image, const Handlers& handlers);

std::uint64_t fnv1a64(const std::uint8_t* bytes, std::size_t count);

} // namespace nrp::pe
