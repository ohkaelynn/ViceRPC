#pragma once

#include "presence_formatter.h"

#include <atomic>
#include <cstdint>
#include <string>

namespace vicerpc {

class DiscordIpcClient {
public:
    DiscordIpcClient() = default;
    ~DiscordIpcClient();

    DiscordIpcClient(const DiscordIpcClient&) = delete;
    DiscordIpcClient& operator=(const DiscordIpcClient&) = delete;

    // Attempts to connect to \\.\pipe\discord-ipc-0..9 and complete Op 0 handshake.
    // If `running` is non-null and becomes false, aborts promptly for clean hot-reload.
    bool Connect(const std::string& clientId, const std::atomic<bool>* running = nullptr);

    // Cleanly sends Op 2 CLOSE and closes the Win32 pipe handle.
    void Disconnect();

    bool IsConnected() const { return pipe_ != nullptr; }
    int ConnectedPipeIndex() const { return pipeIndex_; }
    const std::string& LastReply() const { return lastReply_; }
    const std::string& LastError() const { return lastError_; }

    // Sends SET_ACTIVITY (Op 1). Returns false if the pipe broke.
    bool SendActivity(const DiscordActivity& activity, uint32_t pid);

    // Clears the current Discord activity (activity: null).
    bool ClearActivity(uint32_t pid);

    // Non-blocking drain of incoming pipe messages (handles PING -> PONG).
    bool PumpIncoming();

    // JSON string escaper (public for clarity/reuse).
    static std::string EscapeJson(const std::string& input);

private:
    enum class Opcode : uint32_t {
        Handshake = 0,
        Frame = 1,
        Close = 2,
        Ping = 3,
        Pong = 4
    };

    bool WriteFrame(Opcode op, const std::string& payload);
    bool ReadFrameNonBlocking(uint32_t& outOp, std::string& outPayload, bool& outHadData);

    void* pipe_ = nullptr;  // Win32 HANDLE
    int pipeIndex_ = -1;
    uint64_t nonceCounter_ = 0;
    std::string lastReply_;
    std::string lastError_;
};

}  // namespace vicerpc
