#pragma once

#include "game_state.h"

#include <cstdint>
#include <string>

namespace vicerpc {

struct ZoneInfo {
    const char* name = nullptr;
    const char* assetKey = nullptr;
};

struct VehicleInfo {
    const char* name = nullptr;
    const char* manufacturer = nullptr;
    const char* className = nullptr;
    VehicleKind kind = VehicleKind::None;
};

// Jenkins one-at-a-time lowercase hash (matches RAGE / ViceHook joaat).
uint32_t Joaat(const char* str);

// Maps ped 64-bit model key or character hash to Jason / Lucia / Unknown.
Protagonist LookupProtagonist(uint64_t pedModelKey, uint32_t characterHash);

// Maps internal zone code (e.g. "VBEACH") to friendly name + Discord asset key.
ZoneInfo LookupZoneByCode(const std::string& zoneCode);

// Maps 32-bit weather hash to friendly display name (nullptr if unknown).
const char* LookupWeather(uint32_t weatherHash);

// Maps 64-bit vehicle model key to friendly name / class / kind (name == nullptr if unknown).
VehicleInfo LookupVehicle(uint64_t vehicleModelKey);

// Maps 32-bit weapon hash to friendly weapon name (nullptr if unknown).
const char* LookupWeapon(uint32_t weaponHash);

// Maps 32-bit street hash to friendly street name (nullptr if unknown).
const char* LookupStreet(uint32_t streetHash);

// Returns true if the weapon hash represents unarmed / fists.
bool IsUnarmedWeaponHash(uint32_t weaponHash);

}  // namespace vicerpc
