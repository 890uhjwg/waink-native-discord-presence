#include "tick.hpp"

#include <windows.h>

#include <atomic>
#include <intrin.h>
#include <iterator>

#include "hook.hpp"
#include "log.hpp"
#include "natives.hpp"

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace nrp::tick {

namespace {

constexpr int kSlots = 8;
using Handler = void (*)(void*);

std::atomic<Handler> g_original[kSlots] = {};
std::uint64_t g_native[kSlots] = {};
std::atomic<bool> g_said[kSlots] = {};
Callback g_on_tick = nullptr;
unsigned g_interval = 250;
std::atomic<std::uint64_t> g_last_call{0};
std::atomic<std::uint64_t> g_last_tick{0};
std::atomic_flag g_busy = ATOMIC_FLAG_INIT;

bool in_title(const void* at)
{
    const auto& t = natives::title();
    return reinterpret_cast<std::uintptr_t>(at) - t.base < t.size;
}

bool in_self(const void* at)
{
    const auto base = reinterpret_cast<std::uintptr_t>(&__ImageBase);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + __ImageBase.e_lfanew);
    return reinterpret_cast<std::uintptr_t>(at) - base < nt->OptionalHeader.SizeOfImage;
}

// Whether a call that did not come straight from the title came from it through another mod's
// detour of the same native: the title is then a frame or two further up. A mod's own call, from
// its own thread or script, has no title frame that close. (x3GPS's through_a_hook.)
bool through_title()
{
    constexpr int kFrames = 8, kOthers = 3;
    void* frames[kFrames];
    const USHORT got = RtlCaptureStackBackTrace(0, kFrames, frames, nullptr);
    int others = 0;
    for (USHORT i = 0; i < got; ++i) {
        if (in_self(frames[i]))
            continue;
        if (in_title(frames[i]))
            return true;
        if (++others == kOthers)
            return false;
    }
    return false;
}

void tick_from(void* caller, int slot)
{
    static thread_local bool inside = false; // the tick calls natives itself
    if (inside)
        return;
    if (!in_title(caller) && !through_title())
        return;
    const std::uint64_t now = GetTickCount64();
    g_last_call.store(now, std::memory_order_relaxed);
    if (now - g_last_tick.load(std::memory_order_relaxed) < g_interval || g_busy.test_and_set(std::memory_order_acquire))
        return;
    g_last_tick.store(now, std::memory_order_relaxed);
    inside = true;
    if (!g_said[slot].exchange(true))
        NRP_LOG("tick: game scripts call native 0x%016llX", static_cast<unsigned long long>(g_native[slot]));
    g_on_tick();
    inside = false;
    g_busy.clear(std::memory_order_release);
}

template <int N> void hook(void* frame)
{
    Handler original;
    while (!(original = g_original[N].load(std::memory_order_acquire))) // a call that raced the install
        _mm_pause();
    tick_from(_ReturnAddress(), N);
    original(frame);
}

constexpr Handler kHooks[kSlots] = {&hook<0>, &hook<1>, &hook<2>, &hook<3>, &hook<4>, &hook<5>, &hook<6>, &hook<7>};

} // namespace

int install(const std::vector<std::uint64_t>& natives_to_hook, Callback on_tick, unsigned interval_ms)
{
    g_on_tick = on_tick;
    g_interval = interval_ms;
    int hooked = 0;
    for (std::size_t i = 0; i < natives_to_hook.size() && hooked < kSlots; ++i) {
        const std::uint64_t hash = natives_to_hook[i];
        const std::uintptr_t handler = natives::handler(hash);
        if (!handler) {
            NRP_LOG("tick: native 0x%016llX is not in this build", static_cast<unsigned long long>(hash));
            continue;
        }
        g_native[hooked] = hash;
        // A call that comes between the jump going in and the store below waits in hook<N>.
        void* original = nullptr;
        if (!hook::detour(reinterpret_cast<void*>(handler), reinterpret_cast<void*>(kHooks[hooked]), &original)) {
            NRP_LOG("tick: native 0x%016llX starts with code this mod does not move (another mod's detour?): skipped",
                static_cast<unsigned long long>(hash));
            continue;
        }
        g_original[hooked].store(reinterpret_cast<Handler>(original), std::memory_order_release);
        ++hooked;
    }
    return hooked;
}

std::uint64_t last_script_call() { return g_last_call.load(std::memory_order_relaxed); }

} // namespace nrp::tick
