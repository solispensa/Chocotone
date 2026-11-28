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
| **Flash Size** | 4 MB (default partition) |
| **Binary Size** | ~2.0 MB (`v1.4` / `v1.6.0-beta`), ~2.1 MB (`v1.5-beta`) |

> [!TIP]
> **Recommended Source & Editor:** For new builds (especially with 128×128 / 128×160 SPI TFT displays or ESP32-S3 boards), compile **`Chocotone_v1.6.0_beta/Chocotone_v1.6.0_beta.ino`** and pair it with **[`chocotone_midi_editor_v1.6_beta.html`](../chocotone_midi_editor_v1.6_beta.html)**.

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
| **ArduinoJson** | 6.21.0 | JSON serialization for web API & config import/export | `WebInterface.cpp` |

### ESP32 Core Libraries (Built-in — No Installation Needed)

These come bundled with the **ESP32 Arduino Core** and are available automatically:

| Library | Header | Purpose |
|---|---|---|
| **Arduino Core** | `<Arduino.h>` | Core Arduino API (GPIO, Serial, etc.) |
| **Wire** | `<Wire.h>` | I2C communication for OLED display |
| **Preferences** | `<Preferences.h>` | NVS (Non-Volatile Storage) for persistent settings |
| **WebServer** | `<WebServer.h>` | HTTP server for the on-device configuration UI |
| **WiFi** | `<WiFi.h>` | WiFi Access Point mode for web editor |
| **BLEDevice** | `<BLEDevice.h>` | BLE MIDI client & server stack |
| **BluetoothSerial** | `<BluetoothSerial.h>` | Classic Bluetooth SPP for wireless editor (v1.5) |
| **USB** | `<USB.h>` | Native USB MIDI on ESP32-S3 (v1.5) |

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

   | Setting | Value |
   |---|---|
   | Board | ESP32 Dev Module (or your specific board) |
   | Upload Speed | 921600 (lower if upload fails) |
   | Flash Frequency | 80 MHz |
   | Partition Scheme | Default (or "No OTA" if space-constrained) |
   | Port | Your ESP32's COM port |

4. **Compile & Upload**
   - Open `Chocotone/Chocotone.ino`
   - Click Upload (→)

### Option 2: PlatformIO

```bash
# Clone the repository
git clone https://github.com/solispensa/Chocotone.git
cd Chocotone

# Build
pio run

# Upload
pio run --target upload

# Monitor serial output
pio device monitor -b 115200
```

### VS Code IntelliSense

The project includes a `.vscode/c_cpp_properties.json` for IntelliSense support with these defines:

```
ESP32, ARDUINO=100, ARDUINO_ARCH_ESP32, ARDUINO_ESP32_DEV
```

Update the `includePath` entries to match your local Arduino/ESP32 installation path.

---

## Source Architecture

### File Overview

The firmware source lives in the `Chocotone/` directory:

| File | Size | Responsibility |
|---|---|---|
| **Chocotone.ino** | 7.6 KB | Entry point — `setup()` initialization sequence + `loop()` event dispatcher |
| **Config.h** | 1.6 KB | GPIO pin assignments, hardware constants, default credentials |
| **Globals.h / .cpp** | 17 KB | All enums, structs, extern declarations, object instantiation |
| **BleMidi.h / .cpp** | 61 KB | BLE client+server setup, MIDI TX/RX, SysEx handling, auto-reconnect |
| **Input.h / .cpp** | 38 KB | Button press/release/hold/combo/double-tap, encoder, tap tempo, menus |
| **Storage.h / .cpp** | 11 KB | NVS read/write for presets, system settings, preset index |
| **UI_Display.h / .cpp** | 23 KB | OLED rendering (preset view, menu, tap tempo), NeoPixel LED management |
| **WebInterface.h / .cpp** | 121 KB | HTTP routes, JSON API, WiFi AP control, Serial/Bluetooth config transfer |
| **WebEditorHTML.h** | 100 KB | Embedded HTML/CSS/JS for the on-device web configuration editor |
| **DeviceProfiles.h / .cpp** | 15 KB | Multi-device abstraction (SPM, GP-5, Generic), CC mappings |
| **GP5Protocol.h / .cpp** | 22 KB | Valeton GP-5 SysEx protocol (CRC8, nibble encoding, multi-chunk) |
| **DefaultPresets.h** | 9.4 KB | Factory preset definitions (4 presets × up to 10 buttons) |
| **sys_ex_data.h / .cpp** | 241 KB | Generated SysEx lookup tables for Sonicake Pocket Master |
| **delay_time_sysex.h** | 201 KB | Generated tap tempo delay time calculation tables |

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
- [ ] *(v1.5 only)* **Adafruit ST7735/ST7789** ≥ 1.10.0 — for TFT display on ESP32-S3
- [ ] Board set to **ESP32 Dev Module** (or your specific board)
- [ ] Correct **COM port** selected
- [ ] Open `Chocotone/Chocotone.ino` → Compile & Upload

---

## See Also

- [Main README](../README.md) — Project overview and features
- [Hardware Guide](HARDWARE.md) — Component specifications and BOM
- [Wiring Guide](WIRING.md) — Connection diagrams
- [Beginner's Guide](BEGINNER_GUIDE.md) — Step-by-step first-time setup
- [Chocotone Source README](../Chocotone/README.md) — Module-level developer reference
