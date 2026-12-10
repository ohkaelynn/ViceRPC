# ViceRPC Setup Guide

This guide walks through installing `ViceRPC.asi`, setting up your Discord Application & Art Assets, configuring `ViceRPC.ini`, and mapping new GTA VI hashes.

---

## 1. Prerequisites

- **Grand Theft Auto VI** (offline singleplayer)
- **[ViceHook](https://github.com/0x000NULL/vicehook)** installed and working
- **Discord Desktop Client** running on the same Windows machine (Discord IPC uses local Win32 named pipes `\\.\pipe\discord-ipc-0..9`)

---

## 2. Install the Plugin

1. Download or build `ViceRPC.asi`.
2. Copy `ViceRPC.asi` (and optionally `ViceRPC.ini`) into your ViceHook `mods/` folder (right next to `ViceHook.dll`):
   ```text
   mods\
   ├── ViceHook.dll
   ├── ViceRPC.asi
   └── ViceRPC.ini
   ```
   > If `ViceRPC.ini` is not present on first load, `ViceRPC.asi` automatically creates a default `ViceRPC.ini` next to itself and stays dormant until you set `ClientId`. `ViceRPC.log` is also written right next to `ViceRPC.asi` in this same folder when logging is enabled.

---

## 3. Create a Discord Application

1. Go to the [Discord Developer Portal](https://discord.com/developers/applications) and click **New Application**.
2. Name it (e.g. `Grand Theft Auto VI`) — this name is what Discord displays after **"Playing ..."**.
3. Copy the **Application ID** from the **General Information** page.
4. Open `ViceRPC.ini` and paste it into `[Discord]`:
   ```ini
   [Discord]
   ClientId=123456789012345678
   ```

---

## 4. Upload Rich Presence Art Assets

`ViceRPC` includes a ready-to-use pack of **3 original fan-made `512x512` PNGs** in the `assets/` folder:

1. In the Discord Developer Portal, open **Rich Presence → Art Assets**.
2. Drag and drop the 3 PNGs from `assets/` (Discord automatically uses each filename without `.png` as the asset key):

| File / Asset Key | Role |
| :--- | :--- |
| `gtavi_logo` | Main Large Image (**VI** emblem) |
| `char_jason` | Small circular portrait when playing as Jason |
| `char_lucia` | Small circular portrait when playing as Lucia |

> **Tip:** Wanted levels are displayed using crisp Unicode stars (`Wanted (★★★☆☆)`), so no star badge icons are needed. You can also customize any key in `[Assets]` in `ViceRPC.ini` (including optional `PausedIcon` / `WastedIcon` / `BustedIcon` overrides or direct `https://` image URLs).

---

## 5. Configuration Reference (`ViceRPC.ini`)

| Section | Key | Default | Description |
| :--- | :--- | :--- | :--- |
| `[Discord]` | `ClientId` | `YOUR_DISCORD_CLIENT_ID_HERE` | Numeric Discord Application ID (required). |
| `[Discord]` | `UpdateIntervalSec` | `30` | Seconds between Free Roam slide rotations (`5`–`300`). |
| `[Discord]` | `MinStateChangeSec` | `5` | Minimum seconds between immediate priority overrides (`1`–`60`). |
| `[Discord]` | `ShowElapsedTimer` | `true` | Shows total session elapsed time since connecting. |
| `[Formatting]` | `SpeedUnit` | `MPH` | `MPH` or `KPH`. |
| `[Formatting]` | `TimeFormat` | `12h` | `12h` (`8:45 PM`) or `24h` (`20:45`). |
| `[Features]` | `ShowLocation` | `true` | Enables Leonida district/neighborhood detection. |
| `[Features]` | `ShowCharacter` | `true` | Enables protagonist small portrait & tooltip. |
| `[Features]` | `ShowVehicle` | `true` | Enables `vehicle` slide while in a vehicle. |
| `[Features]` | `ShowWanted` | `true` | Enables Wanted priority override (`Wanted (★★★☆☆)`). |
| `[Features]` | `ShowActivity` | `true` | Enables on-foot `activity` slide (walking, swimming, diving, sprinting, etc.). |
| `[Features]` | `ShowWeapon` | `false` | Optional `weapon` + health slide. |
| `[Features]` | `ShowTimeWeather` | `true` | Enables `weather` + in-game clock slide. |
| `[Features]` | `ShowPaused` | `false` | Optional Paused priority override. |
| `[Rotation]` | `Enabled` | `true` | Set `false` to pin only the first eligible slide. |
| `[Rotation]` | `Slides` | `vehicle,activity,weather` | Comma-separated slide order (`location`, `weapon` also available). |
| `[Debug]` | `EnableLog` | `false` | Writes `ViceRPC.log` next to `ViceRPC.asi`. |
| `[Debug]` | `DumpUnknownHashes` | `false` | Logs each unmapped hash once to `ViceRPC.log`. |

Reload changes at any time by hot-reloading plugins in ViceHook or restarting GTA VI.

---

## 6. Preview Presence Without Launching GTA VI

If you built from source, test your `ClientId` and uploaded Art Assets directly against your running Discord Desktop client:

```powershell
# Visual Studio generator builds:
.\build\Release\ViceRPC_tests.exe --live-ipc YOUR_DISCORD_CLIENT_ID

# NMake / Ninja single-config builds:
.\build\ViceRPC_tests.exe --live-ipc YOUR_DISCORD_CLIENT_ID
```

This connects to Discord IPC, displays sample Free Roam (Lucia) and 3-Star Wanted (Jason) presence cards for 10 seconds each, prints any IPC errors, then clears and disconnects cleanly.

---

## 7. Capturing & Adding New GTA VI Hashes

1. In `ViceRPC.ini`, set:
   ```ini
   [Debug]
   EnableLog=true
   DumpUnknownHashes=true
   ```
2. Play briefly (switch protagonists, drive vehicles, equip weapons, visit streets).
3. Open `ViceRPC.log` next to `ViceRPC.asi`. Each unmapped hash is logged once:
   ```text
   [2026-12-10 05:30:00] [HASH] ped_model = 0x00000000XXXXXXXX (low32: 0xXXXXXXXX)
   [2026-12-10 05:30:01] [HASH] vehicle_model = 0x00000000YYYYYYYY (low32: 0xYYYYYYYY)
   ```
4. Add the captured hashes to `src/lookup_tables.cpp` and rebuild.

---

## Troubleshooting

- **Nothing shows in Discord**:
  - Verify Discord Desktop is running (not just Discord in a browser).
  - Verify `ClientId` in `ViceRPC.ini` is your numeric Application ID (not `YOUR_DISCORD_CLIENT_ID_HERE`).
  - Verify Discord **Settings → Activity Privacy → Share your detected activity with others** is enabled.
  - Enable `EnableLog=true` in `ViceRPC.ini` and check `ViceRPC.log`.
- **Icons are blank**:
  - Discord Art Assets can take up to 5–10 minutes to propagate after uploading in the Developer Portal.
  - Confirm asset key names match `[Assets]` in `ViceRPC.ini` (lowercase, no file extensions).
