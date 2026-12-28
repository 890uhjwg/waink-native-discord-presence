#include "tick.hpp"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <intrin.h>
#include <iterator>
#include <string>

#include "engine_table.hpp"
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

// A module that runs the game's scripts in place of the game's own script thread function: one whose
// code that function's start now jumps to. VISE's vise_core.dll does, and makes the scripts' native
// calls itself, through a stub the stack walk cannot see past, so through_title never finds the game.
// Looked for at the first call from outside the game, then again every few seconds until found (a
// loader may come in late).
std::atomic<std::uintptr_t> g_runner_base{0}, g_runner_end{0};
std::atomic<std::uint64_t> g_runner_looked{0};

std::string where(const void* at);

void find_runner()
{
    using namespace engine_table;
    const pe::Image& image = natives::image();
    if (!image.ok(kScriptThreadRun, sizeof kScriptThreadRunHead + sizeof kScriptThreadRunBody))
        return;
    const std::uint8_t* code = image.bytes + kScriptThreadRun;
    if (std::memcmp(code + sizeof kScriptThreadRunHead, kScriptThreadRunBody, sizeof kScriptThreadRunBody) != 0)
        return; // not build 1.0.2.1
    if (std::memcmp(code, kScriptThreadRunHead, sizeof kScriptThreadRunHead) == 0)
        return; // the game's own start: nothing runs the scripts in its place
    const std::uintptr_t to = hook::follow_jumps(natives::title().base + kScriptThreadRun);
    void* base = nullptr;
    if (!to || !RtlPcToFileHeader(reinterpret_cast<void*>(to), &base) || !base || in_title(base) || in_self(base))
        return;
    std::uintptr_t size = 0;
    __try {
        const auto* dos = static_cast<const IMAGE_DOS_HEADER*>(base);
        size = reinterpret_cast<const IMAGE_NT_HEADERS*>(static_cast<const std::uint8_t*>(base) + dos->e_lfanew)->OptionalHeader.SizeOfImage;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    if (!size)
        return;
    g_runner_end.store(reinterpret_cast<std::uintptr_t>(base) + size, std::memory_order_relaxed);
    g_runner_base.store(reinterpret_cast<std::uintptr_t>(base), std::memory_order_release);
}

bool from_runner(const void* caller)
{
    std::uintptr_t base = g_runner_base.load(std::memory_order_acquire);
    if (!base) {
        const std::uint64_t now = GetTickCount64(), looked = g_runner_looked.load(std::memory_order_relaxed);
        if (looked && now - looked < 5000)
            return false;
        g_runner_looked.store(now, std::memory_order_relaxed);
        find_runner();
        base = g_runner_base.load(std::memory_order_acquire);
        if (!base)
            return false;
        NRP_LOG("tick: the game's script thread function jumps to %s, which runs the game's scripts (VISE does): its calls count as theirs",
            where(reinterpret_cast<void*>(hook::follow_jumps(natives::title().base + engine_table::kScriptThreadRun))).c_str());
    }
    const auto at = reinterpret_cast<std::uintptr_t>(caller);
    return at >= base && at < g_runner_end.load(std::memory_order_relaxed);
}

// A code address as the log names it: in the game, in a module, or neither.
std::string where(const void* at)
{
    char text[160];
    if (in_title(at)) {
        std::snprintf(text, sizeof text, "game+0x%llX", static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(at) - natives::title().base));
        return text;
    }
    void* base = nullptr;
    wchar_t path[MAX_PATH];
    if (RtlPcToFileHeader(const_cast<void*>(at), &base) && base && GetModuleFileNameW(static_cast<HMODULE>(base), path, MAX_PATH)) {
        const wchar_t* name = path;
        for (const wchar_t* c = path; *c; ++c)
            if (*c == L'\\' || *c == L'/')
                name = c + 1;
        std::string narrow;
        for (; *name; ++name)
            narrow += *name < 0x80 ? static_cast<char>(*name) : '?';
        std::snprintf(text, sizeof text, "%s+0x%llX", narrow.c_str(),
            static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(at) - reinterpret_cast<std::uintptr_t>(base)));
        return text;
    }
    std::snprintf(text, sizeof text, "0x%llX (no module)", static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(at)));
    return text;
}

// The first few calls not counted, and the frames above them: when Discord never leaves "In menus",
// this says what calls the game's natives in place of its scripts (another mod's script engine?).
std::atomic<int> g_not_counted{0};
void say_not_counted(const void* caller, int slot)
{
    if (g_not_counted.fetch_add(1, std::memory_order_relaxed) >= 3)
        return;
    void* frames[16];
    const USHORT got = RtlCaptureStackBackTrace(0, 16, frames, nullptr);
    std::string above;
    for (USHORT i = 0; i < got; ++i)
        if (!in_self(frames[i]))
            above += " < " + where(frames[i]);
    NRP_LOG("tick: native 0x%016llX called from %s, not counted as the game's scripts; frames above:%s",
        static_cast<unsigned long long>(g_native[slot]), where(caller).c_str(), above.empty() ? " none" : above.c_str());
}

void tick_from(void* caller, int slot)
{
    static thread_local bool inside = false; // the tick calls natives itself
    if (inside)
        return;
    if (!in_title(caller) && !from_runner(caller) && !through_title()) {
        say_not_counted(caller, slot);
        return;
    }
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
