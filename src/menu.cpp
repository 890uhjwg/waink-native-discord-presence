// The in-game settings menu, after x3GPS's: a borderless, always-on-top panel laid over the game's
// window that never takes the focus. Its key is looked at, not hooked; only while it is open does a
// keyboard hook keep its keys from the game. It is not drawn into the game's frames, so a recording
// of the game alone does not show it.
//
// Its rows are the settings that are a choice or a switch; the lines' templates and the names stay
// in the settings file. What a row shows is read back through Config::from, so it is what the mod
// really uses, the preset included.
#include "menu.hpp"

#include "config.hpp"
#include "ini_edit.hpp"
#include "log.hpp"

#include <d2d1.h>
#include <dwrite.h>

#include <atomic>
#include <cstdio>
#include <cwchar>
#include <iterator>
#include <mutex>

namespace nrp::menu {

namespace {

// Discord's colours: a dark panel, blurple for what is on and chosen.
constexpr COLORREF kBack = RGB(30, 31, 34), kAccent = RGB(88, 101, 242), kText = RGB(242, 243, 245), kDim = RGB(148, 155, 164);
constexpr COLORREF kChosen = RGB(53, 55, 60), kTrack = RGB(78, 80, 88), kPreviewBack = RGB(43, 45, 49);
// At a 1080-line game window.
constexpr int kWidth = 540, kHeader = 46, kTabBar = 38, kRowHeight = 40, kHelp = 76, kPreview = 98, kFooter = 32, kLeft = 20, kRight = 18;

const char* const kSwitch[] = {"0", "1"};
const wchar_t* const kSwitchNames[] = {L"Off", L"On"};
const char* const kPresets[] = {"simple", "standard", "detailed", "full", "xbox"};
const wchar_t* const kPresetNames[] = {L"Simple", L"Standard", L"Detailed", L"Full", L"Xbox"};
const char* const kCovers[] = {"", "cover", "logo"};
const wchar_t* const kCoverNames[] = {L"Discord's default", L"Box art", L"Icon"};
const char* const kClock[] = {"auto", "12h", "24h"};
const wchar_t* const kClockNames[] = {L"As the game", L"12-hour", L"24-hour"};
const char* const kSpeed[] = {"auto", "mph", "kmh"};
const wchar_t* const kSpeedNames[] = {L"As the game", L"mph", L"km/h"};
const char* const kTemperature[] = {"auto", "f", "c"};
const wchar_t* const kTemperatureNames[] = {L"As the game", L"\u00B0F", L"\u00B0C"};
const char* const kCase[] = {"title", "as_is"};
const wchar_t* const kCaseNames[] = {L"Ordinary capitals", L"As the game writes them"};

const wchar_t* const kTabs[] = {L"Profile", L"Display", L"Extras"};
constexpr int kTabCount = static_cast<int>(std::size(kTabs));

int index_of(const std::string& value, const char* const* values, int count)
{
    for (int i = 0; i < count; ++i)
        if (value == values[i])
            return i;
    return -1;
}

// A row: a setting that is one of a few values. `get` gives the index of its value now, as the mod
// uses it, or -1 for a value of the user's own that is none of them.
struct Row {
    int tab;
    const wchar_t* label;
    const wchar_t* help; // two lines at most, under the rows
    const char* section;
    const char* key;
    const char* const* values;   // as the settings file holds them
    const wchar_t* const* names; // as the menu shows them
    int count;
    int (*get)(const Config&);
};

bool is_switch(const Row& row) { return row.values == kSwitch; }

#define CHOICE(values, names) values, names, static_cast<int>(std::size(values))
const Row kRows[] = {
    {0, L"Preset", L"Simple: who, what, where. Standard: and the radio, wanted level, clock, weather. Detailed: and the song, completion, chapter. Full: and money. Xbox: no text.",
     "discord", "preset", CHOICE(kPresets, kPresetNames), [](const Config& c) { return index_of(c.layout, kPresets, 5); }},
    {0, L"Time played", L"How long the game has been running, under the two lines.", "discord", "elapsed", CHOICE(kSwitch, kSwitchNames),
     [](const Config& c) { return c.elapsed ? 1 : 0; }},
    {0, L"Picture", L"The picture Discord shows by itself, the game's box art or its icon. The hover text shows only over box art or the icon.", "discord", "large_image", CHOICE(kCovers, kCoverNames),
     [](const Config& c) { return index_of(c.large_image, kCovers, 3); }},
    {0, L"Runner on hover", L"The runner and its version, shown on hovering over the picture (box art or the icon).", "display", "show_runner", CHOICE(kSwitch, kSwitchNames),
     [](const Config& c) { return c.show_runner ? 1 : 0; }},
    {0, L"Graphics on hover", L"Resolution, quality preset, upscaler, frame generation and fps, shown on hovering over the picture.", "display",
     "show_graphics", CHOICE(kSwitch, kSwitchNames), [](const Config& c) { return c.show_graphics ? 1 : 0; }},
    {1, L"Clock", L"The game's time of day, as the game's own setting shows it, or always 12- or 24-hour.", "display", "time_format",
     CHOICE(kClock, kClockNames), [](const Config& c) { return index_of(c.time_format, kClock, 3); }},
    {1, L"Speed", L"Vehicle speed, in the game's own units, or always mph or km/h.", "display", "speed_units", CHOICE(kSpeed, kSpeedNames),
     [](const Config& c) { return index_of(c.speed_units, kSpeed, 3); }},
    {1, L"Temperature", L"As the game shows it, or always \u00B0F or \u00B0C.", "display", "temperature_units", CHOICE(kTemperature, kTemperatureNames),
     [](const Config& c) { return index_of(c.temperature_units, kTemperature, 3); }},
    {1, L"Short song names", L"The lead artist only, and the title without what follows it in brackets, to fit Discord's line.", "display",
     "short_songs", CHOICE(kSwitch, kSwitchNames), [](const Config& c) { return c.short_songs ? 1 : 0; }},
    {1, L"Artist names", L"The game writes artists in capitals: MADONNA. Ordinary capitals shows Madonna.", "display", "artist_case",
     CHOICE(kCase, kCaseNames), [](const Config& c) { return index_of(c.artist_case, kCase, 2); }},
    {2, L"Song on the radio", L"Experimental, build 1.0.2.1: the song or podcast episode the radio plays, as the radio wheel shows it.", "experimental",
     "song", CHOICE(kSwitch, kSwitchNames), [](const Config& c) { return c.song ? 1 : 0; }},
    {2, L"Completion", L"Experimental, build 1.0.2.1: the completion percentage, as the pause menu shows it.", "experimental", "progress",
     CHOICE(kSwitch, kSwitchNames), [](const Config& c) { return c.progress ? 1 : 0; }},
    {2, L"Chapter", L"Experimental, build 1.0.2.1: the chapter of the last mission done.", "experimental", "mission", CHOICE(kSwitch, kSwitchNames),
     [](const Config& c) { return c.mission ? 1 : 0; }},
    {2, L"Money", L"Experimental, build 1.0.2.1: cash in hand, the bank and the stash.", "experimental", "money", CHOICE(kSwitch, kSwitchNames),
     [](const Config& c) { return c.money ? 1 : 0; }},
    {2, L"Song list", L"Keeps a list of every station, song and podcast episode heard, in waink-native-discord-presence-catalogue.tsv.",
     "experimental", "catalogue", CHOICE(kSwitch, kSwitchNames), [](const Config& c) { return c.catalogue ? 1 : 0; }},
    {2, L"Debug log", L"Writes everything the mod reads to waink-native-discord-presence.log as it changes.", "advanced", "debug",
     CHOICE(kSwitch, kSwitchNames), [](const Config& c) { return c.debug ? 1 : 0; }},
};
#undef CHOICE

int rows_in(int tab)
{
    int count = 0;
    for (const Row& row : kRows)
        count += row.tab == tab;
    return count;
}

int most_rows()
{
    int most = 0;
    for (int t = 0; t < kTabCount; ++t)
        most = rows_in(t) > most ? rows_in(t) : most;
    return most;
}

const Row& row_at(int tab, int n)
{
    for (const Row& row : kRows)
        if (row.tab == tab && n-- == 0)
            return row;
    return kRows[0];
}

HWND g_panel = nullptr;
bool g_open = false;
int g_tab = 0, g_row = 0;
unsigned g_key = VK_INSERT;
// The keyboard is hooked only while the menu is open, to keep its keys from the game. While it is
// closed the menu key is only looked at, a few times a frame, and goes on to the game like any key.
// All four are the menu thread's: the hook runs on it too.
HINSTANCE g_self = nullptr;
HHOOK g_hook = nullptr;
bool g_key_down = false; // the menu key, as last looked at while the menu was closed
bool g_key_held = false; // the press that opened the menu has not been let go yet
LRESULT CALLBACK keys(int code, WPARAM w, LPARAM l);
std::wstring g_path;
Config g_config; // as the settings file now has it, read on opening and after each change
std::atomic<bool> g_changed{false};
std::mutex g_preview_lock;
std::wstring g_preview[3]; // details, state, hover

HANDLE wake_event()
{
    static const HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    return event;
}

std::wstring wide(const std::string& s)
{
    if (s.empty())
        return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

std::string narrow(const wchar_t* w)
{
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<std::size_t>(n > 0 ? n - 1 : 0), '\0');
    if (n > 1)
        WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    return s;
}

// The line without its emoji, for when DirectWrite cannot draw them: GDI draws them as outlines.
std::wstring plain(const std::wstring& w)
{
    std::wstring out;
    for (std::size_t i = 0; i < w.size(); ++i) {
        const wchar_t c = w[i];
        if (c >= 0xD800 && c <= 0xDBFF) { // a pair: the emoji are past U+FFFF
            ++i;
            continue;
        }
        if (c == 0xFE0F || c == 0x200D || (c >= 0x2600 && c <= 0x27BF && c != 0x2605 && c != 0x2606))
            continue; // emoji variation, joiner, and the weather and other symbols (but ★ ☆)
        if (c == L' ' && (out.empty() || out.back() == L' '))
            continue;
        out += c;
    }
    while (!out.empty() && out.back() == L' ')
        out.pop_back();
    return out;
}

void reload() { g_config = Config::from(Ini::load(g_path)); }

void change(const Row& row, int by)
{
    const int now = row.get(g_config);
    const int next = now < 0 ? 0 : (now + by + row.count) % row.count;
    std::string text = ini_edit::read(g_path);
    text = ini_edit::set(text, row.section, row.key, row.values[next]);
    if (row.values == kPresets) // the preset decides the experimental parts again
        for (const char* key : {"song", "progress", "mission", "money"})
            text = ini_edit::unset(text, "experimental", key);
    if (!ini_edit::save(g_path, text)) {
        NRP_LOG("menu: the settings file could not be written");
        return;
    }
    NRP_LOG("menu: [%s] %s = %s", row.section, row.key, row.values[next]);
    reload();
    g_changed = true;
    SetEvent(wake_event()); // the presence reads it now, and its preview comes back here
}

HWND game_window()
{
    struct Found {
        HWND window;
        long long area;
    } found{};
    EnumWindows(
        [](HWND window, LPARAM out) -> BOOL {
            DWORD process = 0;
            GetWindowThreadProcessId(window, &process);
            RECT r;
            if (process != GetCurrentProcessId() || window == g_panel || !IsWindowVisible(window) || !GetClientRect(window, &r))
                return TRUE;
            auto& best = *reinterpret_cast<Found*>(out);
            if (const long long area = static_cast<long long>(r.right) * r.bottom; area > best.area)
                best = {window, area};
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&found));
    return found.window;
}

bool game_in_front()
{
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

int panel_height() { return kHeader + kTabBar + most_rows() * kRowHeight + kHelp + kPreview + kFooter; }

// On the right of the game's window, sized to its height (x3GPS's sits on the left).
void place()
{
    RECT client{};
    POINT corner{};
    const HWND game = game_window();
    if (!game || !GetClientRect(game, &client) || !ClientToScreen(game, &corner))
        return;
    const int scale = MulDiv(client.bottom, 1000, 1080) > 600 ? MulDiv(client.bottom, 1000, 1080) : 600;
    const int width = MulDiv(kWidth, scale, 1000), height = MulDiv(panel_height(), scale, 1000);
    SetWindowPos(g_panel, HWND_TOPMOST, corner.x + client.right - width - MulDiv(48, scale, 1000), corner.y + MulDiv(180, scale, 1000), width, height,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void show(bool open)
{
    g_open = open;
    if (open) {
        if (!g_hook)
            g_hook = SetWindowsHookExW(WH_KEYBOARD_LL, &keys, g_self, 0);
        if (!g_hook) {
            NRP_LOG("menu: no keyboard hook (%lu): the menu cannot open", GetLastError());
            g_open = false;
            return;
        }
        g_key_held = GetAsyncKeyState(static_cast<int>(g_key)) < 0; // read after hooking: the hook sees it let go
        reload();
        place();
        SetTimer(g_panel, 1, 250, nullptr);
        InvalidateRect(g_panel, nullptr, FALSE);
    } else {
        if (g_hook) {
            UnhookWindowsHookEx(g_hook);
            g_hook = nullptr;
        }
        KillTimer(g_panel, 1);
        ShowWindow(g_panel, SW_HIDE);
    }
}

// The preview's lines in colour, emoji and all, as Discord shows them: DirectWrite draws colour
// emoji, GDI cannot. Its DLLs are loaded from System32 the first time, not imported, so the mod
// loads without them, and the preview is then drawn by GDI without the emoji. Menu thread only.
struct Line {
    const std::wstring* words;
    RECT box;
    COLORREF colour;
};

bool colour_lines(HDC dc, const RECT& all, float size, const Line* lines, int count)
{
    static ID2D1Factory* d2d = nullptr;
    static IDWriteFactory* write = nullptr;
    static ID2D1DCRenderTarget* target = nullptr;
    static bool tried = false;
    if (!tried) {
        tried = true;
        using MakeD2D = HRESULT(WINAPI*)(D2D1_FACTORY_TYPE, REFIID, const D2D1_FACTORY_OPTIONS*, void**);
        using MakeWrite = HRESULT(WINAPI*)(DWRITE_FACTORY_TYPE, REFIID, IUnknown**);
        const HMODULE d2d_dll = LoadLibraryExW(L"d2d1.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        const HMODULE write_dll = LoadLibraryExW(L"dwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        const auto make_d2d = d2d_dll ? reinterpret_cast<MakeD2D>(reinterpret_cast<void*>(GetProcAddress(d2d_dll, "D2D1CreateFactory"))) : nullptr;
        const auto make_write = write_dll ? reinterpret_cast<MakeWrite>(reinterpret_cast<void*>(GetProcAddress(write_dll, "DWriteCreateFactory"))) : nullptr;
        if (!make_d2d || !make_write
            || FAILED(make_d2d(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), nullptr, reinterpret_cast<void**>(&d2d)))
            || FAILED(make_write(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&write)))) {
            write = nullptr;
            NRP_LOG("menu: DirectWrite is not available, so the preview leaves out the emoji");
        }
    }
    if (!d2d || !write)
        return false;
    if (!target) {
        const D2D1_RENDER_TARGET_PROPERTIES properties = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96.0f, 96.0f);
        if (FAILED(d2d->CreateDCRenderTarget(&properties, &target))) {
            target = nullptr;
            return false;
        }
    }
    IDWriteTextFormat* format = nullptr;
    if (FAILED(write->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                       DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &format)))
        return false;
    format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    IDWriteInlineObject* ellipsis = nullptr; // a line too long for the panel ends in "…", as GDI's do
    if (SUCCEEDED(write->CreateEllipsisTrimmingSign(format, &ellipsis))) {
        const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        format->SetTrimming(&trimming, ellipsis);
    }
    bool drawn = false;
    GdiFlush(); // what GDI drew so far is under the text
    if (SUCCEEDED(target->BindDC(dc, &all))) {
        target->BeginDraw();
        ID2D1SolidColorBrush* brush = nullptr;
        for (int i = 0; i < count; ++i) {
            const COLORREF c = lines[i].colour;
            const D2D1_COLOR_F colour{GetRValue(c) / 255.0f, GetGValue(c) / 255.0f, GetBValue(c) / 255.0f, 1.0f};
            if (brush)
                brush->SetColor(colour);
            else if (FAILED(target->CreateSolidColorBrush(colour, &brush)))
                break;
            const RECT& b = lines[i].box;
            target->DrawText(lines[i].words->c_str(), static_cast<UINT32>(lines[i].words->size()), format,
                             D2D1::RectF(static_cast<float>(b.left), static_cast<float>(b.top), static_cast<float>(b.right), static_cast<float>(b.bottom)),
                             brush, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT | D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
        const HRESULT result = target->EndDraw();
        drawn = brush && SUCCEEDED(result);
        if (brush)
            brush->Release();
        if (result == D2DERR_RECREATE_TARGET) {
            target->Release();
            target = nullptr;
        }
    }
    if (ellipsis)
        ellipsis->Release();
    format->Release();
    return drawn;
}

void key_name(unsigned key, wchar_t* out, int size)
{
    LONG scan = static_cast<LONG>(MapVirtualKeyW(key, MAPVK_VK_TO_VSC)) << 16;
    if (key >= VK_PRIOR && key <= VK_DELETE)
        scan |= 1 << 24; // the navigation keys are "extended": without this Insert reads as "Num 0"
    if (!GetKeyNameTextW(scan, out, size))
        std::swprintf(out, static_cast<std::size_t>(size), L"key %u", key);
}

void draw(HDC dc, const RECT& all)
{
    const int scale = MulDiv(all.right, 1000, kWidth);
    auto px = [scale](int v) { return MulDiv(v, scale, 1000); };
    auto font = [&](int size, int weight) {
        return CreateFontW(-px(size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    };
    const HFONT title = font(21, FW_BOLD), body = font(17, FW_SEMIBOLD), small_font = font(15, FW_NORMAL), small_bold = font(15, FW_SEMIBOLD);
    const HGDIOBJ old_font = SelectObject(dc, body);
    SetBkMode(dc, TRANSPARENT);
    auto fill = [&](int left, int top, int right, int bottom, COLORREF colour) {
        const RECT r{left, top, right, bottom};
        SetDCBrushColor(dc, colour);
        FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    };
    auto round_box = [&](int left, int top, int right, int bottom, COLORREF colour) {
        SetDCBrushColor(dc, colour);
        SetDCPenColor(dc, colour);
        const HGDIOBJ old_brush = SelectObject(dc, GetStockObject(DC_BRUSH)), old_pen = SelectObject(dc, GetStockObject(DC_PEN));
        RoundRect(dc, left, top, right, bottom, bottom - top, bottom - top);
        SelectObject(dc, old_brush);
        SelectObject(dc, old_pen);
    };
    auto width = [&](const wchar_t* words) {
        SIZE size{};
        GetTextExtentPoint32W(dc, words, static_cast<int>(std::wcslen(words)), &size);
        return static_cast<int>(size.cx);
    };
    auto text = [&](const wchar_t* words, int left, int top, int right, int bottom, COLORREF colour, UINT how) {
        RECT r{left, top, right, bottom};
        SetTextColor(dc, colour);
        DrawTextW(dc, words, -1, &r, how | DT_NOPREFIX | (how & DT_WORDBREAK ? 0 : DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS));
    };

    const int left = px(kLeft), right = all.right - px(kRight), tabs = px(kHeader), rows = px(kHeader + kTabBar);
    fill(0, 0, all.right, all.bottom, kBack);
    fill(0, 0, px(4), all.bottom, kAccent);
    SelectObject(dc, title);
    text(L"WAiNK Discord Presence", left, 0, right, tabs, kText, DT_LEFT);
    SelectObject(dc, small_font);
    text(L"" NRP_VERSION, left, 0, right, tabs, kDim, DT_RIGHT);

    // The tabs, between the keys that change them.
    SelectObject(dc, small_bold);
    const int key = px(24), key_top = tabs + px(6), first = left + key + px(10), last = right - key - px(10);
    round_box(left, key_top, left + key, key_top + key, kTrack);
    text(L"Q", left, key_top, left + key, key_top + key, kText, DT_CENTER);
    round_box(right - key, key_top, right, key_top + key, kTrack);
    text(L"E", right - key, key_top, right, key_top + key, kText, DT_CENTER);
    fill(px(4), rows - px(1), all.right, rows, kTrack);
    SelectObject(dc, body);
    for (int t = 0; t < kTabCount; ++t) {
        const int from = first + (last - first) * t / kTabCount, to = first + (last - first) * (t + 1) / kTabCount;
        text(kTabs[t], from, tabs, to, rows - px(3), t == g_tab ? kText : kDim, DT_CENTER);
        if (t == g_tab)
            fill(from + px(10), rows - px(3), to - px(10), rows, kAccent);
    }

    for (int n = 0; n < rows_in(g_tab); ++n) {
        const Row& row = row_at(g_tab, n);
        const int top = rows + px(n * kRowHeight), bottom = rows + px((n + 1) * kRowHeight), middle = (top + bottom) / 2;
        const bool chosen = n == g_row;
        const int value = row.get(g_config);
        if (chosen)
            fill(px(4), top, all.right, bottom, kChosen);
        text(row.label, left, top, right, bottom, kText, DT_LEFT);
        if (is_switch(row)) {
            const int start = right - px(44), half = px(11);
            round_box(start, middle - half, right, middle + half, value == 1 ? kAccent : kTrack);
            const int knob = value == 1 ? right - px(20) : start + px(3);
            round_box(knob, middle - half + px(3), knob + px(17), middle + half - px(3), kText);
        } else {
            const wchar_t* name = value >= 0 ? row.names[value] : L"Your own";
            const int name_right = right - px(18);
            text(L"\u203A", left, top, right, bottom, chosen ? kText : kTrack, DT_RIGHT);
            text(name, left, top, name_right, bottom, value >= 0 ? kText : kDim, DT_RIGHT);
            text(L"\u2039", left, top, name_right - width(name) - px(10), bottom, chosen ? kText : kTrack, DT_RIGHT);
        }
    }

    // What the chosen row does.
    const Row& chosen = row_at(g_tab, g_row);
    const int help = rows + px(most_rows() * kRowHeight), preview = help + px(kHelp), foot = all.bottom - px(kFooter);
    fill(px(4), help, all.right, help + px(1), kTrack);
    SelectObject(dc, small_font);
    text(chosen.help, left, help + px(8), right, preview, kDim, DT_LEFT | DT_WORDBREAK);

    // What Discord is being sent.
    fill(px(4), preview, all.right, foot, kPreviewBack);
    std::wstring lines[3];
    {
        std::lock_guard<std::mutex> hold(g_preview_lock);
        for (int i = 0; i < 3; ++i)
            lines[i] = g_preview[i];
    }
    SelectObject(dc, small_bold);
    text(L"ON DISCORD", left, preview + px(6), right, preview + px(26), kDim, DT_LEFT);
    text(L"live", left, preview + px(6), right, preview + px(26), kAccent, DT_RIGHT);
    SelectObject(dc, small_font);
    if (lines[0].empty() && lines[1].empty() && lines[2].empty())
        lines[0] = L"Grand Theft Auto VI (no text: the title, the picture and the time played)";
    const std::wstring hover = lines[2].empty() ? std::wstring() : L"On hover: " + lines[2];
    const Line shown[3] = {{&lines[0], {left, preview + px(26), right, preview + px(48)}, kText},
                           {&lines[1], {left, preview + px(48), right, preview + px(70)}, kText},
                           {&hover, {left, preview + px(70), right, preview + px(92)}, kDim}};
    const int count = hover.empty() ? 2 : 3;
    if (!colour_lines(dc, all, static_cast<float>(px(15)), shown, count))
        for (int i = 0; i < count; ++i) {
            const RECT& b = shown[i].box;
            text(plain(*shown[i].words).c_str(), b.left, b.top, b.right, b.bottom, shown[i].colour, DT_LEFT);
        }

    wchar_t open[32], hint[128];
    key_name(g_key, open, static_cast<int>(std::size(open)));
    std::swprintf(hint, std::size(hint), L"\u2191\u2193 move     \u2190\u2192 change     Q E tabs     %ls close", open);
    text(hint, left, foot, right, all.bottom - px(2), kDim, DT_LEFT);

    SelectObject(dc, old_font);
    DeleteObject(title);
    DeleteObject(body);
    DeleteObject(small_font);
    DeleteObject(small_bold);
}

void paint(HDC screen)
{
    RECT all;
    GetClientRect(g_panel, &all);
    const HDC dc = CreateCompatibleDC(screen); // drawn off screen, then copied: no flicker
    const HBITMAP bitmap = CreateCompatibleBitmap(screen, all.right, all.bottom);
    const HGDIOBJ old_bitmap = SelectObject(dc, bitmap);
    draw(dc, all);
    BitBlt(screen, 0, 0, all.right, all.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old_bitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

// A key of the open menu, on the menu's thread, after the hook has kept it from the game.
void act(unsigned key)
{
    if (key == VK_BACK || key == VK_ESCAPE) {
        show(false);
        return;
    }
    if (!g_open)
        return;
    const int count = rows_in(g_tab);
    switch (key) {
    case VK_UP: g_row = (g_row + count - 1) % count; break;
    case VK_DOWN: g_row = (g_row + 1) % count; break;
    case VK_LEFT: change(row_at(g_tab, g_row), -1); break;
    case VK_RIGHT:
    case VK_RETURN: change(row_at(g_tab, g_row), 1); break;
    case 'Q':
    case 'E':
        g_tab = (g_tab + (key == 'E' ? 1 : kTabCount - 1)) % kTabCount;
        g_row = 0;
        break;
    default: break;
    }
}

LRESULT CALLBACK panel_proc(HWND window, UINT message, WPARAM w, LPARAM l)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT ps;
        paint(BeginPaint(window, &ps));
        EndPaint(window, &ps);
        return 0;
    }
    if (message == WM_APP) { // the menu key: open or close
        show(g_open);
        return 0;
    }
    if (message == WM_APP + 1) { // a key of the open menu
        act(static_cast<unsigned>(w));
        InvalidateRect(g_panel, nullptr, FALSE);
        return 0;
    }
    if (message == WM_TIMER && w == 2) { // the menu key while the menu is closed: looked at, not taken from the game
        const bool down = GetAsyncKeyState(static_cast<int>(g_key)) < 0;
        if (down && !g_key_down && !g_open && game_in_front())
            show(true);
        g_key_down = down;
        return 0;
    }
    if (message == WM_TIMER) { // follow the game's window, show what Discord gets, and go when the game is not in front
        if (!game_in_front()) {
            show(false);
        } else {
            place();
            InvalidateRect(g_panel, nullptr, FALSE);
        }
        return 0;
    }
    return DefWindowProcW(window, message, w, l);
}

// Hooked only while the menu is open: every key press of the system then passes here, and only those
// made in the game are looked at. The keys the menu uses are kept from the game, so the arrows do not
// also steer. Windows drops a hook that is slow to answer, so the work is posted to the menu's window.
LRESULT CALLBACK keys(int code, WPARAM w, LPARAM l)
{
    if (code != HC_ACTION)
        return CallNextHookEx(nullptr, code, w, l);
    const auto& key = *reinterpret_cast<const KBDLLHOOKSTRUCT*>(l);
    if ((w == WM_KEYUP || w == WM_SYSKEYUP) && key.vkCode == g_key)
        g_key_held = false;
    if ((w != WM_KEYDOWN && w != WM_SYSKEYDOWN) || !game_in_front())
        return CallNextHookEx(nullptr, code, w, l);
    if (key.vkCode == g_key) {
        if (g_key_held) // the press that opened the menu, repeating: it goes on to the game as it began
            return CallNextHookEx(nullptr, code, w, l);
        g_key_held = true;
        g_open = false;
        PostMessageW(g_panel, WM_APP, 0, 0);
        return 1;
    }
    if (!g_open)
        return CallNextHookEx(nullptr, code, w, l);
    switch (key.vkCode) {
    case 'Q':
    case 'E':
        if (GetAsyncKeyState(VK_LWIN) < 0 || GetAsyncKeyState(VK_RWIN) < 0) // a Windows shortcut
            return CallNextHookEx(nullptr, code, w, l);
        [[fallthrough]];
    case VK_UP:
    case VK_DOWN:
    case VK_LEFT:
    case VK_RIGHT:
    case VK_RETURN:
    case VK_BACK:
    case VK_ESCAPE:
        if (key.vkCode == VK_BACK || key.vkCode == VK_ESCAPE)
            g_open = false; // what follows goes to the game again
        PostMessageW(g_panel, WM_APP + 1, key.vkCode, 0);
        return 1;
    default: return CallNextHookEx(nullptr, code, w, l);
    }
}

DWORD WINAPI menu_thread(void* self)
{
    WNDCLASSW type{};
    type.lpfnWndProc = &panel_proc;
    type.hInstance = static_cast<HINSTANCE>(self);
    type.lpszClassName = L"WAiNKDiscordPresenceMenu";
    RegisterClassW(&type);
    // Never takes the focus or the mouse: the game stays the window in front.
    g_panel = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, type.lpszClassName,
                              L"WAiNK Discord Presence", WS_POPUP, 0, 0, kWidth, panel_height(), nullptr, nullptr, type.hInstance, nullptr);
    if (!g_panel) {
        NRP_LOG("menu: its window could not be made (%lu): no menu", GetLastError());
        return 0;
    }
    SetLayeredWindowAttributes(g_panel, 0, 242, LWA_ALPHA);
    g_self = static_cast<HINSTANCE>(self);
    SetTimer(g_panel, 2, 15, nullptr); // looks at the menu key; a key press lasts longer than this
    wchar_t name[32];
    key_name(g_key, name, static_cast<int>(std::size(name)));
    NRP_LOG("menu: %s in the game opens it", narrow(name).c_str());
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0)
        DispatchMessageW(&message);
    if (g_hook)
        UnhookWindowsHookEx(g_hook);
    return 0;
}

} // namespace

void start(HINSTANCE self, const std::wstring& ini_path, unsigned key)
{
    if (!key) {
        NRP_LOG("menu: off ([advanced] menu_key = 0)");
        return;
    }
    g_path = ini_path;
    g_key = key;
    if (HANDLE thread = CreateThread(nullptr, 0, &menu_thread, self, 0, nullptr))
        CloseHandle(thread);
}

bool changed() { return g_changed.exchange(false); }

void preview(const std::string& details, const std::string& state, const std::string& hover)
{
    const std::wstring now[3] = {wide(details), wide(state), wide(hover)};
    bool changed = false;
    {
        std::lock_guard<std::mutex> hold(g_preview_lock);
        for (int i = 0; i < 3; ++i)
            if (g_preview[i] != now[i]) {
                g_preview[i] = now[i];
                changed = true;
            }
    }
    if (changed && g_open && g_panel)
        InvalidateRect(g_panel, nullptr, FALSE); // the menu's thread draws it at once
}

void wait(unsigned ms) { WaitForSingleObject(wake_event(), ms); }

} // namespace nrp::menu
