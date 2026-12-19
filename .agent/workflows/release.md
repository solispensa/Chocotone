---
description: Release checklist for publishing a new Chocotone firmware & web editor version
---

# Release Checklist

When releasing a new version of Chocotone:

## 1. Update Version Numbers

| File | Location | Format |
|------|----------|--------|
| `CHANGELOG.md` | Top of file | `## [vX.Y.Z] - YYYY-MM-DD` |
| `Chocotone_v1.6.0_beta/Chocotone_v1.6.0_beta.ino` | Loading splash screen | `displayPtr->print(F("vX.Y"));` |
| `Chocotone_v1.6.0_beta/WebInterface.cpp` | `handleSysInfo()` | `"version":"X.Y.Z"` |
| `Chocotone_v1.6.0_beta/BleMidi.cpp` | `GET_VERSION` handler | `sendBleSingleResponse("Chocotone vX.Y");` |
| `chocotone_midi_editor.html` | Header `.version-pill` | `EDITOR vX.Y` |
| `manifest.json` | Line 3 & `builds[].parts` | `"version": "X.Y.Z"` |

## 2. Build Classic ESP32 & ESP32-S3 Binaries

// turbo
```powershell
.\scripts\build-firmware.ps1
```

This compiles `Chocotone_v1.6.0_beta` with Arduino ESP32 Core **v3.1.2** (`PartitionScheme=huge_app`) for both targets, copies `chocotone_v<version>_esp32.bin`, `chocotone_v<version>_esp32s3.bin`, and matching bootloader/partition images to `firmware/`, and updates `firmware/index.json`.

## 3. Push to GitHub (Updates GitHub Pages Hosting Automatically)

// turbo-all
```bash
git add -A
git commit -m "vX.Y.Z: [Brief description]"
git push origin main
```

## Quick Checklist

- [ ] `CHANGELOG.md` updated
- [ ] Firmware version strings updated (`.ino`, `WebInterface.cpp`, `BleMidi.cpp`)
- [ ] Canonical `chocotone_midi_editor.html` updated & JS syntax checked
- [ ] `manifest.json` and `firmware/index.json` updated
- [ ] `.\scripts\build-firmware.ps1` compiled both `ESP32` and `ESP32-S3` cleanly
- [ ] Pushed to `main` so GitHub Pages serves `chocotone_midi_editor.html` and `web_tools/installer.html`
