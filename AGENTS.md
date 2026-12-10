# AGENTS.md — ViceRPC Contributor & Coding Agent Guide

This file documents the architecture, invariants, SDK quirks, and build/test workflow for `ViceRPC`.

---

## 1. Architecture & Module Boundaries

`ViceRPC` is a zero-dependency C++17 `.asi` plugin for **ViceHook** (GTA VI singleplayer).

```text
src/
├── config.h / .cpp             # INI parser + first-run ViceRPC.ini generator (Win32 only)
├── logger.h / .cpp             # Thread-safe ViceRPC.log + deduplicated unknown-hash dumper
├── game_state.h                # Plain C++ snapshot struct — MUST NOT include ViceHook headers
├── gta6_vehicle_data.h / .cpp  # Generated 64-bit MurmurHash3 vehicle display-name table
├── gta6_world_data.h / .cpp    # Leonida zone polygons & area centroids
├── lookup_tables.h / .cpp      # Joaat + 64-bit/32-bit hash maps (zones, peds, vehicles, weapons, weather, streets)
├── presence_formatter.h / .cpp # Priority engine + Free Roam slide rotator + UTF-8 truncation
├── discord_ipc.h / .cpp        # Built-in Win32 Named Pipe client (\\.\pipe\discord-ipc-0..9) + JSON escaper
├── game_reader.h / .cpp        # ViceHook native adapter -> GameState (ONLY file that includes natives.h)
└── dllmain.cpp                 # DllMain, scriptRegister/Unregister, IPC worker thread lifecycle
tools/
└── generate_vehicle_table.py   # Offline generator for gta6_vehicle_data.h/.cpp from pinned vehicles.tsv
tests/
└── vicerpc_tests.cpp           # Standalone unit tests + --live-ipc Discord preview tool
cmake/
├── ViceHook.def                # Export list used to generate ViceHook.lib without building ViceHook.dll
└── mingw-w64-x86_64.cmake      # Optional Linux -> Windows x64 cross-compile toolchain
```

### Strict Dependency Rule
- **Keep `config`, `logger`, `game_state`, `gta6_vehicle_data`, `gta6_world_data`, `lookup_tables`, `presence_formatter`, and `discord_ipc` 100% free of ViceHook headers.**
- This guarantees `ViceRPC_tests.exe` compiles and runs natively without ViceHook or GTA VI.

---

## 2. Threading & Hot-Reload Invariants

1. **Never block the ViceHook script fiber (`scriptMain`)** with Win32 pipe I/O or file I/O. `scriptMain` only polls GTA VI natives, swaps `g_latestState` under `g_stateMutex`, and calls `WAIT(500)`.
2. **Respect the Windows DLL Loader Lock & Hot-Reload Refcounts**:
   - Do **not** spawn threads inside `DllMain(DLL_PROCESS_ATTACH)` — `StartWorkerIfNeeded()` spawns the worker on the first tick of `scriptMain()`.
   - Use Win32 `CreateThread` (not `std::thread` / `_beginthreadex`) for the IPC worker thread: MSVC's `_beginthreadex` pins the DLL module refcount until thread exit, which prevents ViceHook's `FreeLibrary` hot-reload from ever firing `DLL_PROCESS_DETACH`.
   - In `DllMain(DLL_PROCESS_DETACH)`, do **not** call `WaitForSingleObject` / `join()` on the worker thread (which deadlocks under the loader lock); instead signal `g_running = false` under `g_stateMutex`, wait on `g_doneCv` when `lpvReserved == nullptr`, and let the worker return cleanly.
3. **Never block on pipe reads**:
   - Always check `PeekNamedPipe` before `ReadFile` in `discord_ipc.cpp` so a stalled Discord client cannot deadlock shutdown or hot-reload.
4. **Dormant when unconfigured**:
   - Never hardcode a default `ClientId`. If `ClientId` is empty or placeholder, the IPC worker logs once (when `EnableLog=true`) and exits cleanly.

---

## 3. ViceHook & GTA VI Native Quirks

When editing `src/game_reader.cpp`, verify every native against `third_party/vicehook/sdk/inc/natives.h`:

- **`Entity` / `Ped` / `Vehicle` / `Object` are 16-byte structs** (`struct Entity { uint64_t a, b; bool valid() const; }`), not 32-bit ints. Always check `.valid()`.
- **Model keys are 64-bit** in GTA VI; read full 64-bit keys with `vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, ent)`.
- **`PLAYER::GET_PLAYER_WANTED_LEVEL(Entity ped)`** takes `PLAYER_PED_ID()`, not `PLAYER_ID()`.
- **Always guard optional natives with `nativeExists(id)`** before invoking so different game builds degrade gracefully instead of crashing.
- **Unmapped hashes**: never display raw hex hashes in Discord; use graceful fallbacks/omission and call `Logger::Instance().LogUnknownHash(...)` so users can capture them with `DumpUnknownHashes=true`.

---

## 4. Build, Test & Verification Checklist

```powershell
# Configure & build (MSVC x64, static CRT /MT, /W4, /PDBALTPATH:%_PDB%)
cmake -B build -A x64
cmake --build build --config Release

# Run standalone unit tests (must pass with 0 failures)
.\build\Release\ViceRPC_tests.exe
```

> **Note for sandboxed/CLI builds using NMake**: If `cl.exe` hits `C1902` (`mspdbsrv.exe` blocked), configure with `-G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_DEFAULT_CMP0141=NEW -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded`.

Before releasing or committing:
1. Build with zero `/W4` warnings.
2. Run `ViceRPC_tests.exe` and verify 100% pass.
3. Verify `ViceRPC.asi` depends **only** on `ViceHook.dll` and `KERNEL32.dll` (`dumpbin /DEPENDENTS`).
4. Verify no local usernames, machine paths, or personal identifiers exist in source files or built binaries.
