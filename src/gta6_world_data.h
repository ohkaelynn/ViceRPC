#pragma once

#include <cstdint>

namespace vicerpc {

struct WorldVehicleEntry {
    uint32_t hash32;
    const char* displayName;
    const char* make;
};

// Resolves a GTA VI world coordinate (x, y) to a Leonida neighborhood/district name
// using MIT-licensed traffic zone polygons and area centroids from gta6-hash-database.
// Returns nullptr if outside all known areas.
const char* LookupZoneNameByCoords(float x, float y);

// Binary-searches the 324-entry GTA VI vehicle table by 32-bit joaat model hash.
// Returns nullptr if not found.
const WorldVehicleEntry* LookupWorldVehicleByHash32(uint32_t hash32);

}  // namespace vicerpc