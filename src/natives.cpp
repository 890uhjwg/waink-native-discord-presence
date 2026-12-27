#include "natives.hpp"

#include <windows.h>
#include <psapi.h>

#include <algorithm>

#include "log.hpp"

namespace nrp::natives {

namespace {

Title g_title;
std::vector<bool> g_pages;
pe::Image g_image;
pe::Handlers g_handlers;
pe::Lock g_lock;
std::vector<std::uint64_t> g_faulted; // only touched on the tick

struct Frame {
    std::uint64_t* args;
    std::uint64_t* ret;
    std::int32_t count;
    std::int32_t reserved;
};

void scan(pe::Handlers* handlers, pe::Lock* lock)
{
    *handlers = pe::scan_handlers(g_image);
    *lock = pe::find_lock(g_image, *handlers);
}

// The scan reads the title's pages as they are now; one going away under it faults.
bool guarded_scan(pe::Handlers* handlers, pe::Lock* lock)
{
    __try {
        scan(handlers, lock);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

DWORD guarded_invoke(std::uintptr_t handler, Frame* frame)
{
    DWORD code = 0;
    __try {
        reinterpret_cast<void (*)(Frame*)>(handler)(frame);
    } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        return code ? code : 1;
    }
    return 0;
}

// The natives' lock: the owner's thread id is the high half of its first qword, its depth at +16.
std::uint32_t held_depth()
{
    if (!g_lock.lock)
        return 0;
    const auto* lock = reinterpret_cast<const volatile std::uint32_t*>(g_title.base + g_lock.lock);
    return lock[1] == GetCurrentThreadId() ? lock[4] : 0;
}

} // namespace

std::vector<Title> find_titles()
{
    HMODULE modules[1024];
    DWORD bytes = 0;
    std::vector<Title> found;
    if (!EnumProcessModules(GetCurrentProcess(), modules, sizeof modules, &bytes))
        return found;
    for (DWORD i = 0; i < bytes / sizeof(HMODULE) && i < 1024; ++i) {
        MODULEINFO info{};
        if (GetModuleInformation(GetCurrentProcess(), modules[i], &info, sizeof info) && info.SizeOfImage >= (64u << 20))
            found.push_back({reinterpret_cast<std::uintptr_t>(info.lpBaseOfDll), info.SizeOfImage});
    }
    std::sort(found.begin(), found.end(), [](const Title& a, const Title& b) { return a.size > b.size; });
    return found;
}

std::vector<bool> readable_pages(const Title& title)
{
    std::vector<bool> pages((title.size + 0xFFF) / 0x1000, false);
    for (std::uintptr_t at = title.base; at < title.base + title.size;) {
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(reinterpret_cast<void*>(at), &region, sizeof region))
            break;
        const auto begin = reinterpret_cast<std::uintptr_t>(region.BaseAddress);
        const std::uintptr_t end = begin + region.RegionSize;
        const bool ok = region.State == MEM_COMMIT && region.Protect && !(region.Protect & (PAGE_NOACCESS | PAGE_GUARD));
        if (ok)
            for (std::uintptr_t page = std::max(begin, title.base); page < std::min(end, title.base + title.size); page += 0x1000)
                pages[(page - title.base) / 0x1000] = true;
        at = end;
    }
    return pages;
}

bool init(const Title& title)
{
    g_title = title;
    g_pages = readable_pages(title);
    g_image = {reinterpret_cast<const std::uint8_t*>(title.base), title.size, &g_pages};
    pe::Handlers handlers;
    pe::Lock lock;
    if (!guarded_scan(&handlers, &lock))
        return false;
    if (handlers.size() < 1000 || !lock.lock)
        return false;
    g_handlers = std::move(handlers);
    g_lock = lock;
    NRP_LOG("natives: %zu handlers; their lock at +0x%X (release +0x%X, %d handlers agree)", g_handlers.size(), g_lock.lock,
        g_lock.release, g_lock.votes);
    return true;
}

const Title& title() { return g_title; }
const pe::Image& image() { return g_image; }
std::size_t count() { return g_handlers.size(); }
const pe::Lock& lock() { return g_lock; }

std::uintptr_t handler(std::uint64_t hash)
{
    const auto it = g_handlers.find(hash);
    return it == g_handlers.end() ? 0 : g_title.base + it->second;
}

Call& Call::u64(std::uint64_t v)
{
    if (count < 32)
        args[count++] = v;
    return *this;
}

bool Call::run(std::uint64_t hash)
{
    const std::uintptr_t fn = handler(hash);
    if (!fn || std::find(g_faulted.begin(), g_faulted.end(), hash) != g_faulted.end())
        return false;
    Frame frame{args, ret, count, 0};
    const std::uint32_t depth = held_depth();
    const DWORD code = guarded_invoke(fn, &frame);
    if (!code)
        return true;
    // A handler that faulted may still hold the natives' lock, which would stop every script:
    // give back what this call took.
    for (int i = 0; i < 16 && held_depth() > depth; ++i)
        reinterpret_cast<void (*)(void*)>(g_title.base + g_lock.release)(reinterpret_cast<void*>(g_title.base + g_lock.lock));
    g_faulted.push_back(hash);
    NRP_LOG("native 0x%016llX faulted (exception 0x%08lX): it is not called again", static_cast<unsigned long long>(hash), code);
    return false;
}

} // namespace nrp::natives
