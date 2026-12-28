// A read-only look at a running game, from outside it: it only reads the game's memory.
//   inspect_game [seconds to watch=30]
// Finds the title in the runner's process, runs the mod's native scan and lock finder on what is in
// memory, says which natives other mods have detoured, checks the engine table, then watches the
// pause flag and the player's ped for a while.
#include <windows.h>
#include <psapi.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "engine_table.hpp"
#include "hook.hpp"
#include "pe_scan.hpp"
#include "runners.hpp"

#include <shellapi.h>
#include <winternl.h>

namespace {

struct Found {
    HANDLE process = nullptr;
    DWORD pid = 0;
    std::uintptr_t base = 0;
    std::size_t size = 0;
    wchar_t exe[MAX_PATH] = {};
    wchar_t module[MAX_PATH] = {};
};

bool find_game(Found& out)
{
    DWORD pids[4096], bytes = 0;
    if (!EnumProcesses(pids, sizeof pids, &bytes))
        return false;
    for (DWORD i = 0; i < bytes / sizeof(DWORD); ++i) {
        HANDLE p = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pids[i]);
        if (!p)
            continue;
        HMODULE modules[1024];
        DWORD needed = 0;
        bool hit = false;
        if (EnumProcessModulesEx(p, modules, sizeof modules, &needed, LIST_MODULES_64BIT)) {
            for (DWORD m = 0; m < needed / sizeof(HMODULE) && m < 1024; ++m) {
                MODULEINFO info{};
                if (!GetModuleInformation(p, modules[m], &info, sizeof info) || info.SizeOfImage < 0xB06D000)
                    continue;
                wchar_t name[MAX_PATH] = {};
                GetModuleBaseNameW(p, modules[m], name, MAX_PATH);
                if (info.SizeOfImage == 0xB06D000 || wcsstr(name, L"scarlett")) {
                    out.process = p;
                    out.pid = pids[i];
                    out.base = reinterpret_cast<std::uintptr_t>(info.lpBaseOfDll);
                    out.size = info.SizeOfImage;
                    wcsncpy_s(out.module, name, _TRUNCATE);
                    GetModuleFileNameExW(p, nullptr, out.exe, MAX_PATH);
                    hit = true;
                    break;
                }
            }
        }
        if (hit)
            return true;
        CloseHandle(p);
    }
    return false;
}

// Another process's command line (ProcessCommandLineInformation).
std::wstring command_line(HANDLE p)
{
    using Query = LONG(NTAPI*)(HANDLE, int, void*, ULONG, ULONG*);
    auto query = reinterpret_cast<Query>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess"));
    std::vector<unsigned char> buffer(8192);
    ULONG got = 0;
    if (!query || query(p, 60, buffer.data(), static_cast<ULONG>(buffer.size()), &got) != 0)
        return {};
    const auto* text = reinterpret_cast<const UNICODE_STRING*>(buffer.data());
    return std::wstring(text->Buffer, text->Length / sizeof(wchar_t));
}

std::string read_whole(const std::wstring& path)
{
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return {};
    std::string text(1 << 20, '\0');
    DWORD n = 0;
    if (!ReadFile(f, text.data(), static_cast<DWORD>(text.size()), &n, nullptr))
        n = 0;
    CloseHandle(f);
    text.resize(n);
    return text;
}

template <typename T> bool peek(HANDLE p, std::uintptr_t at, T& out)
{
    SIZE_T got = 0;
    return ReadProcessMemory(p, reinterpret_cast<const void*>(at), &out, sizeof out, &got) && got == sizeof out;
}

} // namespace

int main(int argc, char** argv)
{
    const int watch = argc > 1 ? std::atoi(argv[1]) : 30;
    Found g;
    if (!find_game(g)) {
        std::printf("no running game found (a process with the 1.0.2.1 title mapped)\n");
        return 1;
    }
    std::printf("process %lu: %ls\ntitle %ls at 0x%llX, 0x%zX bytes\n", g.pid, g.exe, g.module, static_cast<unsigned long long>(g.base), g.size);

    // What the mod would say of the runner (its variables cannot be seen from here, only its files).
    {
        nrp::runners::Environment e;
        e.exe = g.exe;
        int count = 0;
        if (wchar_t** list = CommandLineToArgvW(command_line(g.process).c_str(), &count)) {
            e.args.assign(list, list + count);
            LocalFree(list);
        }
        e.env = [](const char*) { return std::string(); };
        e.read = read_whole;
        e.is_dir = [](const std::wstring& path) {
            const DWORD a = GetFileAttributesW(path.c_str());
            return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
        };
        wchar_t local[MAX_PATH];
        e.local_app_data.assign(local, GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAX_PATH));
        const nrp::runners::Runner r = nrp::runners::identify(e);
        const nrp::System s = nrp::runners::read_settings(r, e);
        std::printf("runner %s %s, settings %ls\n  resolution [%s] preset [%s] upscaler [%s] frame generation [%s]\n", s.runner.c_str(),
            s.runner_version.c_str(), r.settings.c_str(), s.resolution.c_str(), s.preset.c_str(), s.upscaler.c_str(), s.framegen.c_str());
    }

    // A copy of what can be read of the title now.
    std::vector<std::uint8_t> copy(g.size, 0);
    std::vector<bool> pages((g.size + 0xFFF) / 0x1000, false);
    for (std::uintptr_t at = g.base; at < g.base + g.size;) {
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQueryEx(g.process, reinterpret_cast<void*>(at), &region, sizeof region))
            break;
        const auto begin = reinterpret_cast<std::uintptr_t>(region.BaseAddress), end = begin + region.RegionSize;
        if (region.State == MEM_COMMIT && region.Protect && !(region.Protect & (PAGE_NOACCESS | PAGE_GUARD))) {
            for (std::uintptr_t page = (std::max)(begin, g.base); page < (std::min)(end, g.base + g.size); page += 0x1000) {
                SIZE_T got = 0;
                if (ReadProcessMemory(g.process, reinterpret_cast<void*>(page), copy.data() + (page - g.base), 0x1000, &got) && got == 0x1000)
                    pages[(page - g.base) / 0x1000] = true;
            }
        }
        at = end;
    }
    std::size_t readable = 0;
    for (const bool b : pages)
        readable += b;
    std::printf("%zu of %zu pages readable\n", readable, pages.size());

    const nrp::pe::Image image{copy.data(), copy.size(), &pages};
    const nrp::pe::Handlers handlers = nrp::pe::scan_handlers(image);
    const nrp::pe::Lock lock = nrp::pe::find_lock(image, handlers);
    std::printf("natives: %zu handlers; lock 0x%X acquire 0x%X release 0x%X (%d votes)\n", handlers.size(), lock.lock, lock.acquire,
        lock.release, lock.votes);

    struct Named {
        const char* name;
        std::uint64_t hash;
    };
    const Named watched[] = {
        {"PAD::IS_CONTROL_JUST_PRESSED (this mod's tick)", 0xE224B6D0A7FBE8EF},
        {"PAD::IS_CONTROL_PRESSED (this mod's tick)", 0x6A8DA5B50C5DE432},
        {"CAM::IS_SCREEN_FADED_OUT (this mod's tick)", 0x20D007B80AB8D37F},
        {"MISC::GET_GAME_TIMER (x3GPS)", 0x582C0998B0981713},
        {"MISC::GET_FRAME_TIME (x3GPS)", 0xEB31C3C7A18DFDD6},
        {"MOBILE::_CAN_PED_ENTER_MOBILE_PHONE_STATE (x3GPS)", 0x6F1311684178A291},
        {"PLAYER::PLAYER_ID (x3QoL/x3Inferno/x3TV)", 0xBE0F39BFDF49C015},
        {"ENTITY::DOES_ENTITY_EXIST (x3QoL/x3Inferno/x3TV)", 0xD1F0E9882BD42914},
        {"ENTITY::IS_ENTITY_DEAD (x3QoL/x3Inferno/x3TV)", 0x18AFB44582A4E077},
        {"PLAYER::IS_PLAYER_PLAYING (x3QoL/x3Inferno/x3TV)", 0x93551A734004CA67},
        {"MISC::GET_FRAME_COUNT (x3QoL/x3Inferno/x3TV)", 0x030EFF3E882056A7},
        {"ENTITY::GET_ENTITY_COORDS (x3QoL/x3Inferno/x3TV)", 0x6C660BB25792A0F9},
        {"PLAYER::PLAYER_PED_ID (PandaMart)", 0x6471F11FF69D8A77},
    };
    std::printf("\nnatives and whether something has detoured them:\n");
    for (const Named& n : watched) {
        const auto it = handlers.find(n.hash);
        if (it == handlers.end()) {
            // A detoured handler no longer shows its gate where the scan looks for it.
            std::printf("  %-52s not found by the scan (detoured?)\n", n.name);
            continue;
        }
        const std::uint8_t* code = copy.data() + it->second;
        std::printf("  %-52s +0x%08X  %02X %02X %02X %02X %02X %02X  %s\n", n.name, it->second, code[0], code[1], code[2], code[3], code[4],
            code[5], nrp::hook::movable_length(code) ? "free" : "DETOURED (or not movable)");
    }

    std::printf("\nengine table:\n");
    bool engine_ok = true;
    for (const auto& f : nrp::engine_table::kAll) {
        const bool exact = nrp::engine_table::matches(image, f);
        const bool hooked = !exact && nrp::engine_table::matches_hooked(image, f);
        engine_ok &= exact || hooked;
        std::printf("  %-26s +0x%08X %s\n", f.name, f.rva,
            exact ? "1.0.2.1 bytes" : hooked ? "1.0.2.1 code with another mod's hook in it" : "DIFFERENT");
    }

    std::printf("\nwatching for %d s (pause the game, switch character, get a wanted level...):\n", watch);
    std::uint8_t last_paused = 0xFF;
    std::uint64_t last_ped = ~0ULL;
    std::uint32_t last_entity = ~0u;
    for (int i = 0; i < watch * 4; ++i) {
        std::uint8_t paused = 0xFF;
        std::uint64_t ped = 0;
        std::uint32_t entity = 0;
        peek(g.process, g.base + nrp::engine_table::kGamePaused, paused);
        peek(g.process, g.base + nrp::engine_table::kLocalPlayerPed, ped);
        if (ped > 0x10000)
            peek(g.process, ped + nrp::engine_table::kPedEntityId, entity);
        if (paused != last_paused || ped != last_ped || entity != last_entity) {
            std::printf("  [%5.1f s] paused flag %u, player ped 0x%llX, entity id 0x%X\n", i / 4.0, paused,
                static_cast<unsigned long long>(ped), entity);
            last_paused = paused, last_ped = ped, last_entity = entity;
        }
        Sleep(250);
    }
    CloseHandle(g.process);
    return engine_ok && handlers.size() > 6000 ? 0 : 1;
}
