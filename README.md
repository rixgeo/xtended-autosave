<p align="center">
  <img src="docs/logo.png" alt="Xtended Autosave" />
</p>

<p align="center">
  Automatic post-mission save ASI plugin for <em>Grand Theft Auto: San Andreas</em> (Win32 / x86).
</p>

Xtended Autosave detects when a mission is passed inside script processing and writes a clean autosave to a configured PC save slot (`1`–`8`) once mission cleanup settles—without the 6-hour clock skip or teardown side effects of a manual save.

## Features

- **Mission-pass detection** via `CRunningScript::ShutdownThisScript`, `CStats::IncrementStat` (`0x480D11`), and `$629` global variable checks (`0x465FC3`), including the final mission.
- **Safe deferred saving** using `CGenericGameStorage::MakeValidSaveName`, `CFileMgr::SetDirMyDocuments`, and `CGenericGameStorage::GenericSave` after `MissionSettled()` clears.
- **No manual-save clock jump**, avoiding `C_PcSave::SaveSlot` side effects.
- **Optional health refill** (`RestoreHealth`) capped at `100` max health before writing the save.
- **Configurable help-box notice** (`Message` and `MessageText` up to 255 chars with GTA color codes) shown after *Mission Passed* clears, auto-generating `XtendedAutosave.ini` next to the `.asi` if missing.

## Screenshots

| Health Restore | Text Box Message |
| :---: | :---: |
| ![RestoreHealth](docs/restore-health.png) | ![TextMessage](docs/text-message.png) |

## Installation & Build

1. Drop `XtendedAutosave.asi` (and optionally `XtendedAutosave.ini`) into your *GTA: San Andreas* scripts/plugin directory.
2. Edit `XtendedAutosave.ini` (`Slot=1`–`8`, `Message=0|1`, `MessageText=...`, `RestoreHealth=0|1`).
3. To build from source, run `build.bat` with `plugin-sdk` at `C:\plugin-sdk` (Win32 / x86 Release).

## Configuration

| Key | Default (`main.cpp` / `XtendedAutosave.ini`) | Notes |
| --- | --- | --- |
| `Slot` | `1` | PC save slot `1`–`8` (mapped internally to `0`–`7`) |
| `Message` | `1` | `1` shows the confirmation box, `0` disables it |
| `MessageText` | `Xtended Autosave by RIXGEO...` | Single-line text, up to 255 chars |
| `RestoreHealth` | `0` in `main.cpp` / `1` in `XtendedAutosave.ini` | Refills player health up to `100` before saving |

## Author & Links

- **Author:** rixgeo
- **Discord:** `rixgeo.exe` (`1278719917830570036`) · [Community Server](https://discord.gg/Bsbx5FU4xp)
- **Liberty City:** [libertycity.net/user/rixgeo](https://libertycity.net/user/rixgeo/)
- **YouTube:** [youtube.com/@rixgeo](https://www.youtube.com/@rixgeo)

## License

Licensed under the **rixgeo Free Share-Alike License (RFSAL), Version 1.0** — see [LICENSE.md](./LICENSE.md).
