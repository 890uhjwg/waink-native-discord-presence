#include "ini_edit.hpp"

#include <windows.h>

#include <cctype>
#include <fstream>
#include <sstream>
#include <vector>

namespace nrp::ini_edit {

namespace {

struct Line {
    std::string text; // without its ending
    std::string end;  // "\r\n", "\n", or "" for a last line with none
};

std::vector<Line> split(const std::string& text)
{
    std::vector<Line> lines;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t nl = text.find('\n', at);
        if (nl == std::string::npos) {
            lines.push_back({text.substr(at), ""});
            break;
        }
        const bool cr = nl > at && text[nl - 1] == '\r';
        lines.push_back({text.substr(at, nl - at - (cr ? 1 : 0)), cr ? "\r\n" : "\n"});
        at = nl + 1;
    }
    return lines;
}

std::string join(const std::vector<Line>& lines)
{
    std::string text;
    for (const Line& line : lines)
        text += line.text + line.end;
    return text;
}

std::string lower(std::string s)
{
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trim(const std::string& s)
{
    const std::size_t a = s.find_first_not_of(" \t");
    if (a == std::string::npos)
        return {};
    return s.substr(a, s.find_last_not_of(" \t") - a + 1);
}

// The section a "[name]" line opens, lower case; empty for any other line.
std::string section_of(const std::string& line)
{
    const std::string t = trim(line);
    if (t.size() < 2 || t.front() != '[' || t.back() != ']')
        return {};
    return lower(trim(t.substr(1, t.size() - 2)));
}

bool is_section(const std::string& line)
{
    const std::string t = trim(line);
    return t.size() >= 2 && t.front() == '[' && t.back() == ']';
}

// The key a line sets, lower case, or empty; `commented` says it is a "; key = value" line. A key is one
// word of letters, digits and _, so a note such as "; {chapter} is the chapter = ..." is not one.
std::string key_of(const std::string& line, bool& commented)
{
    commented = false;
    std::size_t i = line.find_first_not_of(" \t");
    if (i == std::string::npos)
        return {};
    if (line[i] == ';' || line[i] == '#') {
        commented = true;
        i = line.find_first_not_of(" \t", i + 1);
        if (i == std::string::npos)
            return {};
    }
    const std::size_t equals = line.find('=', i);
    if (equals == std::string::npos)
        return {};
    const std::string key = trim(line.substr(i, equals - i));
    if (key.empty())
        return {};
    for (const char c : key)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_')
            return {};
    return lower(key);
}

std::string ending_of(const std::string& text) { return text.find("\r\n") != std::string::npos ? "\r\n" : "\n"; }

// Where the section's lines are: [first, last) after its "[name]" line; header is -1 when it is not there.
struct Span {
    int header = -1, first = 0, last = 0;
};

Span find_section(const std::vector<Line>& lines, const std::string& section)
{
    Span span;
    const std::string want = lower(section);
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        if (span.header < 0) {
            if (section_of(lines[i].text) == want && is_section(lines[i].text)) {
                span.header = i;
                span.first = span.last = i + 1;
            }
        } else if (is_section(lines[i].text)) {
            break;
        } else {
            span.last = i + 1;
        }
    }
    return span;
}

// The last line of the span that sets the key, commented out or not as asked; -1 for none.
int find_key(const std::vector<Line>& lines, const Span& span, const std::string& key, bool want_commented)
{
    const std::string want = lower(key);
    int found = -1;
    for (int i = span.first; i < span.last; ++i) {
        bool commented = false;
        if (key_of(lines[i].text, commented) == want && commented == want_commented)
            found = i;
    }
    return found;
}

std::string indent_of(const std::string& line) { return line.substr(0, line.find_first_not_of(" \t") == std::string::npos ? 0 : line.find_first_not_of(" \t")); }

} // namespace

std::string set(const std::string& text, const std::string& section, const std::string& key, const std::string& value)
{
    std::vector<Line> lines = split(text);
    const std::string end = ending_of(text);
    const Span span = find_section(lines, section);
    if (span.header >= 0) {
        if (const int at = find_key(lines, span, key, false); at >= 0) {
            // Keep "key =" as written, and the space after it if there was one.
            std::string& line = lines[at].text;
            const std::size_t equals = line.find('=');
            const bool spaced = equals + 1 < line.size() && (line[equals + 1] == ' ' || line[equals + 1] == '\t');
            line = line.substr(0, equals + 1) + (spaced && !value.empty() ? " " : "") + value;
            return join(lines);
        }
        if (const int at = find_key(lines, span, key, true); at >= 0) {
            lines[at].text = indent_of(lines[at].text) + key + " = " + value;
            return join(lines);
        }
        // After the section's last line that is not blank.
        int after = span.header;
        for (int i = span.first; i < span.last; ++i)
            if (!trim(lines[i].text).empty())
                after = i;
        if (lines[after].end.empty())
            lines[after].end = end;
        lines.insert(lines.begin() + after + 1, Line{key + " = " + value, end});
        return join(lines);
    }
    std::string out = text;
    if (!out.empty() && out.back() != '\n')
        out += end;
    if (!out.empty())
        out += end;
    return out + "[" + section + "]" + end + key + " = " + value + end;
}

std::string unset(const std::string& text, const std::string& section, const std::string& key)
{
    std::vector<Line> lines = split(text);
    const Span span = find_section(lines, section);
    if (span.header < 0)
        return text;
    bool changed = false;
    // Every line that sets it, so none is left to go over the preset.
    for (int i = span.first; i < span.last; ++i) {
        bool commented = false;
        if (key_of(lines[i].text, commented) == lower(key) && !commented) {
            const std::string& line = lines[i].text;
            const std::size_t start = line.find_first_not_of(" \t");
            lines[i].text = line.substr(0, start) + "; " + line.substr(start);
            changed = true;
        }
    }
    return changed ? join(lines) : text;
}

std::string read(const std::wstring& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
        return {};
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

bool save(const std::wstring& path, const std::string& text)
{
    const std::wstring part = path + L".part";
    {
        std::ofstream file(part, std::ios::binary | std::ios::trunc);
        if (!file)
            return false;
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!file)
            return false;
    }
    if (MoveFileExW(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(part.c_str());
    return false;
}

} // namespace nrp::ini_edit
