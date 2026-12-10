#include "logger.h"

#include <windows.h>

#include <cstdio>
#include <mutex>
#include <unordered_set>

namespace vicerpc {

namespace {
std::mutex g_logMutex;
HANDLE g_logFile = INVALID_HANDLE_VALUE;
std::unordered_set<std::string> g_seenUnknownHashes;
}  // namespace

Logger& Logger::Instance() {
    static Logger instance;
    return instance;
}

void Logger::Init(const std::wstring& logPath, bool enabled, bool dumpUnknownHashes) {
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (g_logFile != INVALID_HANDLE_VALUE) {
        CloseHandle(g_logFile);
        g_logFile = INVALID_HANDLE_VALUE;
    }
    g_seenUnknownHashes.clear();
    logPath_ = logPath;
    enabled_ = enabled;
    dumpUnknownHashes_ = dumpUnknownHashes;

    if (!enabled_ && !dumpUnknownHashes_) {
        return;
    }

    g_logFile = CreateFileW(logPath_.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                            nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
}

void Logger::Shutdown() {
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (g_logFile != INVALID_HANDLE_VALUE) {
        CloseHandle(g_logFile);
        g_logFile = INVALID_HANDLE_VALUE;
    }
    g_seenUnknownHashes.clear();
    enabled_ = false;
    dumpUnknownHashes_ = false;
}

void Logger::Info(const std::string& message) {
    if (!enabled_) return;
    Write("INFO", message);
}

void Logger::Warn(const std::string& message) {
    if (!enabled_) return;
    Write("WARN", message);
}

void Logger::Error(const std::string& message) {
    if (!enabled_) return;
    Write("ERROR", message);
}

void Logger::LogUnknownHash(const std::string& category, uint64_t hash, const std::string& context) {
    if (!dumpUnknownHashes_ || hash == 0) return;

    char keyBuf[96];
    std::snprintf(keyBuf, sizeof(keyBuf), "%s:0x%016llX", category.c_str(),
                  static_cast<unsigned long long>(hash));

    std::lock_guard<std::mutex> lock(g_logMutex);
    if (!g_seenUnknownHashes.insert(keyBuf).second) {
        return;
    }

    if (g_logFile == INVALID_HANDLE_VALUE) {
        return;
    }

    SYSTEMTIME st{};
    GetLocalTime(&st);

    char line[512];
    int len = 0;
    if (context.empty()) {
        len = std::snprintf(line, sizeof(line),
                            "[%04u-%02u-%02u %02u:%02u:%02u] [HASH] %s = 0x%016llX (low32: 0x%08X)\r\n",
                            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
                            category.c_str(),
                            static_cast<unsigned long long>(hash),
                            static_cast<uint32_t>(hash & 0xFFFFFFFFull));
    } else {
        len = std::snprintf(line, sizeof(line),
                            "[%04u-%02u-%02u %02u:%02u:%02u] [HASH] %s = 0x%016llX (low32: 0x%08X) [%s]\r\n",
                            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
                            category.c_str(),
                            static_cast<unsigned long long>(hash),
                            static_cast<uint32_t>(hash & 0xFFFFFFFFull),
                            context.c_str());
    }
    if (len > 0) {
        DWORD written = 0;
        WriteFile(g_logFile, line, static_cast<DWORD>(len), &written, nullptr);
    }
}

void Logger::Write(const char* level, const std::string& message) {
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (g_logFile == INVALID_HANDLE_VALUE) {
        return;
    }

    SYSTEMTIME st{};
    GetLocalTime(&st);

    char prefix[64];
    int prefixLen = std::snprintf(prefix, sizeof(prefix), "[%04u-%02u-%02u %02u:%02u:%02u] [%s] ",
                                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, level);
    std::string out;
    if (prefixLen > 0) {
        out.append(prefix, static_cast<size_t>(prefixLen));
    }
    out.append(message);
    out.append("\r\n");

    DWORD written = 0;
    WriteFile(g_logFile, out.data(), static_cast<DWORD>(out.size()), &written, nullptr);
}

}  // namespace vicerpc
