#pragma once

namespace vicerpc {

// Resolves a GTA VI world coordinate (x, y) to a Leonida neighborhood/district name
// using MIT-licensed traffic zone polygons and area centroids from gta6-hash-database.
// Returns nullptr if outside all known areas.
const char* LookupZoneNameByCoords(float x, float y);

}  // namespace vicerpc
