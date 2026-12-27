// Discord's local RPC, spoken directly: no Discord SDK, no bridge program.
//
// The Discord client listens on the named pipe \\.\pipe\discord-ipc-N (N = 0..9). Each message is
// an opcode (u32, little-endian), the payload's length (u32) and the payload, JSON in UTF-8:
// opcode 0 is the handshake ({"v":1,"client_id":...}), 1 a command or its answer, 2 close, 3 ping and
// 4 pong. SET_ACTIVITY with an activity sets the presence; with none it clears it, as does closing
// the pipe.
#pragma once

#include <cstdint>
#include <string>

#include "presence.hpp"

namespace nrp::discord {

std::string escape(const std::string& text); // a JSON string's inside
std::string activity_json(const Activity& a, std::uint32_t pid, unsigned nonce);
std::string clear_json(std::uint32_t pid, unsigned nonce);

class Ipc {
public:
    Ipc() = default;
    Ipc(const Ipc&) = delete;
    Ipc& operator=(const Ipc&) = delete;
    ~Ipc() { close(); }

    // Opens the first pipe that answers and makes the handshake. `why` says what went wrong.
    bool connect(const std::string& client_id, std::string& why);
    bool connected() const;

    bool set_activity(const Activity& a, std::string& why);
    bool clear(std::string& why);

    // Reads what Discord sent since (answering its pings). False once the pipe is closed.
    bool pump(std::string& why);

    void close();

private:
    bool write(std::uint32_t op, const std::string& json);
    // 1 when a message was read, 0 when none came within `wait_ms`, -1 when the pipe is gone.
    int read(std::uint32_t& op, std::string& json, unsigned wait_ms);

    void* pipe_ = nullptr; // HANDLE
    unsigned nonce_ = 0;
};

} // namespace nrp::discord
