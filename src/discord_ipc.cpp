#include "discord_ipc.hpp"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <vector>

namespace nrp::discord {

namespace {

constexpr std::uint32_t kHandshake = 0, kFrame = 1, kClose = 2, kPing = 3, kPong = 4;
constexpr std::uint32_t kMaxPayload = 64 * 1024;

HANDLE handle(void* p) { return p ? static_cast<HANDLE>(p) : INVALID_HANDLE_VALUE; }

void field(std::string& json, bool& first, const char* name, const std::string& value)
{
    if (value.empty())
        return;
    json += first ? "" : ",";
    json += "\"";
    json += name;
    json += "\":\"" + escape(value) + "\"";
    first = false;
}

// The text of a JSON string field, plainly: enough for Discord's error messages.
std::string string_field(const std::string& json, const char* name)
{
    const std::string key = std::string("\"") + name + "\":\"";
    const auto at = json.find(key);
    if (at == std::string::npos)
        return {};
    const auto begin = at + key.size();
    const auto end = json.find('"', begin);
    return end == std::string::npos ? std::string() : json.substr(begin, end - begin);
}

} // namespace

std::string escape(const std::string& text)
{
    std::string out;
    out.reserve(text.size());
    for (const char ch : text) {
        const auto c = static_cast<unsigned char>(ch);
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                char hex[8];
                std::snprintf(hex, sizeof hex, "\\u%04x", c);
                out += hex;
            } else {
                out += ch; // UTF-8 passes through
            }
        }
    }
    return out;
}

std::string activity_json(const Activity& a, std::uint32_t pid, unsigned nonce)
{
    std::string activity = "{";
    bool first = true;
    field(activity, first, "details", a.details);
    field(activity, first, "state", a.state);
    if (a.start) {
        activity += first ? "" : ",";
        activity += "\"timestamps\":{\"start\":" + std::to_string(a.start) + "}";
        first = false;
    }
    std::string assets = "{";
    bool first_asset = true;
    field(assets, first_asset, "large_image", a.large_image);
    field(assets, first_asset, "large_text", a.large_text);
    field(assets, first_asset, "small_image", a.small_image);
    field(assets, first_asset, "small_text", a.small_text);
    assets += "}";
    if (!first_asset) {
        activity += first ? "" : ",";
        activity += "\"assets\":" + assets;
        first = false;
    }
    activity += first ? "" : ",";
    activity += "\"instance\":false}";
    return "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + std::to_string(pid) + ",\"activity\":" + activity + "},\"nonce\":\"" +
        std::to_string(nonce) + "\"}";
}

std::string clear_json(std::uint32_t pid, unsigned nonce)
{
    return "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + std::to_string(pid) + "},\"nonce\":\"" + std::to_string(nonce) + "\"}";
}

bool Ipc::connected() const { return pipe_ != nullptr; }

void Ipc::close()
{
    if (pipe_)
        CloseHandle(handle(pipe_));
    pipe_ = nullptr;
}

bool Ipc::write(std::uint32_t op, const std::string& json)
{
    std::vector<char> message(8 + json.size());
    const auto length = static_cast<std::uint32_t>(json.size());
    std::memcpy(message.data(), &op, 4);
    std::memcpy(message.data() + 4, &length, 4);
    std::memcpy(message.data() + 8, json.data(), json.size());
    DWORD written = 0;
    if (!WriteFile(handle(pipe_), message.data(), static_cast<DWORD>(message.size()), &written, nullptr) || written != message.size()) {
        close();
        return false;
    }
    return true;
}

int Ipc::read(std::uint32_t& op, std::string& json, unsigned wait_ms)
{
    const ULONGLONG until = GetTickCount64() + wait_ms;
    for (;;) {
        DWORD available = 0;
        if (!PeekNamedPipe(handle(pipe_), nullptr, 0, nullptr, &available, nullptr)) {
            close();
            return -1;
        }
        if (available >= 8)
            break;
        if (GetTickCount64() >= until)
            return 0;
        Sleep(10);
    }
    std::uint32_t header[2];
    DWORD got = 0;
    if (!ReadFile(handle(pipe_), header, sizeof header, &got, nullptr) || got != sizeof header || header[1] > kMaxPayload) {
        close();
        return -1;
    }
    op = header[0];
    json.assign(header[1], '\0');
    for (DWORD total = 0; total < header[1]; total += got)
        if (!ReadFile(handle(pipe_), json.data() + total, header[1] - total, &got, nullptr) || !got) {
            close();
            return -1;
        }
    return 1;
}

bool Ipc::connect(const std::string& client_id, std::string& why)
{
    close();
    for (int n = 0; n < 10 && !pipe_; ++n) {
        wchar_t name[64];
        std::swprintf(name, 64, L"\\\\.\\pipe\\discord-ipc-%d", n);
        const HANDLE h = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE)
            pipe_ = h;
    }
    if (!pipe_) {
        why = "Discord is not running (no discord-ipc pipe)";
        return false;
    }
    if (!write(kHandshake, "{\"v\":1,\"client_id\":\"" + escape(client_id) + "\"}")) {
        why = "the pipe closed during the handshake";
        return false;
    }
    std::uint32_t op = 0;
    std::string json;
    const int got = read(op, json, 5000);
    if (got == 1 && op == kFrame && json.find("\"READY\"") != std::string::npos)
        return true;
    if (got == 1 && op == kClose)
        why = "Discord refused the handshake: " + string_field(json, "message");
    else
        why = got == 0 ? "Discord did not answer the handshake" : "the pipe closed during the handshake";
    close();
    return false;
}

bool Ipc::pump(std::string& why)
{
    while (pipe_) {
        std::uint32_t op = 0;
        std::string json;
        const int got = read(op, json, 0);
        if (got < 0) {
            why = "Discord closed the pipe";
            return false;
        }
        if (got == 0)
            return true;
        if (op == kPing) {
            write(kPong, json);
        } else if (op == kClose) {
            why = "Discord closed the connection: " + string_field(json, "message");
            close();
            return false;
        } else if (json.find("\"evt\":\"ERROR\"") != std::string::npos) {
            why = "Discord: " + string_field(json, "message"); // reported, the connection stays
        }
    }
    why = "not connected";
    return false;
}

bool Ipc::set_activity(const Activity& a, std::string& why)
{
    if (!pipe_ || !write(kFrame, activity_json(a, GetCurrentProcessId(), ++nonce_))) {
        why = "the pipe is closed";
        return false;
    }
    return true;
}

bool Ipc::clear(std::string& why)
{
    if (!pipe_ || !write(kFrame, clear_json(GetCurrentProcessId(), ++nonce_))) {
        why = "the pipe is closed";
        return false;
    }
    return true;
}

} // namespace nrp::discord
