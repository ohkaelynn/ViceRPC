# ViceRPC — TODO & Roadmap

Planned features and improvements as ViceHook's GTA VI NativeDB and community hash tables mature.

---

## High Priority

- [x] **64-Bit Vehicle Model Detection (Display Names)**
  - Generated 64-bit model-key table (`src/gta6_vehicle_data.cpp`, low 64 bits of `MurmurHash3_x64_128` seed `0`) from pinned `NotHGM/gta6-hash-database` `vehicles.tsv` via `tools/generate_vehicle_table.py`, wired into exact 64-bit `LookupVehicle` while preserving live boat/train checks.
- [ ] **Vehicle Classification & Trait Fallbacks**
  - Expand vehicle kind classification (`Car`, `Bike`, `Boat`, `Helicopter`, `Plane`, `Train`) beyond the existing boat/train native checks.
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
- [ ] **Reliable Weather Detection (Optional)**
  - `GET_NEXT_WEATHER_TYPE_HASH_NAME` / `GET_PREV_WEATHER_TYPE_HASH_NAME` return noisy/rapidly changing values in-game, so live weather polling is currently disabled (in-game clock remains active). Revisit only if a reliable GTA VI weather native is verified.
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
