#include "discord_ipc.h"
#include "logger.h"

#include <windows.h>

#include <cstdio>
#include <vector>

namespace vicerpc {

namespace {
constexpr uint32_t kMaxIncomingPayload = 64 * 1024;
}  // namespace

DiscordIpcClient::~DiscordIpcClient() {
    Disconnect();
}

std::string DiscordIpcClient::EscapeJson(const std::string& input) {
    std::string out;
    out.reserve(input.size() + 8);
    for (unsigned char c : input) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char hex[7];
                    std::snprintf(hex, sizeof(hex), "\\u%04x", static_cast<unsigned int>(c));
                    out += hex;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

bool DiscordIpcClient::Connect(const std::string& clientId, const std::atomic<bool>* running) {
    Disconnect();
    lastReply_.clear();
    lastError_.clear();

    auto isCancelled = [&]() -> bool {
        return running != nullptr && !running->load(std::memory_order_acquire);
    };

    for (int i = 0; i < 10; ++i) {
        if (isCancelled()) return false;

        wchar_t pipeName[64];
        std::swprintf(pipeName, 64, L"\\\\.\\pipe\\discord-ipc-%d", i);

        HANDLE h = CreateFileW(pipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                               OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_PIPE_BUSY) {
            if (!isCancelled() && WaitNamedPipeW(pipeName, 200)) {
                h = CreateFileW(pipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                OPEN_EXISTING, 0, nullptr);
            }
        }
        if (h == INVALID_HANDLE_VALUE) {
            continue;
        }

        pipe_ = h;
        pipeIndex_ = i;
        std::string handshake = "{\"v\":1,\"client_id\":\"" + EscapeJson(clientId) + "\"}";
        if (!WriteFrame(Opcode::Handshake, handshake)) {
            lastError_ = "Failed to write handshake to discord-ipc-" + std::to_string(i);
            Disconnect();
            continue;
        }

        // Brief non-blocking wait (up to 1s) for Discord's READY frame.
        for (int attempt = 0; attempt < 20; ++attempt) {
            if (isCancelled()) {
                Disconnect();
                return false;
            }
            uint32_t op = 0;
            std::string reply;
            bool hadData = false;
            if (!ReadFrameNonBlocking(op, reply, hadData)) {
                lastError_ = "Pipe closed while waiting for READY on discord-ipc-" + std::to_string(i);
                Disconnect();
                break;
            }
            if (hadData) {
                lastReply_ = reply;
                if (op == static_cast<uint32_t>(Opcode::Close)) {
                    lastError_ = "Discord closed IPC during handshake: " + reply;
                    Logger::Instance().Warn(lastError_);
                    Disconnect();
                    break;
                }
                Logger::Instance().Info("Connected to discord-ipc-" + std::to_string(i));
                return true;
            }
            Sleep(50);
        }

        if (pipe_ != nullptr) {
            // Connected and handshake written cleanly even if READY arrives slightly later.
            Logger::Instance().Info("Connected to discord-ipc-" + std::to_string(i));
            return true;
        }
    }

    if (lastError_.empty()) {
        lastError_ = "No Discord IPC pipe found (discord-ipc-0..9). Make sure Discord Desktop is running.";
    }
    return false;
}

void DiscordIpcClient::Disconnect() {
    if (pipe_ != nullptr) {
        WriteFrame(Opcode::Close, "{}");
        CloseHandle(static_cast<HANDLE>(pipe_));
        pipe_ = nullptr;
        pipeIndex_ = -1;
    }
}

bool DiscordIpcClient::WriteFrame(Opcode op, const std::string& payload) {
    if (pipe_ == nullptr) return false;

    uint32_t header[2];
    header[0] = static_cast<uint32_t>(op);
    header[1] = static_cast<uint32_t>(payload.size());

    std::vector<char> packet(sizeof(header) + payload.size());
    std::memcpy(packet.data(), header, sizeof(header));
    if (!payload.empty()) {
        std::memcpy(packet.data() + sizeof(header), payload.data(), payload.size());
    }

    DWORD totalWritten = 0;
    while (totalWritten < packet.size()) {
        DWORD written = 0;
        BOOL ok = WriteFile(static_cast<HANDLE>(pipe_),
                            packet.data() + totalWritten,
                            static_cast<DWORD>(packet.size() - totalWritten),
                            &written, nullptr);
        if (!ok || written == 0) {
            return false;
        }
        totalWritten += written;
    }
    return true;
}

bool DiscordIpcClient::ReadFrameNonBlocking(uint32_t& outOp, std::string& outPayload, bool& outHadData) {
    outHadData = false;
    if (pipe_ == nullptr) return false;

    DWORD available = 0;
    if (!PeekNamedPipe(static_cast<HANDLE>(pipe_), nullptr, 0, nullptr, &available, nullptr)) {
        return false;
    }
    if (available < 8) {
        return true;
    }

    uint32_t header[2] = {0, 0};
    DWORD bytesRead = 0;
    if (!ReadFile(static_cast<HANDLE>(pipe_), header, 8, &bytesRead, nullptr) || bytesRead != 8) {
        return false;
    }

    outOp = header[0];
    uint32_t len = header[1];
    if (len > kMaxIncomingPayload) {
        return false;
    }

    outPayload.assign(len, '\0');
    DWORD totalRead = 0;
    while (totalRead < len) {
        DWORD chunk = 0;
        if (!ReadFile(static_cast<HANDLE>(pipe_), outPayload.data() + totalRead,
                      len - totalRead, &chunk, nullptr) || chunk == 0) {
            return false;
        }
        totalRead += chunk;
    }

    outHadData = true;
    return true;
}

bool DiscordIpcClient::PumpIncoming() {
    if (pipe_ == nullptr) return false;

    for (int i = 0; i < 8; ++i) {
        uint32_t op = 0;
        std::string payload;
        bool hadData = false;
        if (!ReadFrameNonBlocking(op, payload, hadData)) {
            Disconnect();
            return false;
        }
        if (!hadData) {
            break;
        }
        if (op == static_cast<uint32_t>(Opcode::Ping)) {
            if (!WriteFrame(Opcode::Pong, payload)) {
                Disconnect();
                return false;
            }
        } else if (op == static_cast<uint32_t>(Opcode::Close)) {
            lastReply_ = payload;
            lastError_ = "Discord closed IPC connection: " + payload;
            Logger::Instance().Warn(lastError_);
            Disconnect();
            return false;
        } else if (op == static_cast<uint32_t>(Opcode::Frame)) {
            lastReply_ = payload;
            if (payload.find("\"evt\":\"ERROR\"") != std::string::npos) {
                lastError_ = "Discord IPC error: " + payload;
                Logger::Instance().Warn(lastError_);
            }
        }
    }
    return true;
}

bool DiscordIpcClient::SendActivity(const DiscordActivity& activity, uint32_t pid) {
    if (pipe_ == nullptr) return false;
    if (!PumpIncoming()) return false;

    ++nonceCounter_;

    std::string json = "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":";
    json += std::to_string(pid);
    json += ",\"activity\":{";

    bool firstField = true;
    auto addField = [&](const char* key, const std::string& val, bool quote) {
        if (!firstField) json += ",";
        firstField = false;
        json += "\"";
        json += key;
        json += "\":";
        if (quote) {
            json += "\"";
            json += EscapeJson(val);
            json += "\"";
        } else {
            json += val;
        }
    };

    if (!activity.details.empty()) {
        addField("details", activity.details, true);
    }
    if (!activity.state.empty()) {
        addField("state", activity.state, true);
    }
    if (activity.startTimestamp > 0) {
        addField("timestamps", "{\"start\":" + std::to_string(activity.startTimestamp) + "}", false);
    }

    bool hasAssets = !activity.largeImageKey.empty() || !activity.smallImageKey.empty();
    if (hasAssets) {
        std::string assets = "{";
        bool firstAsset = true;
        auto addAsset = [&](const char* k, const std::string& v) {
            if (v.empty()) return;
            if (!firstAsset) assets += ",";
            firstAsset = false;
            assets += "\"";
            assets += k;
            assets += "\":\"";
            assets += EscapeJson(v);
            assets += "\"";
        };
        addAsset("large_image", activity.largeImageKey);
        addAsset("large_text", activity.largeImageText);
        addAsset("small_image", activity.smallImageKey);
        addAsset("small_text", activity.smallImageText);
        assets += "}";
        addField("assets", assets, false);
    }

    json += "}},\"nonce\":\"vicerpc-";
    json += std::to_string(nonceCounter_);
    json += "\"}";

    if (!WriteFrame(Opcode::Frame, json)) {
        Disconnect();
        return false;
    }
    return true;
}

bool DiscordIpcClient::ClearActivity(uint32_t pid) {
    if (pipe_ == nullptr) return false;
    ++nonceCounter_;
    std::string json = "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" +
                       std::to_string(pid) + ",\"activity\":null},\"nonce\":\"vicerpc-" +
                       std::to_string(nonceCounter_) + "\"}";
    if (!WriteFrame(Opcode::Frame, json)) {
        Disconnect();
        return false;
    }
    return true;
}

}  // namespace vicerpc
