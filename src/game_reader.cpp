#include "game_reader.h"
#include "gta6_world_data.h"
#include "logger.h"
#include "lookup_tables.h"

#include "main.h"
#include "natives.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace vicerpc {

namespace {

// Verified 64-bit native IDs from ViceHook sdk/inc/natives.h
constexpr uint64_t kNativeGetEntityModel         = 0x6DEF2C9A2589560Cull;
constexpr uint64_t kNativeGetPlayerCharHash      = 0x6BB683FC651CCE47ull;
constexpr uint64_t kNativeGetPlayerWantedLevel   = 0xF6740262543ACD06ull;
constexpr uint64_t kNativeIsPlayerDead           = 0x98670C68D163C034ull;
constexpr uint64_t kNativeGetStreetNameAtCoord   = 0x4B3E1B3FD14BEF8Dull;
constexpr uint64_t kNativeGetCurrentPedWeapon    = 0x465FE2ABC5781BB4ull;
constexpr uint64_t kNativeGetClockHours          = 0x3D4E6E6637D30DF7ull;
constexpr uint64_t kNativeGetClockMinutes        = 0x47DC2440B1E9DDCEull;
constexpr uint64_t kNativeGetPrevWeatherHash     = 0x4358CD16B414BD51ull;
constexpr uint64_t kNativeGetNextWeatherHash     = 0x09D5557CAEFDE2C9ull;
constexpr uint64_t kNativeGetRainLevel           = 0x3ECFDDB46CE4A0B3ull;
constexpr uint64_t kNativeGetWindSpeed           = 0xFBEEAF5B004818B1ull;
constexpr uint64_t kNativeIsThisModelABoat       = 0xA48BC4EA86630383ull;
constexpr uint64_t kNativeIsThisModelATrain      = 0x3E120E8B03F73707ull;
constexpr uint64_t kNativeGetGameTimer           = 0x582C0998B0981713ull;
constexpr uint64_t kNativeGetSystemTime          = 0xE81CA5834180DDABull;

// Read full 64-bit model key from ENTITY::GET_ENTITY_MODEL (GTA VI uses 64-bit model keys).
uint64_t GetEntityModelKey64(Entity ent) {
    if (!ent.valid() || !nativeExists(kNativeGetEntityModel)) {
        return 0;
    }
    return vh::invoke<uint64_t>(kNativeGetEntityModel, ent);
}

std::string ClassifyWeaponByNatives(Hash weaponHash) {
    if (weaponHash == 0) return {};
    if (WEAPON::IS_WEAPON_MELEE_WEAPON(weaponHash)) return "Melee Weapon";
    if (WEAPON::IS_WEAPON_PISTOL(weaponHash))       return "Pistol";
    if (WEAPON::IS_WEAPON_REVOLVER(weaponHash))     return "Revolver";
    if (WEAPON::IS_WEAPON_SHOTGUN(weaponHash))      return "Shotgun";
    if (WEAPON::IS_WEAPON_RIFLE(weaponHash))        return "Rifle";
    if (WEAPON::IS_WEAPON_REPEATER(weaponHash))     return "Repeater";
    if (WEAPON::IS_WEAPON_A_GUN(weaponHash))        return "Firearm";
    return {};
}

}  // namespace

GameState GameReader::Poll() {
    GameState gs;

    Ped ped = PLAYER::PLAYER_PED_ID();
    if (!ped.valid()) {
        return gs;
    }

    gs.valid = true;
    int playerIdx = PLAYER::GET_PLAYER_INDEX();

    // --- Pause detection via game timer vs system time ---
    if (nativeExists(kNativeGetGameTimer) && nativeExists(kNativeGetSystemTime)) {
        int gameTimer = MISC::GET_GAME_TIMER();
        int sysTime = MISC::GET_SYSTEM_TIME();
        if (lastGameTimer_ >= 0 && lastSystemTime_ >= 0) {
            int sysDelta = sysTime - lastSystemTime_;
            int gameDelta = gameTimer - lastGameTimer_;
            if (sysDelta >= 250 && gameDelta == 0) {
                ++pausedTickStreak_;
            } else {
                pausedTickStreak_ = 0;
            }
        }
        lastGameTimer_ = gameTimer;
        lastSystemTime_ = sysTime;
        gs.isPaused = (pausedTickStreak_ >= 2);
    }

    // --- Dead ---
    gs.isDead = (ENTITY::IS_ENTITY_DEAD(ped) != FALSE) ||
                (PED::IS_PED_DEAD_OR_DYING(ped, TRUE) != FALSE) ||
                (nativeExists(kNativeIsPlayerDead) && PLAYER::IS_PLAYER_DEAD(playerIdx) != FALSE);

    // --- Wanted Level (verified-medium, takes player Ped Entity in GTA VI) ---
    if (nativeExists(kNativeGetPlayerWantedLevel)) {
        int wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(ped);
        gs.wantedLevel = std::max(0, std::min(5, wanted));
        if (gs.wantedLevel != lastWantedLevel_) {
            Logger::Instance().Info("Wanted level changed: " + std::to_string(lastWantedLevel_) +
                                    " -> " + std::to_string(gs.wantedLevel));
            lastWantedLevel_ = gs.wantedLevel;
        }
    }

    // --- Coordinates, Zone & Street ---
    Vector3 coords = ENTITY::GET_ENTITY_COORDS(ped, FALSE);
    gs.posX = coords.x;
    gs.posY = coords.y;
    gs.posZ = coords.z;

    if (const char* zone = LookupZoneNameByCoords(coords.x, coords.y)) {
        gs.zoneName = zone;
    }

    if (nativeExists(kNativeGetStreetNameAtCoord)) {
        Any streetCell = 0;
        Any crossingCell = 0;
        PATHFIND::GET_STREET_NAME_AT_COORD(
            coords,
            reinterpret_cast<Any>(&streetCell),
            reinterpret_cast<Any>(&crossingCell));
        Hash streetHash = static_cast<Hash>(streetCell & 0xFFFFFFFFull);
        if (streetHash != 0) {
            const char* mappedStreet = LookupStreet(streetHash);
            if (mappedStreet) {
                gs.streetName = mappedStreet;
            } else {
                Logger::Instance().LogUnknownHash("street", streetCell);
            }
        }
    }

    // --- Protagonist ---
    gs.pedModelKey = GetEntityModelKey64(ped);
    if (nativeExists(kNativeGetPlayerCharHash)) {
        gs.characterHash = static_cast<uint32_t>(PLAYER::VI_GET_PLAYER_CHARACTER_HASH(playerIdx));
    }
    gs.protagonist = LookupProtagonist(gs.pedModelKey, gs.characterHash);
    if (gs.protagonist == Protagonist::Unknown) {
        if (gs.pedModelKey != 0) {
            Logger::Instance().LogUnknownHash("ped_model", gs.pedModelKey);
        }
        if (gs.characterHash != 0) {
            Logger::Instance().LogUnknownHash("char_hash", gs.characterHash);
        }
    }

    // --- Vehicle vs On-Foot ---
    Vehicle veh = PED::GET_VEHICLE_PED_IS_USING(ped, FALSE);
    if (veh.valid() || PED::IS_PED_IN_ANY_VEHICLE(ped, FALSE, FALSE, FALSE) != FALSE) {
        gs.inVehicle = true;
        if (veh.valid()) {
            gs.speedMetersPerSec = std::max(0.0f, ENTITY::GET_ENTITY_SPEED(veh));
            gs.vehicleModelKey = GetEntityModelKey64(veh);

            VehicleInfo info = LookupVehicle(gs.vehicleModelKey);
            if (info.name) {
                gs.vehicleName = info.name;
                if (info.className) gs.vehicleClass = info.className;
                gs.vehicleKind = info.kind;
            } else {
                if (gs.vehicleModelKey != 0) {
                    Logger::Instance().LogUnknownHash("vehicle_model", gs.vehicleModelKey);
                }
                if (gs.vehicleModelKey != 0 && nativeExists(kNativeIsThisModelABoat) &&
                    vh::invoke<BOOL>(kNativeIsThisModelABoat, gs.vehicleModelKey) != FALSE) {
                    gs.vehicleKind = VehicleKind::Boat;
                } else if (gs.vehicleModelKey != 0 && nativeExists(kNativeIsThisModelATrain) &&
                           vh::invoke<BOOL>(kNativeIsThisModelATrain, gs.vehicleModelKey) != FALSE) {
                    gs.vehicleKind = VehicleKind::Train;
                } else {
                    gs.vehicleKind = VehicleKind::Car;
                }
            }
        }
    } else {
        gs.inVehicle = false;
        if (PED::IS_PED_IN_PARACHUTE_FREE_FALL(ped) != FALSE) {
            gs.onFootActivity = OnFootActivity::Parachuting;
        } else if (PED::IS_PED_SWIMMING_UNDER_WATER(ped) != FALSE) {
            gs.onFootActivity = OnFootActivity::Diving;
        } else if (PED::IS_PED_SWIMMING(ped) != FALSE) {
            gs.onFootActivity = OnFootActivity::Swimming;
        } else if (PED::IS_PED_FALLING(ped) != FALSE) {
            gs.onFootActivity = OnFootActivity::Falling;
        } else if (TASK::IS_PED_SPRINTING(ped) != FALSE) {
            gs.onFootActivity = OnFootActivity::Sprinting;
        } else if (TASK::IS_PED_RUNNING(ped) != FALSE) {
            gs.onFootActivity = OnFootActivity::Running;
        } else if (TASK::IS_PED_WALKING(ped) != FALSE) {
            gs.onFootActivity = OnFootActivity::Walking;
        } else {
            gs.onFootActivity = OnFootActivity::Exploring;
        }
    }

    // --- Health ---
    int health = ENTITY::GET_ENTITY_HEALTH(ped);
    int maxHealth = ENTITY::GET_ENTITY_MAX_HEALTH(ped, FALSE);
    if (maxHealth > 0) {
        int pct = static_cast<int>(std::lround((static_cast<float>(health) / static_cast<float>(maxHealth)) * 100.0f));
        gs.healthPercent = std::max(0, std::min(100, pct));
    }

    // --- Weapon ---
    if (nativeExists(kNativeGetCurrentPedWeapon)) {
        Any weaponCell = 0;
        BOOL hasWeapon = WEAPON::GET_CURRENT_PED_WEAPON(
            ped, reinterpret_cast<Any>(&weaponCell), 0, TRUE);
        Hash weaponHash = static_cast<Hash>(weaponCell & 0xFFFFFFFFull);
        gs.weaponHash = weaponHash;
        if (!hasWeapon || IsUnarmedWeaponHash(weaponHash)) {
            gs.isUnarmed = true;
            gs.weaponName = "Unarmed";
        } else {
            gs.isUnarmed = false;
            const char* mapped = LookupWeapon(weaponHash);
            if (mapped) {
                gs.weaponName = mapped;
            } else {
                std::string genericClass = ClassifyWeaponByNatives(weaponHash);
                if (!genericClass.empty()) {
                    gs.weaponName = genericClass;
                }
                Logger::Instance().LogUnknownHash("weapon", weaponCell, genericClass);
            }
        }
    }

    // --- Clock & Weather ---
    if (nativeExists(kNativeGetClockHours) && nativeExists(kNativeGetClockMinutes)) {
        gs.hasClock = true;
        gs.clockHours = CLOCK::GET_CLOCK_HOURS();
        gs.clockMinutes = CLOCK::GET_CLOCK_MINUTES();
    }

    Hash weatherHash = 0;
    if (nativeExists(kNativeGetNextWeatherHash)) {
        weatherHash = MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME();
    }
    if (weatherHash == 0 && nativeExists(kNativeGetPrevWeatherHash)) {
        weatherHash = MISC::GET_PREV_WEATHER_TYPE_HASH_NAME();
    }
    gs.weatherHash = weatherHash;
    if (weatherHash != 0) {
        const char* mappedWeather = LookupWeather(weatherHash);
        if (mappedWeather) {
            gs.weatherName = mappedWeather;
        } else {
            Logger::Instance().LogUnknownHash("weather", weatherHash);
            // Live physics-based fallback when weather hash isn't in lookup table yet.
            float rain = nativeExists(kNativeGetRainLevel) ? MISC::GET_RAIN_LEVEL() : 0.0f;
            float wind = nativeExists(kNativeGetWindSpeed) ? MISC::GET_WIND_SPEED() : 0.0f;
            if (rain >= 0.6f) {
                gs.weatherName = "Heavy Rain";
            } else if (rain >= 0.15f) {
                gs.weatherName = "Rainy";
            } else if (rain > 0.01f) {
                gs.weatherName = "Light Rain";
            } else if (wind >= 10.0f) {
                gs.weatherName = "Windy";
            } else if (gs.hasClock && (gs.clockHours >= 20 || gs.clockHours < 6)) {
                gs.weatherName = "Clear Night";
            } else {
                gs.weatherName = "Clear Skies";
            }
        }
    }

    return gs;
}

}  // namespace vicerpc
