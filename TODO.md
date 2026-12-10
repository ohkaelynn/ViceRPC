# ViceRPC — TODO & Roadmap

Planned features and improvements as ViceHook's GTA VI NativeDB and community hash tables mature.

---

## High Priority

- [ ] **64-Bit Vehicle Model Detection**
  - `ENTITY::GET_ENTITY_MODEL(veh)` returns 64-bit model keys in GTA VI (e.g. `0x72FF33CB56CBAFCB`), while current community vehicle tables (`vehicles.tsv`) index 32-bit joaat hashes.
  - Build a 64-bit model key → display name / class / vehicle kind (car, bike, boat, heli, plane) mapping as keys are captured via `DumpUnknownHashes=true` or community dumps.
  - Add verified vehicle trait fallbacks (`IS_VEHICLE_SIREN_ON`, `IS_VEHICLE_A_CONVERTIBLE`, `IS_VEHICLE_STOLEN`) for unmapped vehicles.
- [ ] **Mission & Mission Name Detection**
  - Hook up `MISC::GET_MISSION_FLAG()` once verified/exposed in ViceHook's `natives.h` (the `On a Mission` priority tier is already implemented in `src/presence_formatter.cpp`).
  - Detect active story/side mission names (via mission script thread hashes or future GTA VI natives) to display the actual mission title instead of generic `"On a Mission"`.
- [ ] **Street Name Resolution**
  - Map 32-bit street hashes returned by `PATHFIND::GET_STREET_NAME_AT_COORD` (or hook `GET_STREET_NAME_FROM_HASH_KEY` / text label lookup once discovered in ViceHook).

---

## Medium Priority

- [ ] **Indoors / Interior Detection**
  - Use `INTERIOR::GET_INTERIOR_FROM_ENTITY(ped)` to show interior context (e.g. `"Indoors in Washington Beach"`) and map notable interior name hashes (`GET_INTERIOR_LOCATION_AND_NAMEHASH`).
- [ ] **Expand Weather Hash Table**
  - Map remaining GTA VI weather hashes (e.g. `0x5C46EF51`) alongside the current live physics fallback (`GET_RAIN_LEVEL` / `GET_WIND_SPEED` + clock).
- [ ] **Reliable Pause Menu Detection**
  - Wire up `HUD::IS_PAUSE_MENU_ACTIVE()` once exposed in ViceHook (replacing the timer-delta heuristic).
- [ ] **Zone Polygon & Landmark Refinements**
  - Refine any overlapping or broad district polygons in `src/gta6_world_data.cpp` as more of Leonida is explored in-game.

---

## Nice to Have

- [ ] **External `hashes.ini` / `zones.ini` Override**
  - Allow users to drop custom vehicle/street/weapon hash names next to `ViceRPC.asi` in `/mods/` without recompiling.
- [ ] **Optional In-Game Toggle Hotkey**
  - Configurable hotkey via ViceHook's `keyboardHandlerRegister` to pause/resume Discord Rich Presence mid-session.
- [ ] **Weapon Hash Coverage**
  - Populate GTA VI weapon hashes in `src/lookup_tables.cpp` for users who enable `ShowWeapon=true`.
