# ViceRPC

Discord Rich Presence mod (`ViceRPC.asi`) for **Grand Theft Auto VI** (offline singleplayer) built on **[ViceHook](https://github.com/0x000NULL/vicehook)**.

- **Zero external DLL dependencies** — built-in Win32 Named Pipe Discord IPC client (`\\.\pipe\discord-ipc-0..9`) and static MSVC CRT (`/MT`).
- **ViceHook hot-reload safe** — GTA VI natives poll on the ViceHook script fiber while all Discord IPC runs on a dedicated worker thread.
- **Smart Priority + Rotating Slides** — high-priority states immediately override rotating Free Roam slides (`location`, `vehicle`, `activity`, `weapon`, `weather`), skipping inapplicable slides automatically.
- **Original Fan-Made Icon Pack Included** — 3 `512x512` PNGs in `assets/` (`gtavi_logo.png`, `char_jason.png`, `char_lucia.png`) ready to upload to your Discord Developer Portal app (zero game assets or trademarks).
- **Graceful Early-Build Fallbacks** — guards optional natives with `nativeExists()`, stays dormant in online sessions, and can log unmapped 64-bit/32-bit hashes to `ViceRPC.log` for easy expansion.

---

## Discord Rich Presence Examples

### Priority Overrides (Highest → Lowest)

```text
[1] Wasted / Busted                    [2] In Mission
┌─────────────────────────────────┐    ┌─────────────────────────────────┐
│ [Large: gtavi_logo]             │    │ [Large: gtavi_logo]             │
│   └─[Small: char_lucia]         │    │   └─[Small: char_lucia]         │
│ Wasted                          │    │ On a Mission                    │
│ In Vice Beach                   │    │ Vice City • Lucia               │
│ 00:42:15 elapsed                │    │ 00:42:15 elapsed                │
└─────────────────────────────────┘    └─────────────────────────────────┘

[3] Wanted (Police Chase)              [4] Paused
┌─────────────────────────────────┐    ┌─────────────────────────────────┐
│ [Large: gtavi_logo]             │    │ [Large: gtavi_logo]             │
│   └─[Small: char_jason]         │    │   └─[Small: char_jason]         │
│ Wanted (★★★☆☆)                  │    │ Paused                          │
│ Fleeing in Cheetah Classic      │    │ In Leonida Keys                 │
│ (84 MPH)                        │    │ 00:42:15 elapsed                │
└─────────────────────────────────┘    └─────────────────────────────────┘
```

### Free Roam Rotating Slides (Default 30s Interval)

| Slide Key | Condition | Line 1 (`details`) | Line 2 (`state`) | Small Icon |
| :--- | :--- | :--- | :--- | :--- |
| `location` | Always | `Cruising through Vice Beach` / `Exploring Vice Beach` | `Ocean Drive` *(or `Playing as Jason`)* | `char_jason` / `char_lucia` |
| `vehicle` | In vehicle *(skipped on foot)* | `Driving Cheetah Classic` / `Boating Dinghy` | `84 MPH • Sports Classic` | `char_jason` / `char_lucia` |
| `activity` | On foot *(skipped in vehicle)* | `Swimming in Leonida Keys` / `Sprinting through Port Gellhorn` | `Playing as Lucia` | `char_jason` / `char_lucia` |
| `weapon` | Unarmed or mapped/classified | `Armed with Pistol` / `Unarmed` | `Health 100%` | `char_jason` / `char_lucia` |
| `weather` | Clock or weather available | `Vice City • 8:45 PM` | `Thunderstorm` | `char_jason` / `char_lucia` |

---

## Quick Start

See **[SETUP.md](SETUP.md)** for full installation, Discord Developer Portal Art Asset setup, `ViceRPC.ini` configuration reference, and hash-dumping instructions.

1. Copy `ViceRPC.asi` and `ViceRPC.ini` into your ViceHook `mods/` folder (next to `ViceHook.dll`).
2. Set your Discord Application ID in `ViceRPC.ini` (`ClientId=...`).
3. Launch GTA VI with ViceHook (or hot-reload in ViceHook).

---

## Building from Source

### Windows x64 (MSVC — Primary)
```powershell
git clone --depth 1 https://github.com/0x000NULL/vicehook.git third_party/vicehook
cmake -B build -A x64
cmake --build build --config Release
```

Outputs:
- `build\Release\ViceRPC.asi`
- `build\Release\ViceRPC_tests.exe`

### Running Standalone Tests (No GTA VI Required)
```powershell
# Visual Studio generator builds (use .\build\ViceRPC_tests.exe for NMake/Ninja builds)
.\build\Release\ViceRPC_tests.exe

# Optional: preview live Rich Presence cards in your local Discord client
.\build\Release\ViceRPC_tests.exe --live-ipc YOUR_DISCORD_CLIENT_ID
```

### Optional: Linux → Windows x64 Cross-Compile (MinGW-w64)
```bash
cmake -B build-mingw -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-mingw
```

---

## Contributing & Architecture

See **[AGENTS.md](AGENTS.md)** for module boundaries, threading/hot-reload invariants, ViceHook SDK notes, and coding conventions.

## Disclaimer

`ViceRPC` is an unofficial, non-commercial, fan-made singleplayer mod and is **not** affiliated with, endorsed by, or sponsored by Rockstar Games, Take-Two Interactive, or Discord Inc. All trademarks and copyrights belong to their respective owners. This repository contains no copyrighted game files, binaries, or official artwork; all icons in `assets/` are original fan-made artwork.

## License

MIT — see [LICENSE](LICENSE).
