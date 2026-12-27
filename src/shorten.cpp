#include "shorten.hpp"

#include <cctype>
#include <vector>

namespace nrp::shorten {

namespace {

std::string upper_ascii(std::string s)
{
    for (char& c : s)
        if (c >= 'a' && c <= 'z')
            c = static_cast<char>(c - 'a' + 'A');
    return s;
}

std::string trim(const std::string& s)
{
    const auto first = s.find_first_not_of(' ');
    if (first == std::string::npos)
        return {};
    return s.substr(first, s.find_last_not_of(' ') - first + 1);
}

bool has_lower(const std::string& s)
{
    for (std::size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c >= 'a' && c <= 'z')
            return true;
        // À-Þ upper, à-þ lower: U+00E0-U+00FE is C3 A0-C3 BE
        if (c == 0xC3 && i + 1 < s.size() && static_cast<unsigned char>(s[i + 1]) >= 0xA0)
            return true;
    }
    return false;
}

bool is_vowel(char c)
{
    switch (c) {
    case 'A': case 'E': case 'I': case 'O': case 'U': case 'Y': return true;
    default: return false;
    }
}

// A word kept as it is written: an acronym or a number.
bool keep_as_is(const std::string& word)
{
    bool vowel = false, letter = false, roman = true;
    for (std::size_t i = 0; i < word.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(word[i]);
        if (c == '.' || c == '$' || c == '/' || std::isdigit(c))
            return true;
        if (c >= 'A' && c <= 'Z') {
            letter = true;
            vowel = vowel || is_vowel(static_cast<char>(c));
            roman = roman && (c == 'I' || c == 'V' || c == 'X');
        } else if (c == 0xC3) { // an accented capital is a vowel more often than not
            letter = vowel = true;
            roman = false;
            ++i;
        } else if (c >= 0x80) {
            letter = true;
            roman = false;
        }
    }
    if (!letter)
        return true;
    const bool long_enough = word.size() >= 2;
    return long_enough && (!vowel || roman);
}

// Lower case, from the first letter on: ASCII and À-Þ (C3 80-C3 9E, less × at C3 97).
std::string lower_from(const std::string& word, std::size_t from)
{
    std::string out = word;
    for (std::size_t i = from; i < out.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(out[i]);
        if (c >= 'A' && c <= 'Z')
            out[i] = static_cast<char>(c - 'A' + 'a');
        else if (c == 0xC3 && i + 1 < out.size()) {
            const unsigned char d = static_cast<unsigned char>(out[i + 1]);
            if (d >= 0x80 && d <= 0x9E && d != 0x97)
                out[i + 1] = static_cast<char>(d + 0x20);
            ++i;
        } else if (c >= 0x80) {
            // another script: leave the rest of the character
            while (i + 1 < out.size() && (static_cast<unsigned char>(out[i + 1]) & 0xC0) == 0x80)
                ++i;
        }
    }
    return out;
}

// The length of the word's first character, in bytes.
std::size_t first_char(const std::string& word)
{
    if (word.empty())
        return 0;
    const unsigned char c = static_cast<unsigned char>(word[0]);
    std::size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    return n > word.size() ? word.size() : n;
}

std::string capitalise(const std::string& word)
{
    if (keep_as_is(word))
        return word;
    // Parts joined by a hyphen each keep their capital: JAY-Z, ANNE-MARIE.
    std::string out;
    std::size_t at = 0;
    for (;;) {
        const std::size_t dash = word.find('-', at);
        const std::string part = word.substr(at, dash == std::string::npos ? std::string::npos : dash - at);
        out += lower_from(part, first_char(part));
        if (dash == std::string::npos)
            return out;
        out += '-';
        at = dash + 1;
    }
}

bool minor_word(const std::string& upper)
{
    static const char* const kMinor[] = {"A", "AN", "AND", "OF", "THE", "DE", "DEL", "LA", "EL", "Y", "DA", "DO", "VON", "VAN"};
    for (const char* m : kMinor)
        if (upper == m)
            return true;
    return false;
}

bool ends_with_keyword(const std::string& suffix)
{
    const std::string u = upper_ascii(suffix);
    static const char* const kWords[] = {"REMASTER", "VERSION", "EDIT", "MIX", "LIVE", "MONO", "STEREO", "DEMO", "SINGLE", "BONUS"};
    for (const char* w : kWords)
        if (u.find(w) != std::string::npos)
            return true;
    return false;
}

} // namespace

std::string name_case(const std::string& text)
{
    std::string out;
    std::size_t at = 0;
    bool first = true;
    while (at <= text.size()) {
        const std::size_t space = text.find(' ', at);
        const std::string word = text.substr(at, space == std::string::npos ? std::string::npos : space - at);
        if (!word.empty()) {
            if (!first && minor_word(word))
                out += lower_from(word, 0);
            else
                out += capitalise(word);
            first = false;
        }
        if (space == std::string::npos)
            break;
        out += ' ';
        at = space + 1;
    }
    return out;
}

std::string artist(const std::string& text, bool title_case)
{
    std::string lead = text;
    const std::string u = upper_ascii(text);
    static const char* const kJoins[] = {" FT. ", " FT ", " FEAT. ", " FEAT ", " FEATURING ", " WITH ", " X ", " VS. ", " VS "};
    std::size_t cut = std::string::npos;
    for (const char* j : kJoins) {
        const std::size_t at = u.find(j);
        if (at != std::string::npos && at > 0 && at < cut)
            cut = at;
    }
    if (cut != std::string::npos)
        lead = text.substr(0, cut);
    lead = trim(lead);
    while (!lead.empty() && lead.back() == ',')
        lead = trim(lead.substr(0, lead.size() - 1));
    if (title_case && !has_lower(lead))
        lead = name_case(lead);
    return lead;
}

std::string title(const std::string& text, std::size_t max)
{
    std::string t = trim(text);
    // A podcast: "Episode #402 - Family" -> "#402 Family".
    const std::string u = upper_ascii(t);
    if (u.rfind("EPISODE ", 0) == 0) {
        std::size_t at = 8;
        if (at < t.size() && t[at] == '#')
            ++at;
        std::size_t digits = at;
        while (digits < t.size() && std::isdigit(static_cast<unsigned char>(t[digits])))
            ++digits;
        if (digits > at && t.compare(digits, 3, " - ") == 0 && digits + 3 < t.size())
            t = "#" + t.substr(at, digits - at) + " " + trim(t.substr(digits + 3));
    }
    // What follows the title in brackets: "(A Vuo Mo)", "(feat. ...)", "[Remastered]".
    for (;;) {
        if (t.size() < 2 || (t.back() != ')' && t.back() != ']'))
            break;
        const char open = t.back() == ')' ? '(' : '[';
        const std::size_t at = t.rfind(open);
        if (at == std::string::npos || at == 0)
            break;
        const std::string rest = trim(t.substr(0, at));
        if (rest.empty())
            break;
        t = rest;
    }
    // " - Remastered 2011", " - Radio Edit", " - Live".
    if (const std::size_t dash = t.rfind(" - "); dash != std::string::npos && dash > 0 && ends_with_keyword(t.substr(dash + 3)))
        t = trim(t.substr(0, dash));
    if (max > 0 && t.size() > max) {
        std::size_t cut = t.rfind(' ', max - 3);
        if (cut == std::string::npos || cut == 0) {
            cut = max - 3;
            while (cut > 0 && (static_cast<unsigned char>(t[cut]) & 0xC0) == 0x80)
                --cut;
        }
        t = trim(t.substr(0, cut));
        while (!t.empty() && (t.back() == ',' || t.back() == '-' || t.back() == ':'))
            t = trim(t.substr(0, t.size() - 1));
        t += "\xE2\x80\xA6"; // …
    }
    return t;
}

} // namespace nrp::shorten
