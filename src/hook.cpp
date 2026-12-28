#include "hook.hpp"

#include <windows.h>

#include <atomic>
#include <cstring>

namespace nrp::hook {

namespace {

// The length of one instruction at `p` if it is one of the few this file moves, else 0.
std::size_t one(const std::uint8_t* p)
{
    if (p[0] >= 0x50 && p[0] <= 0x57)
        return 1; // push r64
    if ((p[0] == 0x40 || p[0] == 0x41) && p[1] >= 0x50 && p[1] <= 0x57)
        return 2; // push r64 / r8..r15 with a REX prefix
    if ((p[0] == 0x48) && p[1] == 0x83 && p[2] == 0xEC)
        return 4; // sub rsp, imm8
    if ((p[0] == 0x48) && p[1] == 0x81 && p[2] == 0xEC)
        return 7; // sub rsp, imm32
    if ((p[0] == 0x48 || p[0] == 0x4C) && p[1] == 0x89 && (p[2] & 0xC0) == 0xC0)
        return 3; // mov r64, r64
    if ((p[0] == 0x48 || p[0] == 0x4C) && p[1] == 0x89 && (p[2] & 0xC7) == 0x44 && p[3] == 0x24)
        return 5; // mov [rsp+disp8], r64
    if (p[0] == 0x83 && p[1] == 0x79 && p[2] == 0x10 && p[3] == 0x00)
        return 4; // cmp dword ptr [rcx+10h], 0
    return 0;
}

// Executable memory within reach of a 32-bit relative jump from `target`.
std::uint8_t* alloc_near(std::uintptr_t target, std::size_t size)
{
    const std::uintptr_t low = target > 0x70000000 ? target - 0x70000000 : 0x10000, high = target + 0x70000000;
    for (std::uintptr_t at = low; at < high;) {
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(reinterpret_cast<void*>(at), &region, sizeof region))
            break;
        const auto begin = reinterpret_cast<std::uintptr_t>(region.BaseAddress);
        const std::uintptr_t start = (begin + 0xFFFF) & ~std::uintptr_t{0xFFFF}; // allocations start on 64 KiB
        if (region.State == MEM_FREE && start >= low && start + size <= begin + region.RegionSize)
            if (void* p = VirtualAlloc(reinterpret_cast<void*>(start), size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE))
                return static_cast<std::uint8_t*>(p);
        at = begin + region.RegionSize;
    }
    return nullptr;
}

std::uint8_t* far_jump(std::uint8_t* p, std::uint64_t to) // jmp [rip+0]; dq to
{
    const std::uint8_t op[6] = {0xFF, 0x25, 0, 0, 0, 0};
    std::memcpy(p, op, 6);
    std::memcpy(p + 6, &to, 8);
    return p + 14;
}

} // namespace

std::size_t movable_length(const std::uint8_t* code, std::size_t minimum)
{
    std::size_t length = 0;
    while (length < minimum) {
        const std::size_t n = one(code + length);
        if (!n)
            return 0;
        length += n;
    }
    return length <= 16 ? length : 0;
}

std::uintptr_t jump_target(const std::uint8_t* code)
{
    __try {
        const auto at = reinterpret_cast<std::uintptr_t>(code);
        std::int32_t rel;
        if (code[0] == 0xE9) {
            std::memcpy(&rel, code + 1, 4);
            return at + 5 + static_cast<std::intptr_t>(rel);
        }
        if (code[0] == 0xFF && code[1] == 0x25) {
            std::memcpy(&rel, code + 2, 4);
            std::uint64_t to;
            std::memcpy(&to, reinterpret_cast<const void*>(at + 6 + static_cast<std::intptr_t>(rel)), 8);
            return static_cast<std::uintptr_t>(to);
        }
        if (code[0] == 0x48 && code[1] == 0xB8 && code[10] == 0xFF && code[11] == 0xE0) {
            std::uint64_t to;
            std::memcpy(&to, code + 2, 8);
            return static_cast<std::uintptr_t>(to);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return 0;
}

std::uintptr_t follow_jumps(std::uintptr_t code, int hops)
{
    for (int i = 0; i < hops && code; ++i) {
        const std::uintptr_t to = jump_target(reinterpret_cast<const std::uint8_t*>(code));
        if (!to)
            break;
        code = to;
    }
    return code;
}

namespace {
// The length of a jump another mod writes over code, at `p` with `left` bytes to read, or 0.
std::size_t jump_length(const std::uint8_t* p, std::size_t left)
{
    if (left >= 1 && p[0] == 0xE9)
        return 5;
    if (left >= 6 && p[0] == 0xFF && p[1] == 0x25)
        return p[2] == 0 && p[3] == 0 && p[4] == 0 && p[5] == 0 ? 14 : 6; // jmp [rip+0] carries its address
    if (left >= 12 && p[0] == 0x48 && p[1] == 0xB8 && p[10] == 0xFF && p[11] == 0xE0)
        return 12;
    return 0;
}
} // namespace

bool only_hooks_differ(const std::uint8_t* live, const std::uint8_t* original, std::size_t n, std::size_t same)
{
    if (n > 256)
        return false;
    bool hooked[256] = {};
    bool any = false;
    for (std::size_t i = 0; i < n;) {
        if (live[i] == original[i] || hooked[i]) {
            ++i;
            continue;
        }
        // The jump this changed byte belongs to starts here or up to 13 bytes before.
        std::size_t end = 0;
        for (std::size_t q = i + 1; q-- > (i >= 13 ? i - 13 : 0);) {
            const std::size_t length = jump_length(live + q, n - q);
            if (length && q + length > i && (live[q] != original[q] || q == 0)) {
                end = q + length < n ? q + length : n;
                for (std::size_t j = q; j < end; ++j)
                    hooked[j] = true;
                break;
            }
        }
        if (!end)
            return false;
        while (end < n && live[end] != original[end] && (live[end] == 0x90 || live[end] == 0xCC))
            hooked[end++] = true;
        any = true;
        i = end;
    }
    std::size_t unchanged = 0;
    for (std::size_t i = 0; i < n; ++i)
        unchanged += !hooked[i] && live[i] == original[i];
    return any && unchanged >= same;
}

bool detour(void* target, void* hook, void** original)
{
    auto* at = static_cast<std::uint8_t*>(target);
    const std::size_t stolen = movable_length(at);
    if (!stolen)
        return false;
    std::uint8_t* stub = alloc_near(reinterpret_cast<std::uintptr_t>(at), 64);
    if (!stub)
        return false;

    // stub: on to the hook; then the trampoline: the moved instructions and back behind them.
    std::uint8_t* trampoline = far_jump(stub, reinterpret_cast<std::uint64_t>(hook));
    std::memcpy(trampoline, at, stolen);
    far_jump(trampoline + stolen, reinterpret_cast<std::uint64_t>(at) + stolen);
    FlushInstructionCache(GetCurrentProcess(), stub, 64);
    std::atomic_thread_fence(std::memory_order_seq_cst);
    *original = trampoline;

    std::uint8_t patch[16];
    std::memcpy(patch, at, sizeof patch);
    patch[0] = 0xE9; // jmp rel32 to the stub
    const auto distance = static_cast<std::int32_t>(stub - (at + 5));
    std::memcpy(patch + 1, &distance, 4);
    for (std::size_t i = 5; i < stolen; ++i)
        patch[i] = 0xCC; // the rest of the moved instructions is never run

    DWORD protect = 0;
    if (!VirtualProtect(at, 16, PAGE_EXECUTE_READWRITE, &protect)) {
        *original = nullptr;
        VirtualFree(stub, 0, MEM_RELEASE);
        return false;
    }
    bool written = true;
    if (reinterpret_cast<std::uintptr_t>(at) % 8 == 0 && stolen <= 8) {
        // One aligned 8-byte store, which also fails if another thread changed the bytes since
        // they were read: no thread sees half a jump.
        std::int64_t was, now;
        std::memcpy(&was, at, 8);
        std::memcpy(&now, patch, 8);
        written = InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(at), now, was) == was;
    } else {
        std::memcpy(at, patch, stolen);
    }
    VirtualProtect(at, 16, protect, &protect);
    FlushInstructionCache(GetCurrentProcess(), at, 16);
    if (!written) {
        *original = nullptr;
        VirtualFree(stub, 0, MEM_RELEASE);
    }
    return written;
}

} // namespace nrp::hook
