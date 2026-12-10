#pragma once

#include <cstdint>
#include <string>

namespace vicerpc {

class Logger {
public:
    static Logger& Instance();

    void Init(const std::wstring& logPath, bool enabled, bool dumpUnknownHashes);
    void Shutdown();

    void Info(const std::string& message);
    void Warn(const std::string& message);
    void Error(const std::string& message);

    // Logs an unmapped hash once per (category, hash) pair when DumpUnknownHashes=true.
    void LogUnknownHash(const std::string& category, uint64_t hash, const std::string& context = {});

    bool IsEnabled() const { return enabled_; }
    bool ShouldDumpUnknownHashes() const { return dumpUnknownHashes_; }

private:
    Logger() = default;
    void Write(const char* level, const std::string& message);

    bool enabled_ = false;
    bool dumpUnknownHashes_ = false;
    std::wstring logPath_;
};

}  // namespace vicerpc
