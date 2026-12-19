# Build & Architecture Guide

> Complete reference for building the Chocotone firmware from source, including dependencies, file architecture, and compilation settings.

[← Back to Main README](../README.md)

---

## Target Platform

| Property | Value |
|---|---|
| **MCU** | ESP32 / ESP32-S3 (Espressif) |
| **Framework** | Arduino |
| **Board Core** | Arduino ESP32 Core **v3.1.2** by Espressif |
| **C++ Standard** | C++17 |
| **Flash Size & Partition** | 4 MB+ with **`Huge APP (3MB No OTA/1MB SPIFFS)`** |
| **Binary Size** | ~2.14 MB (Classic ESP32), ~2.01 MB (ESP32-S3) |

> [!TIP]
> **Recommended Source & Editor:** Compile **`Chocotone_v1.6.0_beta/Chocotone_v1.6.0_beta.ino`** and pair it with the canonical **[`chocotone_midi_editor.html`](../chocotone_midi_editor.html)**.

> [!WARNING]
> The ESP32 Arduino Core must be pinned to **v3.1.2**. Newer versions may break BLE MIDI and NeoPixel (RMT) compatibility.

---

## Dependencies

### External Libraries (Install Required)

Install these via the **Arduino Library Manager** (`Sketch > Include Library > Manage Libraries`) or PlatformIO:

| Library | Minimum Version | Purpose | Used By |
|---|---|---|---|
| **Adafruit GFX Library** | 1.11.0 | Graphics primitives (base class for display drivers) | Transitive via SSD1306 |
| **Adafruit SSD1306** | 2.5.0 | 128×64 I2C OLED display driver | `Globals.h` |
| **Adafruit ST7735 and ST7789** | 1.10.0 | TFT color display driver (v1.5 / ESP32-S3) | `UI_Display.cpp` (v1.5) |
| **Adafruit NeoPixel** | 1.12.0 | WS2812B RGB LED strip control | `Globals.h` |
| **ESP32Encoder** | 0.10.0 | Rotary encoder input (half-quadrature mode) | `Globals.h` |
| **ArduinoJson** | 6.21.0 (or 7.x) | JSON serialization for web API & config import/export | `WebInterface.cpp` |

### ESP32 Core Libraries (Built-in — No Installation Needed)

These come bundled with the **ESP32 Arduino Core** and are available automatically:

| Library | Header | Purpose |
|---|---|---|
| **Arduino Core** | `<Arduino.h>` | Core Arduino API (GPIO, Serial, etc.) |
| **Wire** | `<Wire.h>` | I2C communication for OLED display |
| **Preferences & SPIFFS** | `<Preferences.h>`, `<SPIFFS.h>` | NVS system settings + SPIFFS binary storage (`/presets.bin`, `/analog_inputs.bin`) |
| **WebServer** | `<WebServer.h>` | HTTP server for WiFi JSON import/export & API |
| **WiFi** | `<WiFi.h>` | WiFi Access Point mode |
| **BLEDevice** | `<BLEDevice.h>` | BLE MIDI Client, Server & BLE Config GATT service |
| **BluetoothSerial** | `<BluetoothSerial.h>` | Classic Bluetooth SPP for wireless editor (Classic ESP32 only) |
| **USB / TinyUSB & ESP-IDF USB Host** | `<USB.h>`, `<USBMIDI.h>`, `<usb/usb_host.h>` | Native USB MIDI Device (`USB DAW`) & Direct USB-C Host MIDI (`USB HOST`) on ESP32-S3 |

---

## Build Toolchain

### Option 1: Arduino IDE

1. **Install ESP32 Board Support**
   - Open Arduino IDE → `File > Preferences`
   - Add to Board Manager URLs: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
   - Go to `Tools > Board > Board Manager`, search "esp32", install **v3.1.2**

2. **Install Required Libraries**
   - `Sketch > Include Library > Manage Libraries`
   - Search and install each library listed above

3. **Configure Board Settings**

   | Setting | Classic ESP32 | ESP32-S3 |
   |---|---|---|
   | Board | `ESP32 Dev Module` | `ESP32S3 Dev Module` |
   | Partition Scheme | **`Huge APP (3MB No OTA/1MB SPIFFS)`** | **`Huge APP (3MB No OTA/1MB SPIFFS)`** |
   | USB Mode | N/A | `Hardware CDC and JTAG` (default) |
   | USB CDC On Boot | N/A | **`Disabled`** *(leaves OTG PHY free for `UsbHostMidi` / `USBMIDI`)* |
   | Upload Speed | 921600 (lower if upload fails) | 921600 |
   | Flash Frequency | 80 MHz | 80 MHz |

4. **Compile & Upload**
   - Open `Chocotone_v1.6.0_beta/Chocotone_v1.6.0_beta.ino`
   - Click Upload (→)

### Option 2: Arduino CLI / Automated Release Script

```powershell
# Compile both Classic ESP32 and ESP32-S3 binaries into firmware/
.\scripts\build-firmware.ps1

# Or compile manually via arduino-cli:
arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=huge_app" Chocotone_v1.6.0_beta
arduino-cli compile --fqbn "esp32:esp32:esp32s3:PartitionScheme=huge_app,USBMode=default,CDCOnBoot=default" Chocotone_v1.6.0_beta
```

### VS Code IntelliSense

The project includes a `.vscode/c_cpp_properties.json` for IntelliSense support with these defines:

```
ESP32, ARDUINO=100, ARDUINO_ARCH_ESP32, ARDUINO_ESP32_DEV
```

Update the `includePath` entries to match your local Arduino/ESP32 installation path.

---

## Source Architecture

### File Overview (`Chocotone_v1.6.0_beta/`)

The active firmware source lives in `Chocotone_v1.6.0_beta/` (with legacy v1.4 in `Chocotone/` and v1.5 in `Chocotone_v1.5.0_beta/`):

| File | Responsibility |
|---|---|
| **Chocotone_v1.6.0_beta.ino** | Entry point — `setup()` hardware/USB init, S3 pin conflict resolution, `loop()` dispatcher |
| **Config.h** | Target-aware GPIO defaults (`CONFIG_IDF_TARGET_ESP32S3` vs Classic ESP32) and system constants |
| **Globals.h / .cpp** | All enums (`MidiMode`, `MidiCommandType`, `ActionType`), structs, and shared state |
| **BleMidi.h / .cpp** | BLE Client/Server/Config GATT services, 8-slot lock-free BLE RX ring buffer, USB MIDI routing |
| **UsbHostMidi.h / .cpp** | Dual-task Core-0 ESP-IDF USB Host MIDI driver (`<usb/usb_host.h>`) for direct pedal connection on ESP32-S3 |
| **Input.h / .cpp** | Button gestures (press, 2nd press, release, hold, double-tap, combo), encoder, tap tempo, on-device command editor |
| **Storage.h / .cpp** | NVS system settings + SPIFFS binary persistence (`/presets.bin`, `/analog_inputs.bin`) |
| **AnalogInput.h / .cpp** | 16 analog inputs (pot, piezo, FSR, switch, multiplexer), ADC pin validation, `SYSEX_SCROLL` engine |
| **UI_Display.h / .cpp** | 128×64/128×32 OLED & 128×128/128×160 ST7735 TFT Studio HUD, 8 `Adafruit_GFX` font styles, battery `%`, NeoPixels |
| **WebInterface.h / .cpp** | Minimal WiFi import/export page (`MINIMAL_PAGE`), `/export` & `/import` JSON API, USB & BT Serial config transfer |
| **GP5Protocol.h / .cpp** | Valeton GP-5 SysEx protocol (CRC8, nibble decoding, multi-chunk state sync) |
| **DeviceProfiles.h / .cpp** | Multi-device abstraction (Sonicake Pocket Master, Valeton GP-5, Generic) |
| **DefaultPresets.h** | Factory preset definitions (4 presets × up to 16 buttons) |
| **SysexScrollData.h & SysexScroll*.h** | PROGMEM parameter-scrolling SysEx tables (Pitch High/Low, Drive/Amp Gain, Delay Fbk, FX1 Rate, Reverb Mix) |
| **delay_time_sysex.h** | Tap tempo delay time SysEx lookup table |

### Include Dependency Graph

```
Chocotone.ino (entry point)
│
├── <Arduino.h>              ← ESP32 Core
├── <Wire.h>                 ← ESP32 Core (I2C bus)
├── Config.h                 ← Pin definitions & constants
│
├── Globals.h ←──────────────── CENTRAL HUB (all modules include this)
│   ├── <Adafruit_SSD1306.h>        ← OLED driver (pulls in Adafruit_GFX)
│   ├── <Adafruit_NeoPixel.h>       ← LED driver
│   ├── <ESP32Encoder.h>            ← Encoder library
│   ├── <Preferences.h>             ← ESP32 NVS
│   ├── <WebServer.h>               ← ESP32 HTTP server
│   ├── <WiFi.h>                    ← ESP32 WiFi
│   ├── <BLEDevice.h>               ← ESP32 BLE stack
│   └── Config.h
│
├── BleMidi.h ──→ Globals.h
│   └── (impl uses sys_ex_data.h, delay_time_sysex.h)
│
├── Storage.h ──→ Globals.h
│   └── (impl uses DefaultPresets.h)
│
├── UI_Display.h ──→ Globals.h
│
├── Input.h ──→ (minimal, forward declarations)
│
└── WebInterface.h ──→ Globals.h, <WiFi.h>
    └── (impl uses WebEditorHTML.h, <ArduinoJson.h>)
```

> **Key insight:** `Globals.h` is the central dependency hub — nearly every module includes it, and it pulls in all external library headers. This means **all external dependencies must be installed** for any module to compile.

### Module Interaction Flow

```
┌─────────────┐     ┌──────────────┐     ┌──────────────┐
│  User Input  │────▶│  Input.cpp   │────▶│ BleMidi.cpp  │───▶ BLE Device
│ (Buttons /   │     │ (Debounce,   │     │ (MIDI TX/RX, │    (SPM / GP-5)
│  Encoder)    │     │  Actions)    │     │  SysEx)      │
└─────────────┘     └──────┬───────┘     └──────────────┘
                           │
                    ┌──────▼───────┐     ┌──────────────┐
                    │UI_Display.cpp│     │ Storage.cpp  │
                    │(OLED + LEDs) │     │ (NVS Save/   │
                    └──────────────┘     │  Load)       │
                                        └──────────────┘
                    ┌──────────────┐
                    │WebInterface  │◀─── WiFi AP / USB Serial / BT Serial
                    │(.cpp + HTML) │     (Configuration & Editor)
                    └──────────────┘
```

---

## Build Output

After a successful compilation, the build output is in `Chocotone/build/esp32.esp32.esp32/`:

| File | Size | Description |
|---|---|---|
| `Chocotone.ino.bin` | ~2.0 MB | Application firmware binary (for flashing) |
| `Chocotone.ino.bootloader.bin` | ~25 KB | ESP32 second-stage bootloader |
| `Chocotone.ino.partitions.bin` | 3 KB | Flash partition table |
| `Chocotone.ino.merged.bin` | 4 MB | Complete flash image (bootloader + partitions + app) |
| `Chocotone.ino.elf` | ~24 MB | ELF debug binary (for debugging only) |
| `Chocotone.ino.map` | ~35 MB | Linker map file (for analysis only) |

Pre-built firmware binaries for end users are published in the `firmware/` directory and available via the [Web Installer](https://solispensa.github.io/Chocotone/web_tools/installer.html).

---

## Memory & Size Considerations

The ESP32 has **4 MB of flash**. The firmware binary occupies roughly half of that:

### Largest Contributors to Binary Size

| File | Size | What it Contains |
|---|---|---|
| `sys_ex_data.cpp` | 241 KB | Pre-computed SysEx lookup tables for SPM commands |
| `delay_time_sysex.h` | 201 KB | Tap tempo delay time calculation tables |
| `WebInterface.cpp` | 120 KB | HTTP API routes + HTML generation logic |
| `WebEditorHTML.h` | 100 KB | Embedded HTML/CSS/JS for on-device web editor |
| `BleMidi.cpp` | 60 KB | BLE MIDI stack (client + server + SysEx) |

### Runtime Constraints

- **WiFi + NeoPixel conflict**: NeoPixel updates disable interrupts temporarily, which can crash WiFi. The firmware gates LED updates when WiFi is active.
- **WiFi + BLE coexistence**: Both share the ESP32's radio. The firmware pauses BLE scanning when WiFi is on.
- **Heap pressure**: With WiFi active, available heap drops significantly. OLED and LED updates are skipped to prevent crashes.

---

## v1.5.0-beta Additions

The beta version adds several new modules beyond the v1.4 stable codebase:

| Addition | Description |
|---|---|
| `AnalogInput.h / .cpp` | Analog input support (expression pedals, potentiometers, FSR, piezo) |
| `SysexScroll*.h` (7 files) | Parameter-scrolling SysEx data tables (amp gain, drive gain, delay feedback, FX1 rate, reverb mix, pitch) |
| Expanded `Config.h` | Additional pin definitions for analog inputs, multiplexer, TFT display, ESP32-S3 |
| Expanded `Globals.h / .cpp` | New structs for analog input configuration and scroll parameters |
| Expanded `UI_Display.cpp` | TFT color display support + scroll parameter UI (22 KB → 73 KB) |
| Expanded `WebInterface.cpp` | New API endpoints for analog inputs, scroll parameters (120 KB → 151 KB) |
| Expanded `.ino` | Analog calibration, USB MIDI init, TFT init (7.6 KB → 20 KB) |

---

## Quick Reference: Compilation Checklist

Use this checklist to verify you have everything needed before compiling:

- [ ] **Arduino IDE** or **PlatformIO** installed
- [ ] **ESP32 Board Package v3.1.2** — `esp32` by Espressif Systems
- [ ] **Adafruit GFX Library** ≥ 1.11.0
- [ ] **Adafruit SSD1306** ≥ 2.5.0
- [ ] **Adafruit NeoPixel** ≥ 1.12.0
- [ ] **ESP32Encoder** ≥ 0.10.0
- [ ] **ArduinoJson** ≥ 6.21.0
- [ ] **Adafruit ST7735 and ST7789 Library** ≥ 1.10.0 — required for TFT displays (`128x128` / `128x160`)
- [ ] Board set to **ESP32 Dev Module** or **ESP32S3 Dev Module**
- [ ] Partition Scheme set to **`Huge APP (3MB No OTA/1MB SPIFFS)`** (and `USB CDC On Boot: Disabled` on ESP32-S3)
- [ ] Correct **COM port** selected
- [ ] Open `Chocotone_v1.6.0_beta/Chocotone_v1.6.0_beta.ino` → Compile & Upload

---

## See Also

- [Main README](../README.md) — Project overview and features
- [Canonical Web Editor](../chocotone_midi_editor.html) — Visual configuration & 1:1 display preview
- [Hardware Guide](HARDWARE.md) — Component specifications and BOM
- [Wiring Guide](WIRING.md) — Connection diagrams
- [Beginner's Guide](BEGINNER_GUIDE.md) — Step-by-step first-time setup
- [Chocotone v1.6 Source README](../Chocotone_v1.6.0_beta/README.md) — Module-level developer reference
