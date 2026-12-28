#include "log.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>

namespace nrp::log {
namespace {
std::FILE* g_file = nullptr;
std::vector<Mask> g_masks;
SRWLOCK g_lock = SRWLOCK_INIT;
const ULONGLONG g_began = GetTickCount64();

std::string env_utf8(const wchar_t* name)
{
    wchar_t value[1024];
    const DWORD n = GetEnvironmentVariableW(name, value, 1024);
    if (!n || n >= 1024)
        return {};
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, value, static_cast<int>(n), nullptr, 0, nullptr, nullptr);
    std::string out(bytes > 0 ? bytes : 0, '\0');
    if (bytes > 0)
        WideCharToMultiByte(CP_UTF8, 0, value, static_cast<int>(n), out.data(), bytes, nullptr, nullptr);
    return out;
}

char fold(char c)
{
    if (c == '/')
        return '\\';
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

// A byte that would carry a name on: letters, digits and anything not ASCII.
bool name_byte(char c)
{
    const auto u = static_cast<unsigned char>(c);
    return (u >= '0' && u <= '9') || (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || u >= 0x80;
}

bool slash(char c) { return c == '\\' || c == '/'; }

bool matches(const std::string& line, std::size_t at, const Mask& m)
{
    if (m.text.empty() || line.size() - at < m.text.size())
        return false;
    for (std::size_t i = 0; i < m.text.size(); ++i)
        if (fold(line[at + i]) != fold(m.text[i]))
            return false;
    const std::size_t end = at + m.text.size();
    if (end < line.size() && name_byte(line[end]))
        return false; // C:\Users\Jo is not the start of C:\Users\Joanna
    return !m.part || (at > 0 && slash(line[at - 1]));
}
} // namespace

std::vector<Mask> account_masks()
{
    std::vector<Mask> masks;
    const struct {
        const wchar_t* name;
        const char* with;
    } folders[] = {{L"LOCALAPPDATA", "%LOCALAPPDATA%"}, {L"APPDATA", "%APPDATA%"}, {L"USERPROFILE", "%USERPROFILE%"}};
    for (const auto& f : folders) {
        std::string folder = env_utf8(f.name);
        while (!folder.empty() && slash(folder.back()))
            folder.pop_back();
        if (folder.size() >= 4) // not a bare drive
            masks.push_back({folder, f.with, false});
    }
    if (const std::string user = env_utf8(L"USERNAME"); !user.empty())
        masks.push_back({user, "%USERNAME%", true});
    std::stable_sort(masks.begin(), masks.end(), [](const Mask& a, const Mask& b) { return a.text.size() > b.text.size(); });
    return masks;
}

std::string scrub(const std::string& line, const std::vector<Mask>& masks)
{
    std::string out;
    out.reserve(line.size());
    for (std::size_t at = 0; at < line.size();) {
        const auto hit = std::find_if(masks.begin(), masks.end(), [&](const Mask& m) { return matches(line, at, m); });
        if (hit == masks.end()) {
            out += line[at++];
            continue;
        }
        out += hit->with;
        at += hit->text.size();
    }
    return out;
}

void open(const std::wstring& path)
{
    AcquireSRWLockExclusive(&g_lock);
    if (!g_file) {
        g_masks = account_masks();
        g_file = _wfopen(path.c_str(), L"w");
    }
    ReleaseSRWLockExclusive(&g_lock);
}

void write(const char* format, ...)
{
    char line[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(line, sizeof line, format, args);
    va_end(args);
    const double seconds = static_cast<double>(GetTickCount64() - g_began) / 1000.0;
    AcquireSRWLockExclusive(&g_lock);
    if (g_file) {
        std::fprintf(g_file, "[%9.3f] %s\n", seconds, scrub(line, g_masks).c_str());
        std::fflush(g_file);
    }
    ReleaseSRWLockExclusive(&g_lock);
}

} // namespace nrp::log
