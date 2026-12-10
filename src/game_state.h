#pragma once

#include <cstdint>
#include <string>

namespace vicerpc {

enum class Protagonist {
    Unknown,
    Jason,
    Lucia
};

enum class VehicleKind {
    None,
    Car,
    Boat,
    Helicopter,
    Plane,
    Bike,
    Train
};

enum class OnFootActivity {
    Exploring,
    Walking,
    Running,
    Sprinting,
    Swimming,
    Diving,
    Falling,
    Parachuting
};

struct GameState {
    bool valid = false;
    bool isOnline = false;

    // High-priority states
    bool isDead = false;
    bool isBusted = false;
    bool inMission = false;
    bool isPaused = false;
    int wantedLevel = 0;

    // World position & location
    float posX = 0.0f;
    float posY = 0.0f;
    float posZ = 0.0f;
    std::string zoneName;       // Friendly name (e.g. "Vice Beach", fallback "Leonida")
    std::string zoneAssetKey;   // Discord large_image key (empty -> DefaultLargeImage)
    std::string streetName;     // Friendly street name (empty if unmapped)

    // Protagonist
    Protagonist protagonist = Protagonist::Unknown;
    uint64_t pedModelKey = 0;
    uint32_t characterHash = 0;

    // Vehicle
    bool inVehicle = false;
    uint64_t vehicleModelKey = 0;
    std::string vehicleName;    // Friendly vehicle name (empty if unmapped)
    std::string vehicleClass;   // Friendly class (empty if unmapped)
    VehicleKind vehicleKind = VehicleKind::None;
    float speedMetersPerSec = 0.0f;

    // On-foot activity
    OnFootActivity onFootActivity = OnFootActivity::Exploring;

    // Weapon & vitals
    uint32_t weaponHash = 0;
    std::string weaponName;     // Friendly weapon name or class (empty if unmapped)
    bool isUnarmed = true;
    int healthPercent = 100;
    int armorPercent = -1;      // -1 when unavailable

    // Time & weather
    bool hasClock = false;
    int clockHours = 0;
    int clockMinutes = 0;
    uint32_t weatherHash = 0;
    std::string weatherName;    // Friendly weather name (empty if unmapped)
};

}  // namespace vicerpc
