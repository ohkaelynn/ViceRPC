#pragma once

#include <string>
#include <vector>

namespace vicerpc {

enum class SpeedUnit {
    MPH,
    KPH
};

enum class TimeFormat {
    Hour12,
    Hour24
};

struct Config {
    // [Discord]
    std::string clientId;
    int updateIntervalSec = 15;
    int minStateChangeSec = 5;
    bool showElapsedTimer = true;

    // [Formatting]
    SpeedUnit speedUnit = SpeedUnit::MPH;
    TimeFormat timeFormat = TimeFormat::Hour12;

    // [Features]
    bool showLocation = true;
    bool showCharacter = true;
    bool showVehicle = true;
    bool showWanted = true;
    bool showActivity = true;
    bool showWeapon = false;
    bool showTimeWeather = true;
    bool showPaused = false;

    // [Rotation] (legacy/optional — unified live layout is default)
    bool rotationEnabled = false;
    std::vector<std::string> slides = {"vehicle", "activity", "weather"};

    // [Assets]
    std::string defaultLargeImage = "gtavi_logo";
    std::string jasonIcon = "char_jason";
    std::string luciaIcon = "char_lucia";
    std::string unknownCharIcon;
    std::string pausedIcon;
    std::string wastedIcon;
    std::string bustedIcon;

    // [Debug]
    bool enableLog = false;
    bool dumpUnknownHashes = false;

    bool hasValidClientId() const;
};

// Returns the directory containing the given module (with no trailing slash).
std::wstring GetModuleDirectory(void* hModule);

// Loads ViceRPC.ini from `iniPath`. If it does not exist, writes a default
// template to `iniPath` and returns default Config (with `wasGenerated = true`).
Config LoadOrCreateConfig(const std::wstring& iniPath, bool* wasGenerated = nullptr);

// Default ViceRPC.ini file contents.
const char* GetDefaultIniContent();

}  // namespace vicerpc
