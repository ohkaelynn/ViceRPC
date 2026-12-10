# ViceRPC

Discord Rich Presence mod (`ViceRPC.asi`) for **Grand Theft Auto VI** (offline singleplayer) built on **[ViceHook](https://github.com/0x000NULL/vicehook)**.

- **Zero external DLL dependencies** — built-in Win32 Named Pipe Discord IPC client (`\\.\pipe\discord-ipc-0..9`) and static MSVC CRT (`/MT`).
- **ViceHook hot-reload safe** — GTA VI natives poll on the ViceHook script fiber while all Discord IPC runs on a dedicated worker thread.
- **Unified Live Presence** — shows your live Action + Vehicle + Leonida District on Line 1 and Speed + In-Game Time on Line 2 (portrait badge shows Jason/Lucia without cluttering the text), with **Wanted (`★★★☆☆`)** always taking top priority.
- **64-Bit Vehicle Names** — resolves 324 GTA VI vehicle display names automatically from full 64-bit model keys (while preserving live boat/train checks).
- **Original Fan-Made Icon Pack Included** — 3 `512x512` PNGs in `assets/` (`gtavi_logo.png`, `char_jason.png`, `char_lucia.png`) ready to upload to your Discord Developer Portal app (zero game assets or trademarks).
- **Real Leonida Districts** — 128 exact 2D zone polygons and 159 named neighborhoods/landmarks resolved live from player coordinates.

---

## Discord Rich Presence Examples

```text
[Wanted — Always Top Priority]          [Driving — Unified Live Layout]
┌─────────────────────────────────┐    ┌─────────────────────────────────┐
│ [Large: gtavi_logo]             │    │ [Large: gtavi_logo]             │
│   └─[Small: char_lucia]         │    │   └─[Small: char_lucia]         │
│ Wanted (★★★☆☆)                  │    │ Driving '95 Cheetah • Balsero   │
│ Fleeing in Caracara 4x4         │    │ 84 MPH • 3:32 PM                │
│ (84 MPH)                        │    │ 00:07:00 elapsed                │
│ 00:04:00 elapsed                │    └─────────────────────────────────┘
└─────────────────────────────────┘

[On Foot / Swimming / Diving]           [Parked]
┌─────────────────────────────────┐    ┌─────────────────────────────────┐
│ [Large: gtavi_logo]             │    │ [Large: gtavi_logo]             │
│   └─[Small: char_jason]         │    │   └─[Small: char_jason]         │
│ Swimming in Washington Beach    │    │ Driving Astron • Belville Town  │
│ 6:15 PM                         │    │ Parked • 12:09 AM               │
│ 00:12:30 elapsed                │    │ 00:18:10 elapsed                │
└─────────────────────────────────┘    └─────────────────────────────────┘
```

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
