#include "config.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace vicerpc {

namespace {

constexpr const char* kDefaultIniContent =
R"([Discord]
; Create an application at https://discord.com/developers/applications
ClientId=YOUR_DISCORD_CLIENT_ID_HERE
UpdateIntervalSec=30
MinStateChangeSec=5
ShowElapsedTimer=true

[Formatting]
; MPH or KPH
SpeedUnit=MPH
; 12h or 24h
TimeFormat=12h

[Features]
ShowLocation=true
ShowCharacter=true
ShowVehicle=true
ShowWanted=true
ShowActivity=true
ShowWeapon=false
ShowTimeWeather=true
ShowPaused=false

[Rotation]
Enabled=true
; Comma-separated order of Free Roam slides: vehicle,activity,weather (optional: location,weapon)
Slides=vehicle,activity,weather

[Assets]
; Override Discord Developer Portal asset keys (or use direct https:// image URLs)
DefaultLargeImage=gtavi_logo
JasonIcon=char_jason
LuciaIcon=char_lucia
; Optional overrides (leave blank for clean text-only badges)
UnknownCharIcon=
PausedIcon=
WastedIcon=
BustedIcon=

[Debug]
; Writes ViceRPC.log next to ViceRPC.asi
EnableLog=false
; Logs raw 64-bit model/zone/weather/weapon hashes when unmapped so you can add them to lookup tables
DumpUnknownHashes=false
)";

std::string Trim(std::string s) {
    auto notSpace = [](unsigned char ch) { return !std::isspace(ch); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
    return s;
}

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return s;
}

bool ParseBool(const std::string& val, bool fallback) {
    std::string lower = ToLower(Trim(val));
    if (lower == "true" || lower == "1" || lower == "yes" || lower == "on") return true;
    if (lower == "false" || lower == "0" || lower == "no" || lower == "off") return false;
    return fallback;
}

int ParseInt(const std::string& val, int fallback, int minVal, int maxVal) {
    try {
        int parsed = std::stoi(Trim(val));
        if (parsed < minVal) return minVal;
        if (parsed > maxVal) return maxVal;
        return parsed;
    } catch (...) {
        return fallback;
    }
}

std::vector<std::string> ParseCsv(const std::string& val) {
    std::vector<std::string> out;
    std::stringstream ss(val);
    std::string item;
    while (std::getline(ss, item, ',')) {
        std::string cleaned = ToLower(Trim(item));
        if (!cleaned.empty()) {
            out.push_back(cleaned);
        }
    }
    return out;
}

bool FileExists(const std::wstring& path) {
    DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

void WriteDefaultIni(const std::wstring& path) {
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                               CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        return;
    }
    const std::string content(kDefaultIniContent);
    DWORD written = 0;
    WriteFile(hFile, content.data(), static_cast<DWORD>(content.size()), &written, nullptr);
    CloseHandle(hFile);
}

std::string ReadAllText(const std::wstring& path) {
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        return {};
    }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(hFile, &size) || size.QuadPart <= 0 || size.QuadPart > 1024 * 1024) {
        CloseHandle(hFile);
        return {};
    }
    std::string buf(static_cast<size_t>(size.QuadPart), '\0');
    DWORD read = 0;
    if (!ReadFile(hFile, buf.data(), static_cast<DWORD>(buf.size()), &read, nullptr)) {
        CloseHandle(hFile);
        return {};
    }
    CloseHandle(hFile);
    buf.resize(read);
    // Strip UTF-8 BOM if present.
    if (buf.size() >= 3 &&
        static_cast<unsigned char>(buf[0]) == 0xEF &&
        static_cast<unsigned char>(buf[1]) == 0xBB &&
        static_cast<unsigned char>(buf[2]) == 0xBF) {
        buf.erase(0, 3);
    }
    return buf;
}

}  // namespace

const char* GetDefaultIniContent() {
    return kDefaultIniContent;
}

bool Config::hasValidClientId() const {
    if (clientId.empty()) return false;
    if (clientId == "YOUR_DISCORD_CLIENT_ID_HERE") return false;
    // Discord snowflake IDs are numeric strings (typically 17-20 digits).
    for (unsigned char c : clientId) {
        if (!std::isdigit(c)) return false;
    }
    return clientId.size() >= 15;
}

std::wstring GetModuleDirectory(void* hModule) {
    auto dirOf = [](HMODULE mod) -> std::wstring {
        wchar_t buf[MAX_PATH] = {};
        DWORD len = GetModuleFileNameW(mod, buf, MAX_PATH);
        if (len == 0 || len >= MAX_PATH) return {};
        std::wstring path(buf, len);
        size_t slash = path.find_last_of(L"\\/");
        return (slash == std::wstring::npos) ? std::wstring() : path.substr(0, slash);
    };

    std::wstring dir = dirOf(static_cast<HMODULE>(hModule));
    // If ViceHook shadow-copied the .asi to %TEMP%\ViceHook\ and its GetModuleFileNameW hook
    // was inactive, fall back to ViceHook.dll's own directory (the real mods/ folder).
    if (dir.empty() || dir.find(L"\\ViceHook\\") != std::wstring::npos) {
        HMODULE vh = GetModuleHandleW(L"ViceHook.dll");
        if (vh) {
            std::wstring vhDir = dirOf(vh);
            if (!vhDir.empty()) return vhDir;
        }
    }
    return dir.empty() ? L"." : dir;
}

Config LoadOrCreateConfig(const std::wstring& iniPath, bool* wasGenerated) {
    Config cfg;
    if (wasGenerated) *wasGenerated = false;

    if (!FileExists(iniPath)) {
        WriteDefaultIni(iniPath);
        if (wasGenerated) *wasGenerated = true;
        return cfg;
    }

    std::string text = ReadAllText(iniPath);
    if (text.empty()) {
        return cfg;
    }

    std::istringstream iss(text);
    std::string line;
    std::string section;

    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        std::string trimmed = Trim(line);
        if (trimmed.empty() || trimmed[0] == ';' || trimmed[0] == '#') {
            continue;
        }
        if (trimmed.front() == '[' && trimmed.back() == ']') {
            section = ToLower(Trim(trimmed.substr(1, trimmed.size() - 2)));
            continue;
        }
        size_t eq = trimmed.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        std::string key = ToLower(Trim(trimmed.substr(0, eq)));
        std::string val = Trim(trimmed.substr(eq + 1));

        // Strip inline comments preceded by whitespace.
        size_t commentPos = val.find(" ;");
        if (commentPos != std::string::npos) {
            val = Trim(val.substr(0, commentPos));
        }

        if (section == "discord") {
            if (key == "clientid") cfg.clientId = val;
            else if (key == "updateintervalsec") cfg.updateIntervalSec = ParseInt(val, 30, 5, 300);
            else if (key == "minstatechangesec") cfg.minStateChangeSec = ParseInt(val, 5, 1, 60);
            else if (key == "showelapsedtimer") cfg.showElapsedTimer = ParseBool(val, true);
        } else if (section == "formatting") {
            if (key == "speedunit") {
                std::string u = ToLower(val);
                cfg.speedUnit = (u == "kph" || u == "kmh" || u == "km/h") ? SpeedUnit::KPH : SpeedUnit::MPH;
            } else if (key == "timeformat") {
                std::string t = ToLower(val);
                cfg.timeFormat = (t == "24h" || t == "24") ? TimeFormat::Hour24 : TimeFormat::Hour12;
            }
        } else if (section == "features") {
            if (key == "showlocation") cfg.showLocation = ParseBool(val, true);
            else if (key == "showcharacter") cfg.showCharacter = ParseBool(val, true);
            else if (key == "showvehicle") cfg.showVehicle = ParseBool(val, true);
            else if (key == "showwanted") cfg.showWanted = ParseBool(val, true);
            else if (key == "showactivity") cfg.showActivity = ParseBool(val, true);
            else if (key == "showweapon") cfg.showWeapon = ParseBool(val, false);
            else if (key == "showtimeweather") cfg.showTimeWeather = ParseBool(val, true);
            else if (key == "showpaused") cfg.showPaused = ParseBool(val, false);
        } else if (section == "rotation") {
            if (key == "enabled") cfg.rotationEnabled = ParseBool(val, true);
            else if (key == "slides") {
                auto parsed = ParseCsv(val);
                if (!parsed.empty()) cfg.slides = std::move(parsed);
            }
        } else if (section == "assets") {
            if (key == "defaultlargeimage" && !val.empty()) cfg.defaultLargeImage = val;
            else if (key == "jasonicon") cfg.jasonIcon = val;
            else if (key == "luciaicon") cfg.luciaIcon = val;
            else if (key == "unknowncharicon") cfg.unknownCharIcon = val;
            else if (key == "pausedicon") cfg.pausedIcon = val;
            else if (key == "wastedicon") cfg.wastedIcon = val;
            else if (key == "bustedicon") cfg.bustedIcon = val;
        } else if (section == "debug") {
            if (key == "enablelog") cfg.enableLog = ParseBool(val, false);
            else if (key == "dumpunknownhashes") cfg.dumpUnknownHashes = ParseBool(val, false);
        }
    }

    return cfg;
}

}  // namespace vicerpc
