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
