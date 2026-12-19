# Chocotone MIDI Controller

![Chocotone Header](images/chocotone_header.png)

**A powerful, open-source ESP32 and ESP32-S3 based MIDI controller. Configurable via web browser, supporting BLE MIDI and Native USB MIDI.**

> [!NOTE]
> **USB MIDI (ESP32-S3) is functional and under active development.** Requires Arduino ESP32 Core **v3.1.2** — newer versions may cause RMT/NeoPixel conflicts. BLE MIDI remains fully stable.

![Version](https://img.shields.io/badge/version-1.6.0--beta-green.svg)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![ESP32](https://img.shields.io/badge/Platform-ESP32-blue.svg)](https://www.espressif.com/en/products/socs/esp32)
[![Arduino](https://img.shields.io/badge/Framework-Arduino-00979D.svg)](https://www.arduino.cc/)

> [!IMPORTANT]
> ### ✨ **Recommended Release: Chocotone v1.6.0 Beta + Chocotone Studio Web Editor (v1.6)**
> For the best experience — including **Direct USB-C Host MIDI** for Sonicake Pocket Master & Valeton GP-5 (ESP32-S3), **TFT Modern Studio HUD**, **8 built-in `Adafruit_GFX` custom font styles**, **1:1 pixel-accurate live display preview**, **battery percentage (`%`) readout**, **whole-preset Copy/Paste**, and **ESP32-S3 hardware pin protection** — use **[`Chocotone_v1.6.0_beta`](Chocotone_v1.6.0_beta/Chocotone_v1.6.0_beta.ino)** paired with the canonical **[Chocotone MIDI Editor](https://solispensa.github.io/Chocotone/chocotone_midi_editor.html)**!
> *(Running older firmware? Legacy editors remain available in the table below).*

> 🎸 **Join our community!** Get help, share your build, and connect with other makers in our [Facebook Group](https://www.facebook.com/groups/1950814575859830/)

---

![Chocotone Slide](images/chocotone_slide.png)

## 🚀 Easy Install & Web Configuration

**New to ESP32?** Use our web-based installer to flash the firmware directly from your browser, then open the **Chocotone Web Editor** to configure your controller via USB, Bluetooth, or WiFi!

### [🎛️ Open Chocotone MIDI Editor (v1.6)](https://solispensa.github.io/Chocotone/chocotone_midi_editor.html) | [🚀 Open Web Installer](https://solispensa.github.io/Chocotone/web_tools/installer.html) | [📘 Beginner's Guide](docs/BEGINNER_GUIDE.md)

| Tool / Version | Link & Description |
|---|---|
| ⭐ **Chocotone MIDI Editor (v1.6 — Current)** | 🎛️ **[Open Chocotone MIDI Editor](https://solispensa.github.io/Chocotone/chocotone_midi_editor.html)** — Canonical editor for **`Chocotone_v1.6.0_beta`** firmware. Features 1:1 pixel-exact TFT/OLED preview, 8 custom font families, Studio HUD pill cards, USB Host & USB DAW modes, battery `%` readout, and Preset Copy/Paste |
| 🚀 **Chocotone Web Installer** | 👉 **[Open Web Installer](https://solispensa.github.io/Chocotone/web_tools/installer.html)** — Flash pre-built Classic ESP32 or ESP32-S3 firmware in one click |
| 📖 **Beginner's Guide & Build Docs** | 📘 **[Beginner's Guide](docs/BEGINNER_GUIDE.md)** · 🛠️ **[Build & Architecture Guide](docs/BUILD_GUIDE.md)** |
| 🕰️ **Legacy Editors** | [Editor v1.5 Beta](https://solispensa.github.io/Chocotone/chocotone_midi_editor_v1.5_beta.html) *(for v1.5.0-beta)* · [Editor v1.4 Legacy](https://solispensa.github.io/Chocotone/archive/chocotone_midi_editor_v1.4.html) *(for v1.4.0)* |

**Requirements:** Chrome/Edge/Brave browser • USB cable • ESP32 board

---

## Features

### Hardware
- **ESP32-S3 Support (v1.5)** - Native USB MIDI support for lower latency and direct DAW connection
- **Up to 16 Programmable Buttons** - Configurable button count with MIDI messages and LED feedback
- **OLED Display (128x64/128x32)** - Real-time status, preset names, and menu system  
- **Rotary Encoder** - Navigation and parameter adjustment
- **NeoPixel LEDs** - Visual feedback with customizable colors and brightness
  - Tap tempo blink feedback on all LEDs
- **WiFi Access Point** - Wireless configuration via web browser
- **Analog Inputs (v1.5)** - Up to 16 analog inputs for expression pedals, pots, FSRs, piezo, switches
  - Direct GPIO support or multiplexer (CD74HC4067/CD74HC4051)
  - Configurable signal processing: oversampling, EMA smoothing, hysteresis
  - Custom response curves: Linear, Logarithmic, or Exponential
  - Multi-message support with input/output range mapping
- **128x128 & 128x160 TFT SPI Color Display (v1.5 / v1.6 Studio HUD)** - Full-color ST7735 display with **Modern Studio HUD** mode:
  - **8 Built-in `Adafruit_GFX` Font Styles** (`Classic Pixel`, `Modern Sans Bold`, `Clean Sans Regular`, `Studio Mono Bold`, `Classic Serif Bold`, `Cyber Oblique`, `Sci-Fi Vector`, `Micro Pixel`) across Main, Tap Tempo, and Button Overlay screens
  - **Filled Color Pill Cards** showing live active/bypass footswitch states and analog input progress bars
  - **Preset Bank Badge (`P1`–`P4`)**, pulsing beat indicator dot, and color-coded BLE/USB status pill
- **Battery Monitoring (v1.5 / v1.6)** - Auto-calibrating voltage divider for Li-ion battery tracking with configurable icon scale, position, and **optional battery percentage (`%`) readout**

### MIDI Capabilities
- **Native USB MIDI (v1.5)** - Direct connection via USB on ESP32-S3 boards
- **BLE MIDI Dual-Mode** - Connect to BLE devices AND accept connections from DAWs/Apps
  - CLIENT mode: Connect to external BLE MIDI devices (e.g., Sonicake Pocket Master)
  - SERVER mode: Accept connections from DAWs, mobile apps, or other BLE MIDI hosts
  - DUAL mode: Both client and server active simultaneously
- **SysEx Scroll Commands (v1.5)** - Control complex parameters on Sonicake Pocket Master (Valeton GP5 in testing)
  - **Whammy Mode for Pocket Master!** Use an expression pedal for PITCH - HIGH (0 to +24) and PITCH - LOW (-24 to 0) to play solos like Audioslave's "Like a Stone" for free! 🎸
  - Supports: DRV - GAIN, DLY - FBK, FX1 - RATE, RVB - MIX, AMP - GAIN
- **Multiple Message Types** - Note On/Off, CC, Program Change, SysEx
- **Tap Tempo** - Built-in tap tempo with rhythm patterns (1/8, 1/8d, 1/4, 1/2)
  - Addressable buttons for rhythm navigation (prev/next)
  - Lock mode to prevent auto-timeout
- **Action-Based Message System** - Flexible message triggering:
  - Press / 2nd Press (toggle)
  - Release / 2nd Release (alternate release)
  - Long Press / 2nd Long Press with configurable hold time
  - Double Tap detection
  - Combo (two-button simultaneous press)
- **4 Presets** - Store and recall different button configurations
  - Per-preset LED modes (Normal, Selection, Hybrid)
  - Selection groups for bank switching
  - SPM Sync mode for real-time effect state synchronization
- **Alternate Messages** - Toggle between two MIDI messages per button

### Configuration & Management
- **Chocotone Studio Web Editor (`chocotone_midi_editor.html`)** - Dense, two-column studio interface with 1:1 hardware display preview
  - **Pixel-Exact `Adafruit_GFX` Display Preview** - Extracts the actual C++ bitmap and glyph tables from `Adafruit_GFX_Library` so every character, pill badge, and slider adjustment in the browser matches the physical TFT/OLED screen pixel-for-pixel
  - **Whole-Preset Copy & Paste** - Duplicate any preset (buttons, LED modes, sync settings) to another bank in one click
  - **Action-Based Logic** - Assign Press, Release, Long Press, Double Tap, and Combo actions to any button
  - **Dynamic Layouts** - Real-time updates for 4-16 button configurations
  - **Smart Templates** - Integrated device database for Sonicake Pocket Master, Valeton GP-5, Hotone Ampero, and more
  - **CC & SysEx Pickers** - Quick selection of Control Change numbers and pre-configured SPM commands
- **Export/Import** - Full configuration backup/restore with JSON format
- **USB Serial, Web Bluetooth (BLE) & WiFi Sync** - Read and push configurations directly from the browser
- **ESP32-S3 Hardware Pin Protection (v1.6)** - Automatic guard that detects and remaps Classic ESP32 flash/PSRAM pins (`GPIO 26–37`) when loading or importing profiles onto an ESP32-S3

![Chocotone Editor](images/chocotone_editor_1v2.png)

---

## Hardware Requirements

> [!NOTE]
> Two hardware variants are available: **Desktop Version** (tactile buttons) and **Floor Pedal Version** (footswitches). See [HARDWARE.md](docs/HARDWARE.md) for complete BOM for each variant.

### Core Components
| Component | Specification | Notes |
|-----------|---------------|-------|
| Microcontroller | ESP32 or ESP32-S3 (with BLE) | ESP32 NodeMCU32s or ESP32-S3-DevKitC-1 (USB Host/DAW) |
| Display | 128x64 / 128x32 I2C OLED or 128x128 / 128x160 SPI TFT | SSD1306 (OLED) or ST7735 (1.44" / 1.8" Color TFT) |
| Rotary Encoder | Standard EC11 type | With push button |
| NeoPixel LEDs | WS2812B strip/ring | Match button count (4–16, or multiple LEDs/button) |
| Buttons | Tactile switches or SPST footswitches | 4–16 (configurable via web editor) |

### Pin Connections

### Wiring Versions

#### V2 Wiring (Classic ESP32)
Standard wiring for common ESP32 NodeMCU boards.
![V2 Wiring Schematic](images/wiring_schematic_v2.png)

#### V3 Wiring (ESP32-S3 Native USB)
Optimized for the ESP32-S3, taking advantage of Native USB MIDI.
![V3 Wiring Schematic](images/wiring_schematic_v3.png)

**ESP32-S3 Native USB Pins:**
On the ESP32-S3, the Native USB pins are hardware-level:
- **USB D-**: GPIO 19
- **USB D+**: GPIO 20
- **USB VBUS/GND**: Follow your specific S3 board's pinout.

The S3 variant allows Chocotone to be recognized as a true MIDI device by your computer, providing the lowest possible latency and maximum compatibility with modern DAWs without the need for additional MIDI-over-Serial drivers.

#### ESP32 Pin Connections (I2C OLED)

```
Component          | ESP32 Pin | Notes
-------------------|-----------|------------------
OLED SDA           | GPIO 21   | I2C Data
OLED SCL           | GPIO 22   | I2C Clock
Encoder A          | GPIO 18   | 
Encoder B          | GPIO 19   | 
Encoder Button     | GPIO 23   | INPUT_PULLUP
NeoPixel Data      | GPIO 15   | Configurable via web (GPIO 5 also supported)
Button 1           | GPIO 14   | INPUT_PULLUP
Button 2           | GPIO 27   | INPUT_PULLUP
Button 3           | GPIO 26   | INPUT_PULLUP
Button 4           | GPIO 25   | INPUT_PULLUP
Button 5           | GPIO 33   | INPUT_PULLUP
Button 6           | GPIO 32   | INPUT_PULLUP
Button 7           | GPIO 16   | INPUT_PULLUP
Button 8           | GPIO 17   | INPUT_PULLUP
```

#### ESP32-S3 Pin Connections (SPI TFT)

```
Component          | ESP32-S3 Pin | Notes
-------------------|--------------|------------------
SPI CS             | GPIO 10      | FSPI CS
SPI MOSI           | GPIO 11      | FSPI MOSI
SPI SCLK           | GPIO 12      | FSPI SCLK
SPI DC             | GPIO 13      | Data/Command
SPI RST            | GPIO 14      | Reset
SPI LED            | GPIO 15      | Backlight
Encoder A          | GPIO 16      | 
Encoder B          | GPIO 17      | 
Encoder Button     | GPIO 18      | 
NeoPixel Data      | GPIO 48      | Built-in RGB (DevKit)
Button 1           | GPIO 38      | 
Button 2           | GPIO 39      | 
Button 3           | GPIO 40      | 
Button 4           | GPIO 41      | 
Button 5           | GPIO 42      | 
Button 6           | GPIO 21      | 
Button 7           | GPIO 8       | 
Button 8           | GPIO 9       | 
```

### Power Consumption

Typical power requirements:

| Component | Current Draw | Notes |
|-----------|--------------|-------|
| ESP32 (WiFi off) | ~80mA | BLE active |
| ESP32 (WiFi on) | ~160-240mA | Peak during transmission |
| OLED Display | ~20mA | Active display |
| NeoPixels (8 LEDs) | Up to 480mA | 60mA per LED at full white |
| **Total (typical)** | **~300-400mA** | Normal operation |
| **Total (max)** | **~750mA** | All LEDs full brightness + WiFi |

**Power Supply Requirements:**
- USB 5V, 2A recommended for desktop use
- For battery operation: 3.7V LiPo with boost converter, 2000mAh+ capacity
- Consider separate 5V supply if using high-brightness LED modes

## Software Dependencies

> 📖 For a complete build reference including architecture diagrams, include dependency graph, and memory analysis, see the **[Build & Architecture Guide](docs/BUILD_GUIDE.md)**.

### Required Arduino Libraries
Install via Arduino Library Manager or PlatformIO:

```
Adafruit GFX Library @ ^1.11.0
Adafruit SSD1306 @ ^2.5.0
Adafruit ST7735 and ST7789 Library @ ^1.10.0   (for TFT displays)
Adafruit NeoPixel @ ^1.12.0
ESP32Encoder @ ^0.10.0
ArduinoJson @ ^6.21.0 (also compatible with 7.x)
```

### ESP32 Board Support
- **Arduino ESP32 Core v3.1.2** by Espressif Systems (newer versions may break BLE/NeoPixel compatibility)
- Install via Arduino IDE Board Manager: "esp32 by Espressif Systems"

## Installation & Setup

### 1. Hardware Assembly
- Wire components according to [docs/WIRING.md](docs/WIRING.md)
- Ensure proper power supply for NeoPixels (5V, adequate current)
- Use appropriate resistors for input-only GPIO pins

### 2. Software Setup

#### Arduino IDE
```bash
1. Install ESP32 board support (v3.1.2 by Espressif Systems)
2. Install required libraries (see above)
3. Open Chocotone_v1.6.0_beta/Chocotone_v1.6.0_beta.ino (Recommended!)
4. Select your ESP32 or ESP32S3 Dev Module from Tools > Board
   - Partition Scheme (both ESP32 & ESP32-S3): "Huge APP (3MB No OTA/1MB SPIFFS)"
   - Additional ESP32-S3 settings: USB CDC On Boot -> "Disabled" (keeps Native USB OTG free for USB Host / USB DAW MIDI)
5. Select COM port from Tools > Port
6. Upload to ESP32 / ESP32-S3
```

#### PlatformIO / Arduino CLI
```bash
arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=huge_app Chocotone_v1.6.0_beta
arduino-cli compile --fqbn esp32:esp32:esp32s3:PartitionScheme=huge_app,USBMode=default,CDCOnBoot=default Chocotone_v1.6.0_beta
```

### 3. Initial Configuration

1. **Connect via USB**: Connect the controller to your computer using a USB data cable (use the `UART/COM` port on dual-port ESP32-S3 boards).
2. **Open Online Editor**: Navigate to the **[Chocotone MIDI Editor](https://solispensa.github.io/Chocotone/chocotone_midi_editor.html)** using Chrome, Edge, or Brave.
3. **Connect Device**: Click **Connect USB/BT** (or **Connect BLE**) in the top toolbar and select your device from the popup list.
4. **Start Configuring**: Click **Read Device** to load your controller's current setup, customize buttons, LEDs, fonts, and Studio HUD layout with the live 1:1 display preview, then click **Send to Device**.

> [!NOTE]
> The Online Web Editor communicates directly with your device via web-serial. No driver installation is needed for most modern systems.

## Usage Guide

### Controls

| Input | Action | Result |
|-------|--------|--------|
| **Button Short Press** | Primary action | Send MIDI message (CC, Note, PC, SysEx) |
| **Button 2nd Press** | Toggle action | Send alternate message |
| **Button Long Press** | Secondary action | Configurable hold time (200-3000ms) |
| **Button Double Tap** | Tertiary action | Quick double-press trigger |
| **Button Combo** | Two buttons | Simultaneous press for special actions |
| **Encoder Rotate** | Navigate/adjust | Menu navigation, parameter changes |
| **Encoder Short Press** | Confirm | Select menu item |
| **Encoder Long Press** | Menu toggle | Enter/exit menu system |

### Tap Tempo
Assign **TAP_TEMPO** to any button → Press to enter mode → Tap to set BPM → Encoder adjusts ±0.5 BPM → Encoder press cycles rhythm patterns (1/8, 1/8d, 1/4, 1/2) → Auto-exits after 3 seconds

### Presets
4 presets storing up to 16 button configurations each, with custom names, LED colors, and per-preset LED modes (Normal/Selection/Hybrid)

### Analog Inputs (v1.5)
Up to 16 inputs via GPIO or multiplexer → Expression pedals, pots, FSRs, piezo → Each input maps to CC/Note with configurable ranges, smoothing, and hysteresis

### Web Interface
Access `http://192.168.4.1` when WiFi enabled:
- **Presets** — Configure buttons, MIDI messages, LED colors
- **System** — Button count, pins, BLE settings, analog inputs, multiplexer
- **Export/Import** — JSON backup and restore

### USB Configuration (v1.5)
Connect via USB → Open editor in Chrome/Edge → Read/write config directly (no WiFi needed)

### Menu System (Encoder Long Press)
| Item | Description |
|------|-------------|
| Save and Exit | Persist changes, return to preset mode |
| Exit without Saving | Discard changes |
| Wi-Fi Config | Toggle WiFi on/off |
| LED Brightness | Adjust on/dim/tap levels |
| Pad Debounce | Button debounce timing |
| Clear BLE Bonds | Reset Bluetooth pairings |
| MIDI Mode | CLIENT / SERVER / DUAL / USB HOST / USB DAW |
| Analog Debug | Show live ADC values |
| Factory Reset | Restore defaults |

## MIDI Connection

The controller supports **five MIDI modes** (configurable via OLED/TFT menu or web interface):

### CLIENT Mode (Default)
- Scans for and connects to external BLE MIDI devices (e.g., Sonicake Pocket Master, Valeton GP-5)
- Automatically reconnects if disconnected
- Status shown on display: `BLE:CLIENT Synced` (connected) or `BLE:CLIENT Scanning`

### SERVER Mode  
- Advertises as a BLE MIDI device for DAWs and apps to connect to
- Appears as your configured controller name (`"CHOCOTONE"`) in your DAW's MIDI device list
- Status shown on display: `BLE:SERVER` / `BLE:SERVER Synced`

### DUAL Mode
- Both CLIENT and SERVER active simultaneously
- Send button presses to both your pedal AND your DAW
- Perfect for live performance with backing track control

### USB Host Mode — Direct Pedal Connection (`USB HOST`, ESP32-S3 only)
- **Plug a USB-C cable straight from the ESP32-S3's `USB/OTG` port (`GPIO 19 D-`, `GPIO 20 D+`) into Sonicake Pocket Master, Valeton GP-5, or any class-compliant USB MIDI pedal!** No computer or USB host box needed.
- Uses ESP-IDF's native `<usb/usb_host.h>` stack to enumerate composite USB Audio + USB MIDI processors and claim their MIDI Streaming interface automatically.
- Supports **Note On/Off, CC, Program Change, Tap Tempo Delay SysEx, Whammy / SysEx Scroll (`SYSEX_SCROLL`), custom SysEx**, and **full bi-directional Pocket Master (`SYNC_SPM`) & GP-5 (`SYNC_GP5`) effect state sync** — updating your **TFT Studio HUD Filled Color Pill Cards** in real time as you switch presets or toggle blocks on the pedal!
- Status pill shows `USB:HOST Wait` (violet) until a pedal is plugged in, then turns **emerald green** (`USB:HOST Synced`).
- **5V VBUS Note for ESP32-S3 DevKits**: Most USB pedals (even battery-powered ones like Pocket Master) sense `5V VBUS` on their USB-C port to enable their USB transceiver. On dual-port ESP32-S3 DevKitC boards powered via `UART/COM` or `5V/VIN`, bridge the **`USB_OTG` / `VBUS` solder jumper** on the underside of the S3 board (or use a powered OTG Y-splitter) so 5V is present on the S3's `USB/OTG` port.

### USB Device Mode — Computer / DAW Connection (`USB DAW`, ESP32-S3 only)
- Native USB MIDI Device — your PC, Mac, or iPad sees Chocotone as a class-compliant MIDI controller named after your configured controller name (`"Chocotone"`).
- Supports Note On/Off, CC, Program Change, Tap Tempo delay SysEx, and multi-packet SysEx Scroll commands (`tud_midi_stream_write`), plus bi-directional DAW preset/CC sync (`PC 0..3` → `P1..P4`).
- Status pill shows `USB:DAW Wait` (violet) and turns **emerald green** (`USB:DAW Ready`) when mounted by your computer.

> [!TIP]
> Change MIDI mode from the OLED menu: long-press encoder → scroll to "MIDI: [mode]" → press to cycle modes → "Save and Exit" to apply (requires reboot)

## Troubleshooting

### Controller won't boot
- Check power supply (3.3V stable for ESP32)
- Verify OLED connections (I2C)
- Check Serial Monitor for error messages

### BLE won't connect
- Use "Clear BLE Bonds" from menu
- Reboot both controller and target device
- Ensure target device is in pairing mode
- Check Serial Monitor for connection logs

### Buttons not responding
- Adjust debounce timing in menu
- Verify button wiring (pull-up resistors for GPIO 34/35)
- Check button configuration in web interface

### LEDs not working
- Verify NeoPixel data pin connection (GPIO 15 default on Classic ESP32, GPIO 48 on ESP32-S3; configurable)
- Ensure adequate 5V power supply
- Check LED brightness settings in menu (note: NeoPixels are intentionally disabled during Native USB MIDI modes on ESP32-S3 due to RMT/USB interrupt conflict)

## Project Structure

> 📖 For detailed file-by-file descriptions, include dependency graphs, and module interaction diagrams, see the **[Build & Architecture Guide](docs/BUILD_GUIDE.md)**.

```
Chocotone_v1.6.0_beta/         # Recommended latest firmware (v1.6.0 Beta)
├── Chocotone_v1.6.0_beta.ino  # Main Arduino sketch (with ESP32-S3 pin & USB guards)
├── Config.h                   # Pin definitions and constants
├── Globals.h/cpp              # Global variables, OledScreenConfig (fontStyle, stripStyle, modernHud)
├── BleMidi.h/cpp              # BLE Client/Server + USB MIDI routing & 8-slot SysEx ring buffer
├── UsbHostMidi.h/cpp          # Direct USB-C OTG Host MIDI driver for ESP32-S3 (<usb/usb_host.h>)
├── Input.h/cpp                # Button, encoder, tap tempo, and on-device action editor
├── Storage.h/cpp              # NVS + SPIFFS persistence & v1.5->v1.6 struct migration
├── UI_Display.h/cpp           # OLED/TFT Studio HUD, 8 Adafruit_GFX fonts, battery % & LEDs
├── WebInterface.h/cpp         # WiFi JSON import/export page, USB/BT Serial & BLE config API
├── AnalogInput.h/cpp          # 16 analog inputs: expression pedals, pots, FSR, piezo, mux
├── GP5Protocol.h/cpp          # Valeton GP-5 SysEx sync protocol
├── DeviceProfiles.h/cpp       # Device-specific presets and templates
├── DefaultPresets.h           # Factory default presets
├── SysexScrollData.h          # SysEx scroll parameter tables
├── SysexScroll*.h             # Individual scroll parameters (AmpGain, PitchLow, etc.)
├── sys_ex_data.h              # Generated SysEx lookup data
└── delay_time_sysex.h         # Tap tempo delay lookups
```

## Development

### Build from Source

See the **[Build & Architecture Guide](docs/BUILD_GUIDE.md)** for:
- Complete dependency list with versions
- Arduino IDE and PlatformIO setup instructions
- Source file architecture and dependency graph
- Build output details and memory analysis
- Compilation checklist

### Utility Scripts

See [scripts/README.md](scripts/README.md) for development tools:
- SysEx data generation
- Header file creation
- BLE debugging utilities

### Older Versions

Archived versions (v7, v8) available in [archive/](archive/) for reference.

## License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

### Commercial Use & Ecosystem Support

You are free to use Chocotone for commercial purposes. We are proud to see this system power new products!

However, Chocotone saves commercial developers hundreds of hours of R&D time. If your product generates revenue, we strongly encourage you to reinvest a portion of that success back into the project.

Treating your donation as a maintenance cost ensures that the core system your product relies on remains bug-free, updated, and compatible with future hardware.

> 👉 **Support the Project: Become a Commercial Sponsor!**
> Sponsors help sustain the ecosystem and may be eligible for logo placement in our documentation.

### Attribution Requirements

To maintain a healthy open-source ecosystem, the following attribution is required for commercial products using this code:

**Marketing & Documentation:** You must credit Chocotone in your manual, website, or repository.

**Product Branding:** If you use the code without major architectural changes, please feature **"Powered by Chocotone Open MIDI Controller System"** on your product packaging or startup screen.

**Why?** This signals quality and compatibility to your users, validates your device within the community, and helps the ecosystem grow.

## Contributing

Contributions welcome! Please read [CONTRIBUTING.md](CONTRIBUTING.md) for guidelines.

## Acknowledgments

- Built on ESP32 Arduino core
- Uses Adafruit libraries for display and LEDs
- Inspired by the need for flexible MIDI control of Sonicake Pocket Master pedals

## Support

- **Facebook Group**: [Join our community](https://www.facebook.com/groups/1950814575859830/) for help, builds, and discussion
- **Issues**: Please open a GitHub issue for bugs or feature requests
- **Discussions**: Use GitHub Discussions for questions and ideas

---

## About the Name 🍫
I use an **M-VAVE Chocolate Plus**, a 4-button MIDI footswitch which offers the best value on the market. If you are reading this, you probably already know that.

My prototype was initially intended to be a "Chocolate Plus Pro Max," with added features and more control. So I wanted a name that started with "Choco"... and thus, **Chocotone** was born!

It shares its name with a Brazilian Christmas dessert (a chocolate-filled Panettone), which is fitting for a Brazilian controller created during Christmastime. The name stuck, and here we are. In my defense, the colorful RGB LEDs certainly contribute to the candy theme.

> Not to be confused with **Chocottone**, the trademark registered by Bauducco for the most popular version of this chocolate-filled bread. Delicious!

## Support the Project ❤️

I'm an independent developer and musician, and Chocotone is a passion project that I share with the community for free.

Maintaining an open-source project like this takes a significant amount of time and effort—not to mention the personal costs for hardware, testing equipment, and prototypes to ensure everything works perfectly for you.

If Chocotone has helped you build your dream controller, saved you money on commercial gear, or if you simply appreciate the work I'm doing, please consider making a donation. Your support directly helps cover these costs and keeps the project alive and growing!

[![Donate with PayPal](https://img.shields.io/badge/Donate-PayPal-blue.svg?logo=paypal&style=for-the-badge)](https://www.paypal.com/donate/?hosted_button_id=8LFC5Z8ASFTLG)

**[Click here to donate via PayPal](https://www.paypal.com/donate/?hosted_button_id=8LFC5Z8ASFTLG)**

Every contribution, no matter the size, makes a difference. Thank you for being part of this journey! 🙏

## Special Thanks

I'm very grateful to everyone who helped me with this project ❤️

- **Gustavo Silveira** ([Nerd Musician](https://www.youtube.com/@NerdMusician) on YouTube) — My mentor and great friend, who introduced me to this custom MIDI controller world and taught me almost everything I know about MIDI.
- **Wisut Maneewan** — My friend from Thailand, who believed in the project and helped me a lot developing the code and debugging.
- **Tom Carlo** from [PedalBot](https://www.instagram.com/pedalbot_official/) — Helped me understand the Tap Tempo logic for the SPM (check out the PedalBot controllers, they are amazing!).
- **Elmar Drexhuber** ([@ayeapprove](https://www.youtube.com/@ayeapprove) on YouTube) — Made an AWESOME website for the SPM (search for PocketEdit). This website code was used as a foundation for the Chocotone.
- **René Alejandro Valladares** — Made a [GP-5 HTML editor](https://rvalladares.com/gp5/gp5editor/), similar to PocketEdit, and a beautiful custom MIDI controller for GP-5. I'm learning through his code about the GP-5 sync feature.
- **Greg Smith** — Made a very inspiring controller for Tonex One and GP-5, a great reference for anyone in this field ([TonexOneController on GitHub](https://github.com/Builty/TonexOneController)). Very grateful for his contribution to this community. I'm starting to learn a lot from his code; my findings are still to be implemented in the Chocotone.
- **Morningstar Engineering** — For developing inspiring and built-to-rock products, with excellent design and care. [OpenMIDI.com](https://openmidi.com) is a wonderful project of their community that EVERY music equipment developer should know about. They're the best in this field, no doubt.

Last but not least, I want to thank my wife and love of my life, **Letícia Rosa**, who supported me since the beginning of everything and gave me love and motivation to do this crazy project. Without her, this wouldn't exist. I love her so much, that's it! ❤️

---

**Happy MIDI controlling!** 🎵🎛️
