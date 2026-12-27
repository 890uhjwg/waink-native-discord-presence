// The title in memory, and calling its script natives by hash.
//
// A native's handler is an ordinary function that takes, in rcx, where its argument cells are,
// where its result goes and how many cells there are. Natives must be called on a thread where the
// game's scripts run, so they are only called from the tick (tick.hpp).
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "pe_scan.hpp"

namespace nrp::natives {

struct Title {
    std::uintptr_t base = 0;
    std::size_t size = 0;
};

// Modules that may be the title: every one of 64 MiB or more, largest first (the 1.0.2.1 title is
// 0xB06D000 bytes; a runner's converted copy is larger). init() tells which one has the natives.
std::vector<Title> find_titles();

// Which of the image's 4 KiB pages may be read now.
std::vector<bool> readable_pages(const Title& title);

// Scans the title for its native handlers and their lock. False when too few were found, as while
// the runner is still putting the title's code in place: try again later.
bool init(const Title& title);

const Title& title();
const pe::Image& image(); // the title as scanned
std::size_t count();
std::uintptr_t handler(std::uint64_t hash); // absolute address, or 0
const pe::Lock& lock(); // the lock every handler takes, and its acquire and release (RVAs)

// One call. Entity handles and vectors take two cells.
struct Call {
    alignas(32) std::uint64_t args[32] = {}; // handlers store vectors with aligned AVX moves
    alignas(32) std::uint64_t ret[32] = {};
    int count = 0;

    Call& u64(std::uint64_t v);
    Call& i32(std::int32_t v) { return u64(static_cast<std::uint32_t>(v)); }
    Call& handle(const std::uint64_t h[2]) { return u64(h[0]).u64(h[1]); }

    // False when the native is missing, or faulted now or before (it is not called again).
    bool run(std::uint64_t hash);

    bool b() const { return (ret[0] & 0xFF) != 0; }
    float f() const { float v; std::memcpy(&v, &ret[0], sizeof v); return v; }
    std::int32_t i() const { return static_cast<std::int32_t>(ret[0]); }
    std::uint32_t u() const { return static_cast<std::uint32_t>(ret[0]); }
};

} // namespace nrp::natives
