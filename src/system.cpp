#include "system.hpp"

#include <windows.h>
#include <shellapi.h>

#include <string>
#include <vector>

#include "log.hpp"
#include "runners.hpp"

namespace nrp::system {

namespace {

std::string utf8(const std::wstring& w)
{
    if (w.empty())
        return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring widen(const std::string& s)
{
    if (s.empty())
        return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring out(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

std::string env(const char* name)
{
    wchar_t value[1024];
    const DWORD n = GetEnvironmentVariableW(widen(name).c_str(), value, 1024);
    return n && n < 1024 ? utf8(std::wstring(value, n)) : std::string();
}

// A settings file's text; it may be open in the runner, so share everything. At most 1 MiB.
std::string read_file(const std::wstring& path)
{
    if (path.empty())
        return {};
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return {};
    std::string text;
    LARGE_INTEGER size{};
    if (GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart <= (1 << 20)) {
        text.resize(static_cast<std::size_t>(size.QuadPart));
        DWORD got = 0;
        if (!ReadFile(file, text.data(), static_cast<DWORD>(text.size()), &got, nullptr))
            got = 0;
        text.resize(got);
    }
    CloseHandle(file);
    return text;
}

bool is_dir(const std::wstring& path)
{
    const DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

runners::Environment environment()
{
    runners::Environment e;
    wchar_t path[MAX_PATH];
    e.exe.assign(path, GetModuleFileNameW(nullptr, path, MAX_PATH));
    int argc = 0;
    if (wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc)) {
        e.args.assign(argv, argv + argc);
        LocalFree(argv);
    }
    e.env = env;
    e.read = read_file;
    e.is_dir = is_dir;
    e.local_app_data = widen(env("LOCALAPPDATA"));
    return e;
}

// A file's version resource (ProductVersion, else FileVersion), or "".
std::string file_version(const std::wstring& path)
{
    DWORD ignored = 0;
    const DWORD size = GetFileVersionInfoSizeW(path.c_str(), &ignored);
    if (!size)
        return {};
    std::vector<unsigned char> data(size);
    if (!GetFileVersionInfoW(path.c_str(), 0, size, data.data()))
        return {};
    struct Translation {
        WORD language, codepage;
    }* translations = nullptr;
    UINT bytes = 0;
    if (VerQueryValueW(data.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void**>(&translations), &bytes) && bytes >= sizeof(Translation)) {
        for (const wchar_t* field : {L"ProductVersion", L"FileVersion"}) {
            wchar_t query[96];
            swprintf_s(query, L"\\StringFileInfo\\%04x%04x\\%s", translations[0].language, translations[0].codepage, field);
            wchar_t* value = nullptr;
            UINT length = 0;
            if (VerQueryValueW(data.data(), query, reinterpret_cast<void**>(&value), &length) && value && length > 1)
                return utf8(std::wstring(value, length - 1));
        }
    }
    return {};
}

// The size of this process's largest visible top-level window's client area: the game's output.
std::string window_resolution()
{
    struct Best {
        DWORD pid;
        LONG area = 0;
        LONG width = 0, height = 0;
    } best{GetCurrentProcessId()};
    EnumWindows(
        [](HWND window, LPARAM param) -> BOOL {
            auto* b = reinterpret_cast<Best*>(param);
            DWORD pid = 0;
            GetWindowThreadProcessId(window, &pid);
            RECT r{};
            if (pid == b->pid && IsWindowVisible(window) && !IsIconic(window) && GetClientRect(window, &r)) {
                const LONG w = r.right - r.left, h = r.bottom - r.top;
                if (w * h > b->area)
                    *b = {b->pid, w * h, w, h};
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&best));
    if (best.area < 320 * 200)
        return {};
    return runners::resolution_text(std::to_string(best.width) + "x" + std::to_string(best.height));
}

runners::Runner g_runner;
runners::Environment g_environment;

void read(System& s, const Config& config)
{
    const std::string version = s.runner_version;
    s = runners::read_settings(g_runner, g_environment);
    if (!config.runner_version.empty())
        s.runner_version = config.runner_version;
    else if (s.runner_version.empty())
        s.runner_version = version;
    // Settings written in the ini win over what was found.
    if (!config.resolution.empty())
        s.resolution = config.resolution;
    if (!config.preset.empty())
        s.preset = config.preset;
    if (!config.upscaler.empty())
        s.upscaler = config.upscaler;
    if (!config.framegen.empty())
        s.framegen = config.framegen;
    if (s.resolution.empty())
        s.resolution = window_resolution();
}

} // namespace

System detect(const Config& config)
{
    g_environment = environment();
    g_runner = runners::identify(g_environment, config.runner);
    if (!config.runner_settings.empty())
        g_runner.settings = widen(config.runner_settings);
    System s;
    if (g_runner.version.empty()) {
        // Vodka's exe has no version; its launcher beside it has (both built from one release).
        const std::wstring dir = g_environment.exe.substr(0, g_environment.exe.find_last_of(L"\\/"));
        s.runner_version = file_version(g_environment.exe);
        if (s.runner_version.empty() && g_runner.name == "Vodka")
            s.runner_version = file_version(dir + L"\\vodka-launcher.exe");
    }
    read(s, config);
    NRP_LOG("runner: %s %s (%s), settings %s", s.runner.c_str(), s.runner_version.c_str(), utf8(g_environment.exe).c_str(),
        g_runner.settings.empty() ? "(none)" : utf8(g_runner.settings).c_str());
    NRP_LOG("graphics: resolution [%s] preset [%s] upscaler [%s] frame generation [%s]", s.resolution.c_str(), s.preset.c_str(),
        s.upscaler.c_str(), s.framegen.c_str());
    return s;
}

void refresh(System& system, const Config& config)
{
    // The runners write in-game menu changes back to their settings file: read it again.
    read(system, config);
}

} // namespace nrp::system
