#include "runners.hpp"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <cwctype>

#include "config.hpp"

namespace nrp::runners {

namespace {

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::wstring lower(std::wstring s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return s;
}

std::string trim(const std::string& s)
{
    const auto b = s.find_first_not_of(" \t\r\n\"");
    if (b == std::string::npos)
        return {};
    return s.substr(b, s.find_last_not_of(" \t\r\n\"") - b + 1);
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

std::wstring folder(const std::wstring& path)
{
    const auto at = path.find_last_of(L"\\/");
    return at == std::wstring::npos ? std::wstring() : path.substr(0, at);
}

std::wstring file_name(const std::wstring& path) { return path.substr(path.find_last_of(L"\\/") + 1); }

bool starts_with(const std::wstring& s, const wchar_t* prefix) { return s.rfind(prefix, 0) == 0; }

std::wstring arg_after(const Environment& e, const wchar_t* flag)
{
    for (std::size_t i = 1; i + 1 < e.args.size(); ++i)
        if (lower(e.args[i]) == flag)
            return e.args[i + 1];
    return {};
}

// The text of a JSON string field, plainly (enough for version.json).
std::string json_string(const std::string& json, const char* name)
{
    const std::string key = std::string("\"") + name + "\"";
    auto at = json.find(key);
    if (at == std::string::npos)
        return {};
    at = json.find('"', json.find(':', at + key.size()) + 1);
    if (at == std::string::npos)
        return {};
    const auto end = json.find('"', at + 1);
    return end == std::string::npos ? std::string() : json.substr(at + 1, end - at - 1);
}

std::string first_line(const std::string& text) { return trim(text.substr(0, text.find_first_of("\r\n"))); }

// A runner's setting: the variable when it is set, else the settings file's key.
std::string setting(const Environment& e, const Ini& file, const char* section, const char* key, const char* variable)
{
    if (variable) {
        const std::string v = trim(e.env(variable));
        if (!v.empty())
            return v;
    }
    return trim(file.get(section, key, ""));
}

// <data>\7952987A\settings.ini of the larp family.
std::wstring larp_settings(const Environment& e, const char* data_variable, const wchar_t* local_folder)
{
    std::wstring data = widen(e.env(data_variable));
    if (data.empty()) {
        const std::wstring beside = folder(e.exe) + L"\\data";
        const std::wstring root_data = folder(folder(e.exe)) + L"\\data";
        if (e.is_dir(beside))
            data = beside;
        else if (e.is_dir(root_data))
            data = root_data;
        else if (!e.local_app_data.empty())
            data = e.local_app_data + L"\\" + local_folder + L"\\data";
    }
    return data.empty() ? std::wstring() : data + L"\\7952987A\\settings.ini";
}

} // namespace

std::string title_case(const std::string& setting)
{
    static const char* const kUpper[] = {"pc", "dlss", "dlaa", "fsr", "rr", "fg", "hdr", "vrr", "rt", "ai", "cas", "4k", "8k"};
    std::string out, word;
    auto flush = [&] {
        if (word.empty())
            return;
        std::string w = lower(word);
        bool upper = false;
        for (const char* u : kUpper)
            upper |= w == u;
        if (w == "xess")
            w = "XeSS";
        else if (upper)
            std::transform(w.begin(), w.end(), w.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        else
            w[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(w[0])));
        if (!out.empty())
            out += ' ';
        out += w;
        word.clear();
    };
    for (const char c : setting) {
        if (c == '_' || c == '-' || c == ' ')
            flush();
        else
            word += c;
    }
    flush();
    // "veryhigh" and the like, as Darner writes them
    if (out == "Veryhigh")
        return "Very High";
    if (out == "Ultraperformance")
        return "Ultra Performance";
    if (out == "Ultraquality")
        return "Ultra Quality";
    return out;
}

std::string upscaler_text(const std::string& upscaler, const std::string& mode)
{
    const std::string u = lower(trim(upscaler));
    if (u.empty() || u == "off" || u == "none" || u == "0")
        return {};
    std::string name = title_case(u);
    if (u == "fsr4")
        name = "FSR 4";
    const std::string m = lower(trim(mode));
    if (m.empty() || m == "default")
        return name;
    if (m == "native" || m == "dlaa")
        return u.rfind("dlss", 0) == 0 ? "DLAA" : name + " Native";
    return name + " " + title_case(m);
}

int multiplier(const std::string& setting)
{
    const std::string s = lower(trim(setting));
    if (s.empty() || s == "off")
        return 0;
    const int n = std::atoi(s.c_str());
    return n >= 2 && n <= 8 ? n : 0;
}

std::string framegen_text(const std::string& generator, int n)
{
    if (n < 2)
        return {};
    std::string g = lower(trim(generator));
    if (g.rfind("dlss", 0) == 0)
        g = "DLSS";
    else if (g == "fsr4")
        g = "FSR 4";
    else if (g.empty() || g == "auto")
        g.clear();
    else
        g = title_case(g);
    return (g.empty() ? "" : g + " ") + "FG " + std::to_string(n) + "x";
}

std::string resolution_text(const std::string& setting)
{
    std::string s = lower(trim(setting));
    if (s.empty())
        return {};
    if (s == "4k" || s == "2160")
        return "4K";
    if (s == "1440" || s == "1080to1440")
        return "1440p";
    if (s == "1080")
        return "1080p";
    const auto x = s.find('x');
    if (x != std::string::npos && x > 0 && x + 1 < s.size())
        return s.substr(0, x) + "\xC3\x97" + s.substr(x + 1); // ×
    return setting;
}

namespace {

struct Known {
    const char* key; // lower case, no spaces, dashes or underscores
    Family family;
    const char* name;
};
constexpr Known kKnown[] = {
    {"vodka", Family::Larp, "Vodka"},
    {"larp", Family::Larp, "larp"},
    {"larpcity", Family::Larp, "LarpCity"},
    {"dagorhir", Family::Larp, "Dagorhir"},
    {"larpmorebetter", Family::LarpMoreBetter, "larp-more-better"},
    {"lmb", Family::LarpMoreBetter, "larp-more-better"},
    {"clancy", Family::Clancy, "Clancy"},
    {"darner", Family::Darner, "Darner"},
    {"victory", Family::Victory, "VIctory"},
    {"mothercore", Family::Mothercore, "Mothercore"},
    {"xcl", Family::Xcl, "XCL"},
};

const Known* known(const std::string& name)
{
    std::string key;
    for (const char c : name)
        if (c != ' ' && c != '-' && c != '_')
            key += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (const Known& k : kKnown)
        if (key == k.key)
            return &k;
    return nullptr;
}

// Where a runner of this family keeps its version and settings.
Runner locate(Family family, const char* name, const Environment& e)
{
    const std::wstring dir = folder(e.exe), root = folder(dir);
    Runner r{family, name, "", {}};
    switch (family) {
    case Family::Larp:
        r.settings = larp_settings(e, "LARP_DATA_DIR", L"larp");
        break;
    case Family::LarpMoreBetter: {
        r.version = json_string(e.read(dir + L"\\version.json"), "version");
        r.settings = arg_after(e, L"--config");
        if (r.settings.empty())
            r.settings = widen(e.env("LARP_CONFIG"));
        if (r.settings.empty())
            r.settings = root + L"\\lmb.toml";
        break;
    }
    case Family::Clancy:
        r.version = first_line(e.read(root + L"\\VERSION"));
        r.settings = larp_settings(e, "CLANCY_DATA_DIR", L"clancy");
        break;
    case Family::Mothercore:
        r.version = first_line(e.read(dir + L"\\VERSION"));
        if (r.version.empty())
            r.version = first_line(e.read(root + L"\\VERSION"));
        break;
    case Family::Darner:
    case Family::Victory: {
        // The log's first line: "# console=... build=release version=..."
        const std::string head = first_line(e.read(widen(e.env(family == Family::Darner ? "DARNER_LOG_FILE" : "VICTORY_LOG_FILE"))));
        if (const auto at = head.find("version="); at != std::string::npos) {
            const auto end = head.find(' ', at);
            r.version = head.substr(at + 8, end == std::string::npos ? std::string::npos : end - at - 8);
        }
        break;
    }
    default:
        break;
    }
    return r;
}

} // namespace

Runner identify(const Environment& e, const std::string& named)
{
    if (!named.empty() && lower(named) != "auto") {
        if (const Known* k = known(named))
            return locate(k->family, k->name, e);
        Runner r = identify(e, "");
        r.name = named;
        return r;
    }
    const std::wstring exe = lower(file_name(e.exe));
    const std::wstring stem = exe.substr(0, exe.find_last_of(L'.'));
    for (const Known& k : kKnown)
        if (k.family != Family::LarpMoreBetter && std::strcmp(k.key, "larp") != 0 && std::strcmp(k.key, "larpcity") != 0) {
            std::wstring prefix;
            for (const char* c = k.key; *c; ++c)
                prefix += static_cast<wchar_t>(*c);
            if (starts_with(stem, prefix.c_str()))
                return locate(k.family, k.name, e);
        }
    if (!e.env("DARNER_LOG_FILE").empty() || !e.env("DARNER_MENU_DLSS").empty())
        return locate(Family::Darner, "Darner", e);
    if (!e.env("VICTORY_MENU_DLSS").empty())
        return locate(Family::Victory, "VIctory", e);
    if (!e.env("CLANCY_DATA_DIR").empty())
        return locate(Family::Clancy, "Clancy", e);
    if (starts_with(stem, L"larp")) {
        const std::wstring dir = folder(e.exe);
        const std::wstring config = lower(file_name(arg_after(e, L"--config").empty() ? widen(e.env("LARP_CONFIG")) : arg_after(e, L"--config")));
        if (e.read(dir + L"\\version.json").find("larp-more-better") != std::string::npos || config.find(L"lmb") != std::wstring::npos)
            return locate(Family::LarpMoreBetter, "larp-more-better", e);
        return locate(Family::Larp, "larp", e);
    }
    // Unknown: the exe's own name, and the LARP_* scheme if it uses it.
    const std::wstring own = file_name(e.exe);
    std::string name;
    for (const wchar_t c : own.substr(0, own.find_last_of(L'.')))
        name += c < 0x80 ? static_cast<char>(c) : '?';
    if (!e.env("LARP_UPSCALER").empty() || !e.env("LARP_DATA_DIR").empty()) {
        Runner r = locate(Family::Larp, "", e);
        r.name = name;
        return r;
    }
    return {Family::Unknown, name, "", {}};
}

System read_settings(const Runner& r, const Environment& e)
{
    System s;
    s.runner = r.name;
    s.runner_version = r.version;
    const Ini file = r.settings.empty() ? Ini() : Ini::parse(e.read(r.settings));
    switch (r.family) {
    case Family::Larp: {
        // Vodka and larp keep these under [picture]; older builds wrote them at the top of the file.
        auto picture = [&](const char* key, const char* variable) {
            const std::string v = setting(e, file, "picture", key, variable);
            return v.empty() ? trim(file.get("", key, "")) : v;
        };
        s.resolution = resolution_text(trim(e.env("LARP_RESOLUTION")));
        std::string upscaler = picture("upscaler", "LARP_UPSCALER");
        const std::string rr = lower(picture("ray_reconstruction", "LARP_RR"));
        if (lower(upscaler) == "dlss" && (rr == "on" || rr == "1" || rr == "true"))
            upscaler = "dlss-rr";
        s.upscaler = upscaler_text(upscaler, picture("upscaler_mode", "LARP_UPSCALER_SCALE"));
        s.framegen_multiplier = multiplier(picture("frame_generation", "LARP_FRAME_GENERATION"));
        s.framegen = framegen_text(picture("frame_generator", "LARP_FRAME_GENERATOR"), s.framegen_multiplier);
        break;
    }
    case Family::LarpMoreBetter: {
        // The TOML file is what the runner reads and writes back on F10, so it wins; the LARP_*
        // variables it put in the environment at start are the fallback.
        auto toml = [&](const char* section, const char* key, const char* variable) {
            const std::string v = trim(file.get(section, key, ""));
            return v.empty() && variable ? trim(e.env(variable)) : v;
        };
        s.resolution = resolution_text(toml("display", "resolution", "LARP_RESOLUTION"));
        std::string upscaler = toml("graphics", "upscaler", "LARP_UPSCALER");
        if (lower(upscaler) == "dlss" && file.get_bool("graphics", "ray_reconstruction", false))
            upscaler = "dlss-rr";
        s.upscaler = upscaler_text(upscaler, toml("graphics", "upscaler_mode", "LARP_UPSCALER_SCALE"));
        s.framegen_multiplier = multiplier(toml("graphics", "fg_multiplier", "LARP_FRAME_GENERATION"));
        s.framegen = framegen_text(toml("graphics", "fg_backend", "LARP_FRAME_GENERATOR"), s.framegen_multiplier);
        s.preset = title_case(toml("meta", "launcher_preset", nullptr));
        break;
    }
    case Family::Clancy: {
        s.resolution = resolution_text(trim(e.env("CLANCY_RESOLUTION")));
        s.upscaler = upscaler_text(setting(e, file, "", "upscaler", "CLANCY_UPSCALER"), setting(e, file, "", "upscaler_mode", "CLANCY_UPSCALER_SCALE"));
        s.framegen_multiplier = multiplier(setting(e, file, "", "frame_generation", "CLANCY_FRAME_GENERATION"));
        s.framegen = framegen_text(setting(e, file, "", "frame_generator", nullptr), s.framegen_multiplier);
        break;
    }
    case Family::Darner:
    case Family::Victory: {
        const std::string p = r.family == Family::Darner ? "DARNER_MENU_" : "VICTORY_MENU_";
        auto var = [&](const char* name) { return trim(e.env((p + name).c_str())); };
        s.resolution = resolution_text(var("RES"));
        const std::string dlss = lower(var("DLSS"));
        s.upscaler = dlss == "dlaa" ? "DLAA" : upscaler_text(dlss.empty() || dlss == "off" ? "" : "dlss", dlss);
        s.framegen_multiplier = multiplier(var("FRAMEGEN"));
        s.framegen = framegen_text(var("FG_TYPE"), s.framegen_multiplier);
        const std::string preset = lower(var("PRESET"));
        s.preset = preset == "custom" ? "" : title_case(preset);
        break;
    }
    default:
        break;
    }
    return s;
}

} // namespace nrp::runners
