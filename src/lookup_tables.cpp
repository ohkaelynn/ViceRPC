#include "lookup_tables.h"
#include "gta6_vehicle_data.h"

#include <algorithm>
#include <cctype>
#include <unordered_map>

namespace vicerpc {

uint32_t Joaat(const char* str) {
    if (!str) return 0;
    uint32_t h = 0;
    for (; *str; ++str) {
        h += static_cast<uint8_t>(std::tolower(static_cast<unsigned char>(*str)));
        h += (h << 10);
        h ^= (h >> 6);
    }
    h += (h << 3);
    h ^= (h >> 11);
    h += (h << 15);
    return h;
}

Protagonist LookupProtagonist(uint64_t pedModelKey, uint32_t characterHash) {
    // 64-bit model keys captured via DumpUnknownHashes=true can be added here directly.
    static const std::unordered_map<uint64_t, Protagonist> kPedModelKeys = {
        // Populate with exact 64-bit GET_ENTITY_MODEL(ped) values once dumped in-game.
    };

    if (pedModelKey != 0) {
        auto it = kPedModelKeys.find(pedModelKey);
        if (it != kPedModelKeys.end()) {
            return it->second;
        }
    }

    // Check 32-bit character / ped hashes (from VI_GET_PLAYER_CHARACTER_HASH or low32 of model key).
    static const std::unordered_map<uint32_t, Protagonist> kCharHashes = {
        {Joaat("jason"), Protagonist::Jason},
        {Joaat("player_jason"), Protagonist::Jason},
        {Joaat("p_jason"), Protagonist::Jason},
        {Joaat("cs_jason"), Protagonist::Jason},
        {Joaat("sp_jason"), Protagonist::Jason},
        {Joaat("lucia"), Protagonist::Lucia},
        {Joaat("player_lucia"), Protagonist::Lucia},
        {Joaat("p_lucia"), Protagonist::Lucia},
        {Joaat("cs_lucia"), Protagonist::Lucia},
        {Joaat("sp_lucia"), Protagonist::Lucia},
    };

    if (characterHash != 0) {
        auto it = kCharHashes.find(characterHash);
        if (it != kCharHashes.end()) {
            return it->second;
        }
    }

    uint32_t low32 = static_cast<uint32_t>(pedModelKey & 0xFFFFFFFFull);
    if (low32 != 0) {
        auto it = kCharHashes.find(low32);
        if (it != kCharHashes.end()) {
            return it->second;
        }
    }

    return Protagonist::Unknown;
}

ZoneInfo LookupZoneByCode(const std::string& zoneCode) {
    if (zoneCode.empty()) return {};

    std::string upper = zoneCode;
    std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });

    static const std::unordered_map<std::string, ZoneInfo> kZones = {
        {"VBEACH",    {"Vice Beach", "zone_vice_beach"}},
        {"VCITY",     {"Vice City", "zone_vice_city"}},
        {"VICECITY",  {"Vice City", "zone_vice_city"}},
        {"LKEYS",     {"Leonida Keys", "zone_leonida_keys"}},
        {"KEYS",      {"Leonida Keys", "zone_leonida_keys"}},
        {"GRASSRIV",  {"Grassrivers", "zone_grassrivers"}},
        {"PGELLHORN", {"Port Gellhorn", "zone_port_gellhorn"}},
        {"AMBROSIA",  {"Ambrosia", "zone_ambrosia"}},
        {"MKALAGA",   {"Mount Kalaga", "zone_mount_kalaga"}},
        {"KALAGA",    {"Mount Kalaga", "zone_mount_kalaga"}},
    };

    auto it = kZones.find(upper);
    if (it != kZones.end()) {
        return it->second;
    }
    return {};
}

const char* LookupWeather(uint32_t weatherHash) {
    if (weatherHash == 0) return nullptr;

    static const std::unordered_map<uint32_t, const char*> kWeatherMap = {
        // Exact GTA VI weather types verified from ViceHook (menu/menu.cpp)
        {Joaat("sunny"),                   "Sunny"},
        {Joaat("am_clear"),                "Clear"},
        {Joaat("highpressure"),            "High Pressure"},
        {Joaat("am_mixed"),                "Partly Cloudy"},
        {Joaat("fog"),                     "Foggy"},
        {Joaat("am_fog"),                  "Heavy Fog"},
        {Joaat("am_heavyrain"),            "Heavy Rain"},
        {Joaat("am_thunder_storm"),        "Thunderstorm"},
        {Joaat("am_thunder_lightning_au"), "Lightning Storm"},
        {Joaat("am_tropical_storm"),       "Tropical Storm"},
        {Joaat("hurricane"),               "Hurricane"},

        // Common RAGE weather fallbacks
        {Joaat("clear"),                   "Clear"},
        {Joaat("extrasunny"),              "Extra Sunny"},
        {Joaat("clouds"),                  "Cloudy"},
        {Joaat("overcast"),                "Overcast"},
        {Joaat("rain"),                    "Rain"},
        {Joaat("clearing"),                "Clearing"},
        {Joaat("thunder"),                 "Thunderstorm"},
        {Joaat("smog"),                    "Hazy"},
        {Joaat("foggy"),                   "Foggy"},
        {Joaat("neutral"),                 "Mild"},
        {Joaat("misty"),                   "Misty"},
        {Joaat("drizzle"),                 "Drizzle"},
    };

    auto it = kWeatherMap.find(weatherHash);
    if (it != kWeatherMap.end()) {
        return it->second;
    }
    return nullptr;
}

VehicleInfo LookupVehicle(uint64_t vehicleModelKey) {
    if (vehicleModelKey == 0) return {};

    // Optional manual overrides for exact 64-bit GET_ENTITY_MODEL(veh) keys.
    static const std::unordered_map<uint64_t, VehicleInfo> kVehicles = {
    };

    auto it = kVehicles.find(vehicleModelKey);
    if (it != kVehicles.end()) {
        return it->second;
    }

    // Exact 64-bit lookup against the generated gta6-hash-database vehicle table.
    if (const VehicleDataEntry* entry = LookupVehicleDataByModelKey(vehicleModelKey)) {
        VehicleInfo info;
        info.name = (entry->displayName && entry->displayName[0] != '\0')
                        ? entry->displayName
                        : nullptr;
        info.manufacturer = (entry->manufacturer && entry->manufacturer[0] != '\0')
                                ? entry->manufacturer
                                : nullptr;
        info.className = nullptr;
        info.kind = VehicleKind::None;
        return info;
    }
    return {};
}

bool IsUnarmedWeaponHash(uint32_t weaponHash) {
    static const uint32_t kUnarmed = Joaat("WEAPON_UNARMED");
    return weaponHash == 0 || weaponHash == kUnarmed;
}

const char* LookupWeapon(uint32_t weaponHash) {
    if (IsUnarmedWeaponHash(weaponHash)) {
        return "Unarmed";
    }

    static const std::unordered_map<uint32_t, const char*> kWeapons = {
        {Joaat("WEAPON_PISTOL"),         "Pistol"},
        {Joaat("WEAPON_COMBATPISTOL"),   "Combat Pistol"},
        {Joaat("WEAPON_MICROSMG"),       "Micro SMG"},
        {Joaat("WEAPON_SMG"),            "SMG"},
        {Joaat("WEAPON_ASSAULTRIFLE"),   "Assault Rifle"},
        {Joaat("WEAPON_CARBINERIFLE"),   "Carbine Rifle"},
        {Joaat("WEAPON_PUMPSHOTGUN"),    "Pump Shotgun"},
        {Joaat("WEAPON_SNIPERRIFLE"),    "Sniper Rifle"},
        {Joaat("WEAPON_KNIFE"),          "Knife"},
        {Joaat("WEAPON_BAT"),            "Baseball Bat"},
        {Joaat("WEAPON_CROWBAR"),        "Crowbar"},
        {Joaat("WEAPON_GRENADE"),        "Grenade"},
        {Joaat("WEAPON_MOLOTOV"),        "Molotov"},
        {Joaat("WEAPON_RPG"),            "RPG"},
    };

    auto it = kWeapons.find(weaponHash);
    if (it != kWeapons.end()) {
        return it->second;
    }
    return nullptr;
}

const char* LookupStreet(uint32_t streetHash) {
    if (streetHash == 0) return nullptr;

    // Populate with street hashes captured via DumpUnknownHashes=true.
    static const std::unordered_map<uint32_t, const char*> kStreets = {
    };

    auto it = kStreets.find(streetHash);
    if (it != kStreets.end()) {
        return it->second;
    }
    return nullptr;
}

}  // namespace vicerpc
