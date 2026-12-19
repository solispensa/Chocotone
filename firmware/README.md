# Firmware Directory

This directory contains pre-compiled firmware binaries and bootloader/partition images used by the **[Chocotone Web Installer](../web_tools/installer.html)**.

## Current v1.6.0 Beta Files

| File | Flash Offset | Target | Description |
|------|--------------|--------|-------------|
| `chocotone_v1.6.0-beta_esp32.bin` | `0x10000` | Classic ESP32 | Application firmware (`PartitionScheme=huge_app`) |
| `chocotone_v1.6.0-beta_esp32s3.bin` | `0x10000` | ESP32-S3 | Application firmware (`PartitionScheme=huge_app`, USB Host + USB DAW) |
| `bootloader_esp32.bin` | `0x1000` | Classic ESP32 | Second-stage bootloader |
| `bootloader_esp32s3.bin` | `0x0000` | ESP32-S3 | Second-stage bootloader |
| `partitions_esp32.bin` | `0x8000` | Classic ESP32 | Huge APP partition table (3 MB App / 1 MB SPIFFS) |
| `partitions_esp32s3.bin` | `0x8000` | ESP32-S3 | Huge APP partition table (3 MB App / 1 MB SPIFFS) |
| `boot_app0.bin` | `0xE000` | Both | OTA data initial boot selector |
| `index.json` | — | Web Installer | Version catalog and matching Web Editor mapping |

## Rebuilding Binaries

Run the automated PowerShell build script from the repository root:

```powershell
.\scripts\build-firmware.ps1
```

Or compile manually with `arduino-cli` (Arduino ESP32 Core **v3.1.2**):

```powershell
arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app" Chocotone_v1.6.0_beta
arduino-cli compile --fqbn "esp32:esp32:esp32s3:PartitionScheme=huge_app,USBMode=default,CDCOnBoot=default" Chocotone_v1.6.0_beta
```

## Browser Flashing

Open the **[Chocotone Web Installer](../web_tools/installer.html)** in Chrome, Edge, or Brave to flash any version in `index.json` directly over USB Serial, then configure your controller in **[chocotone_midi_editor.html](../chocotone_midi_editor.html)**.
