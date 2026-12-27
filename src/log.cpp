#include "log.hpp"

#include <windows.h>

#include <cstdarg>
#include <cstdio>

namespace nrp::log {
namespace {
std::FILE* g_file = nullptr;
SRWLOCK g_lock = SRWLOCK_INIT;
const ULONGLONG g_began = GetTickCount64();
} // namespace

void open(const std::wstring& path)
{
    AcquireSRWLockExclusive(&g_lock);
    if (!g_file)
        g_file = _wfopen(path.c_str(), L"w");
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
        std::fprintf(g_file, "[%9.3f] %s\n", seconds, line);
        std::fflush(g_file);
    }
    ReleaseSRWLockExclusive(&g_lock);
}

} // namespace nrp::log
