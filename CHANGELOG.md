# Changelog

All notable changes to the Chocotone MIDI Controller project will be documented in this file.

## [v1.6.0-beta] - 2026-11-28

### Added
- **TFT Modern Studio HUD (`modernHud` & `stripStyle`)**:
  - **Filled Color Pill Cards** on `128x128` and `128x160` SPI TFT displays showing live active/bypass footswitch state with automatic contrast text color (black on bright pills, crisp white/slate on dark pills) and proportional analog progress bars.
  - **Studio HUD Preset Banner** with rounded border, **Preset Bank Badge (`P1`–`P4`)**, pulsing beat dot indicator next to BPM, and color-coded connection status pill (`Synced` in emerald green, `Scanning` in cyan, `USB MIDI` in violet, `EDIT` in amber).
  - **One-Click "✨ Studio HUD Layout" Preset** in the Web Editor to automatically arrange `128x128` and `128x160` TFT screens.
- **8 Built-In `Adafruit_GFX` Font Styles (`fontStyle 0..7`)**:
  - `0: Classic Pixel (5x7)` (`glcdfont`)
  - `1: Modern Sans Bold` (`FreeSansBold 9pt/12pt/18pt`)
  - `2: Clean Sans Regular` (`FreeSans 9pt/12pt/18pt`)
  - `3: Studio Mono Bold` (`FreeMonoBold 9pt/12pt/18pt`)
  - `4: Classic Serif Bold` (`FreeSerifBold 9pt/12pt/18pt`)
  - `5: Cyber Oblique` (`FreeSansBoldOblique 9pt/12pt/18pt`)
  - `6: Sci-Fi Vector` (`Org_01`)
  - `7: Micro Pixel` (`TomThumb` / `Picopixel`)
  - Supported across the **Main Screen**, **Tap Tempo Screen** (with hero BPM scaling up to size 5), and **Button Name Overlay** (with rounded purple Studio HUD modal card).
- **1:1 Pixel-Exact `Adafruit_GFX` Display Preview in Canonical Web Editor (`chocotone_midi_editor.html`)**:
  - Extracted the actual C++ bitmap and glyph tables for all 19 `Adafruit_GFX` fonts + full ASCII `glcdfont.c` directly into the Web Editor and implemented the exact `Adafruit_GFX::getTextBounds()` and `drawChar()` bit-unpacking engine on the HTML5 canvas.
  - Every character, pill height, banner box, and alignment offset in the Web Editor matches the real TFT/OLED screen pixel-for-pixel.
- **Battery Percentage (`%`) Option**:
  - New `%` checkbox on the **🔋 Battery** card in the Web Editor (`showBatteryPercent`, stored in bit `0x10` of `batteryScale` for 100% NVS struct compatibility).
  - Displays live battery percentage right beside the battery icon on both TFT and OLED displays, plus automatic status pill compaction (`BLE:CLI Sync` / `BLE:CLI Scan`) when the status badge and battery icon share the same row.
- **Promoted Studio Web Editor to Canonical `chocotone_midi_editor.html`**:
  - Dense two-column studio layout with **Whole-Preset Copy & Paste** (`Copy Preset` / `Paste Preset`), inline `Btn Sz` slider, 1-click **Classic ESP32 / ESP32-S3 Safe Pins** hardware helpers, `Out Min%` / `Out Max%` controls for `SYSEX_SCROLL`, and unified USB/BLE connection toolbar.
  - Archived legacy v1.4 editor to `archive/chocotone_midi_editor_v1.4.html` and added an automatic redirect from `chocotone_midi_editor_v1.6_beta.html` so existing bookmarks continue working seamlessly on GitHub Pages.
- **ESP32-S3 Hardware Pin Protection & NVS Migration**:
  - Automatic runtime guard in `Storage.cpp`, `Chocotone_v1.6.0_beta.ino`, and `WebInterface.cpp` that detects Classic ESP32 pins or reserved SPI Flash/Octal PSRAM GPIOs (`26..37`) in NVS or uploaded JSON configs and remaps them to safe ESP32-S3 pins so the S3 never freezes on boot or config upload.
- **Direct USB-C Host MIDI for Sonicake Pocket Master & Valeton GP-5 (`UsbHostMidi.h/.cpp`) + Dual USB Modes (ESP32-S3)**:
  - **USB Host Mode (`MIDI_USB_ONLY` / `"USB"` / Menu `USB HOST`)**: Connects an ESP32-S3 (`USB/OTG` port, GPIO 19/20) **directly via USB-C cable** to Sonicake Pocket Master, Valeton GP-5, or any class-compliant/composite USB Audio+MIDI pedal using ESP-IDF's built-in `<usb/usb_host.h>` stack (zero external library dependency).
  - **Full Pocket Master & GP-5 State Sync over USB Host**: Automatically requests preset state upon USB enumeration and preset changes, reassembles incoming USB-MIDI 1.0 SysEx packets (`CIN 0x04..0x07`) in a lock-free ring buffer, decodes all 9 SPM / 10 GP-5 effect blocks, and refreshes TFT Studio HUD Filled Color Pill Cards in real time (`USB:HOST Synced` in emerald green).
  - **USB Device Mode (`MIDI_USB_DEVICE` / `"USB_DAW"` / Menu `USB DAW`)**: Preserves class-compliant USB MIDI Device mode for connecting Chocotone directly to a PC/Mac/iPad DAW with custom product/manufacturer descriptors (`"Chocotone"`) and bi-directional DAW PC/CC sync (`USB:DAW Ready`).
  - **Full Analog Action Dispatch**: Added `PC`, `NOTE_MOMENTARY`, `NOTE_OFF`, and `SYSEX` support to analog input zones in `AnalogInput.cpp`.
- **Upgraded Web Firmware Installer (`web_tools/installer.html`)**:
  - Automatic chip detection for both **Classic ESP32** and **ESP32-S3** with full 4-part flash manifests (`bootloader`, `partitions`, `boot_app0`, and application at `0x10000`) and direct link to the canonical `chocotone_midi_editor.html`.

### Fixed
- **`SYSEX_SCROLL` Export Preservation & Full 0–100% Scaling**: Added missing `SYSEX_SCROLL` serialization in `getCommandTypeString()` (preventing `Read Device` / `/export` from resetting Whammy / SysEx Scroll mappings to `OFF`), fixed double-mapping in `AnalogInput.cpp` that previously capped scroll range at 78.7%, and deduplicated unchanged scroll step indices.
- **Sub-Millisecond Dual-Task USB Host Driver & Safe Hot-Replug (`UsbHostMidi.cpp`)**: Split USB Host event handling into dedicated Core 0 library and client tasks, added endpoint halt/flush/clear before interface release on `DEV_GONE` or transfer timeout, and added chunked streaming for arbitrary-length SysEx messages.
- **Lock-Free 8-Slot BLE Notification Ring Buffer (`BleMidi.cpp`, `GP5Protocol.cpp`)**: Replaced single-packet BLE notification buffer with an 8-slot SPSC queue so multi-chunk Valeton GP-5 preset dumps never drop packets during TFT/OLED redraws, and fixed `0x80 0x80` BLE header stripping order in `gp5_parse_sysex()`.
- **USB Host vs. USB DAW Incoming Program Change Behavior**: Restricted incoming USB `PC 0..3` bank switching to `USB DAW` mode so turning the patch knob on a pedal in `USB HOST` mode re-syncs effect block states instead of hijacking Chocotone's footswitch bank.
- **Null-Display (`OLED_NONE`) Menu Crash & WiFi Toggle Guards**: Added null/NONE display guards to `displayMenu()`, `displayEditMenu()`, and `displayAnalogDebug()`, fixed `BLEDevice::getInitialized()` and `isUsbMode()` checks in `turnWifiOn()` / `turnWifiOff()` / `clearBLEBonds()`, and fixed Studio HUD `updateAnalogColorStrips()` pill alignment and signed `batteryPercent` clamping.
- **ESP32-S3 ADC / Native USB Pin Safety & Complete Reset Flows**: Protected Native USB `GPIO 19/20` in USB modes, validated chip-specific ADC pins before `pinMode()`/`analogRead()` (fixing `A4 = GPIO 6` in `"ESP32-S3 Default (8-btn)"`), made **Factory Reset** clear SPIFFS `/presets.bin` and `/analog_inputs.bin`, made **Exit without Saving** revert unsaved RAM edits, synchronized `ledToggleState[]` across preset changes, and fixed omitted-default resets in `applyConfigJson()` and `loadDeviceTemplate()`.
- **USB MIDI Multi-Packet SysEx & Tap Tempo**: Replaced byte-by-byte `usbMidi.write()` (`CIN 0x0F`) with TinyUSB's spec-compliant `tud_midi_stream_write()` (`CIN 0x04/0x05/0x06/0x07` 3-byte packet framing with FIFO drain loop), and routed `sendDelayTime()` through `sendSysex()` in `MIDI_USB_ONLY` mode so Tap Tempo and SysEx Scroll work over Native USB MIDI.
- **Complete RMT / NeoPixel Guards in USB MIDI Mode**: Added `MIDI_USB_ONLY` guards to `blinkTapButton()`, `updateIndividualLed()`, and `blinkAllLeds()`, and added a `BLEDevice::getInitialized()` guard when switching out of `USB` mode in the on-device Menu.
- **Tap Tempo & Menu Sliders on TFT**: Removed hardcoded coordinate overwrites in `displayTapTempoMode()` and `displayMenu()` on `128x128` / `128x160` TFT displays so every slider in the Web Editor controls the physical screen 1:1.
- **Tap Tempo Right-Edge Clipping**: Dynamically right-aligned `LOCK`/`LOCKED`, `TAP`, and `<ms>ms` using measured `getTextBounds()` widths instead of fixed X offsets.
- **Editor Zero-Value Slider Snap-Back**: Replaced falsy `||` fallbacks with explicit `!== undefined` checks so setting any Y coordinate or alignment to `0` no longer snaps back to defaults.
- **ESP32-S3 Config Upload Stability**: Added `BLEDevice::getInitialized()` and runtime `psramFound()` guards, conditional `USB.begin()` only in `MIDI_USB_ONLY` mode, and split-chunk `SAVE_OK` detection in the Web Editor.
- **25+ v1.5 Beta Audit Fixes**: Fixed GP5 CRC/Heap leaks, Tap Tempo Division-by-Zero guard, `MAX_BUTTONS` bounds checks, `analogInputs` JSON export/import round-trip parity, and `MENU_TOGGLE` / `MENU_UP` / `MENU_DOWN` / `MENU_ENTER` serialization.

---

## [v1.5.0-beta-patch-2] - 2026-02-10

### Added
- **Battery Monitoring (ESP32-S3)** - Auto-calibrating ADC with NVS persistence, voltage divider support, OLED/TFT battery icon
- **SysEx Scroll Parameters** - AMP GAIN, PITCH LOW, RVB MIX, DRV GAIN, DLY FBK, FX1 RATE for Sonicake Pocket Master
  - **Whammy Mode!** Use PITCH LOW (-24 to 0) with an expression pedal for pitch-shifting solos
- **USB MIDI Mode** - Full Native USB MIDI on ESP32-S3 (Note On/Off, CC, PC, SysEx)
  - Selectable via OLED menu (`MIDI Mode: USB`)
  - Device appears as "CHOCOTONE USB" on host computer

### Fixed
- **LED Fix (ESP32-S3)** - Resolved NeoPixel RMT driver conflict by pinning to Arduino ESP32 Core **v3.1.2**
- **SPM Sync Debounce** - Deferred state requests during rapid bank changes to avoid stale BLE data
- **BLE Client Bank Detection** - Improved CC#0/CC#32 bank change detection with debounce timer

### Changed
- **Documentation Revision** - Full update of README, FAQ, CHANGELOG, and guide docs to reflect current firmware state
- **Arduino ESP32 Core** pinned to v3.1.2 in README and build instructions

## [v1.5.0-beta-patch-1] - 2026-01-27

### Fixed
- **LED Index Bug** - Fixed issue where "No LED" (-1) selection caused erratic behavior (Editor-side workaround using 255).
- **PC Message Parsing** - Fixed UI to show only "Program" field (Data 1) and hide unused Data 2 for Program Change messages.
- **Global Actions Persistence** - Fixed Firmware bug where `globalSpecialActions` were not saving/loading due to incorrect JSON structure.
- **System Settings Persistence** - Ensured `brightnessTap` and other new system properties are correctly saved and loaded.
- **Config Upload Memory Fix** - Fixed `NoMemory` error on Classic ESP32 by temporarily de-initializing BLE during large config uploads to free heap.
- **Encoder Pin Conflict Fix** - Rewrote conflict resolution to handle pins individually, allowing user-defined swaps to persist unless specifically conflicting.

### Changed
- **Editor UI Improvements** - Renamed generic "D1/D2" labels to specific terms (Note/Vel, CC/Val, LSB/MSB) based on message type.
- **Cleanup** - Removed deprecated `chocotone_midi_editor_v1.5_redesign.html`.

## [v1.5.0-beta] - 2026-01-03

### Added
- **128x32 OLED Support** - Full layout adaptation for smaller displays.
  - Compact horizontal layout (Preset | Status | BPM) for 128x32.
  - Dynamic display initialization based on config.
  - Support for 0, 90, 180, 270 degree rotation.
- **Input Mapping** - Custom mapping of button/analog input IDs for Top/Bottom rows (e.g., "5,6,A1,8").
- **Text Alignment** - Configurable alignment (Left, Center, Right) for Title, BPM, and Status text.
- **Show Status Toggle** - Option to show/hide the OLED status line via Editor.
- **Edit Mode Preview** - Added "Edit Mode (Preview)" to BLE Mode dropdown to visualize "BLE:EDIT" status.
- **Improved Vertical Layout** - New dynamic vertical rendering for 90/270 degree rotation.

### Fixed
- **OLED Status Line Offset** - Removed fixed Y-offset to respect user-configured `statusY`.
- **OLED Configuration Persistence** - `oledConfig` now correctly saves to and loads from NVS.
- **USB Serial Config Parsing** - Added full parsing for OLED and Analog Input settings in `WebInterface.cpp`.
- **128x32 Layout Overlap** - Fixed centered text overlap on smaller screens by switching to optimized horizontal layout.
- **128x32 Menu Scrolling** - Fixed menu item clipping at bottom of display.
- **Rotation Handling** - Fixed rotation not applying on reboot.
- **Analog Input CC Parameter Order** - Fixed sendMidiCC parameter order (channel, cc, value).

---

## [v1.4] - 2024-12-21

### Added
- **Labels for All Action Types** - Every action can now have a custom OLED label, not just COMBO
  - When label is blank, button name is displayed (for CC, PC, NOTE, SYSEX types)
  - Special types still have auto-labels: TAP_TEMPO→"TAP", PRESET_UP→">", PRESET_DOWN→"<", etc.
  - Label field moved outside COMBO-only section in both editors
- **LED Tap Tempo Brightness** - Separate brightness control for tap tempo LED blink (default: 240)

### Changed
- **TAP_TEMPO UI Improvements**:
  - Renamed fields: R.Prev→"Rhythm <", R.Next→"Rhythm >", Lock→"Lock Btn"
  - Changed button numbering from 0-9 to 1-10 (1-indexed display)
  - Hidden D1/D2 fields when TAP_TEMPO type is selected (not applicable)
- **System Config Button Color** - Fixed active state to use palette colors instead of hardcoded orange

### Fixed
- **USB Reconnection** - Can now reconnect USB serial without page refresh
  - Properly releases reader/writer locks before closing port
  - Added error handling to prevent stuck connections

---

## [v1.3] - 2024-12-19

### Added
- **SPM Effect State Sync** - Real-time synchronization of effect ON/OFF states with Sonicake Pocket Master
  - Per-preset "Sync SPM" option to enable/disable sync behavior
  - Automatic LED state updates when SPM preset changes
  - Works with SPM's 32-byte state update SysEx messages
- **New Action Types** - Extended action system with alternate variants:
  - `2ND_RELEASE` - Triggered on release after using 2ND_PRESS (fallback to RELEASE if not defined)
  - `2ND_LONG_PRESS` - Triggered on long-press after using 2ND_PRESS (fallback to LONG_PRESS if not defined)
- **SysEx Picker** - Dropdown menu with pre-configured SPM SysEx commands:
  - Reverb Type (10 types: Air, Room, Hall, Church, Plate L, Plate, Spring, N-Star, Deepsea, Sweet Space)
  - Reverb ON/OFF toggle
  - Delay Time (100-500ms common values)
  - Delay Mix (0-100% in 10% increments)
  - Delay Feedback (0-100% in 10% increments)
  - Reverb Decay (10-100% common values)
- **Increased SysEx Buffer** - Extended from 16 to 48 bytes to support longer SPM commands
- **USB Serial Configuration** - Full read/write support for configuration via USB
  - `GET_CONFIG` command returns full JSON configuration
  - `SET_CONFIG_START/CHUNK/END` protocol for uploading configurations
  - Offline Editor v2 now supports direct USB connection

### Fixed
- **SysEx Save/Load** - SysEx commands now correctly persist through USB serial round-trips
- **SPM Sync Race Conditions** - Disabled faulty 32-byte SysEx parser that caused state corruption
- **LED State Conflicts** - LED toggle state now updates after action execution for SPM-synced presets

### Changed
- Offline Editor v2 now includes USB Serial connection panel
- SysEx field now has both picker dropdown and manual hex input

---

## [v1.2] - 2024-12-16

### Fixed
- **Dynamic Button Count** - LED updates and OLED display now properly support 4-10 buttons
  - `updateLeds()` now uses `systemConfig.buttonCount` instead of hardcoded 8
  - OLED layout adapts: 4-8 buttons = 4 per row (4-char labels), 9-10 buttons = 5 per row (3-char labels)
  - All buttons 9-10 now properly light up and display on OLED when configured

### Changed
- OLED display dynamically adjusts column width and label length based on button count

---

## [v1.1] - 2024-12-14

### Added
- **BLE Dual-Mode Support** - ESP32 can now act as both BLE Client (for SPM) AND BLE Server (for DAW/Apps) simultaneously
  - Three modes available: CLIENT (SPM only), DUAL (both), SERVER (DAW/Apps only)
  - Runtime mode selection via web interface or OLED menu
  - MIDI messages routed to both connected devices in Dual Mode
- **Hold Commands** - Configure long-press actions for any button (separate MIDI message after hold threshold)
- **Combo Commands** - Two-button simultaneous press actions with custom labels
- **Tap Tempo Addressable Buttons** - Assign any button as rhythm pattern navigator or tap mode lock
  - R.prev: Navigate to previous rhythm pattern
  - R.next: Navigate to next rhythm pattern  
  - Lock: Lock/unlock tap tempo mode (instant exit when unlocked)
- **Web Editor View Separation** - Organized into Main Messages / Special Actions / System Config pages
- **BLE Mode in OLED Menu** - Toggle between CLIENT/DUAL/SERVER modes directly from the controller
  - Changes apply on "Save and Exit" with automatic reboot
- **Web Editor Stability Improvements**
  - Request throttling to prevent crashes from double-clicks or rapid requests
  - Low memory protection with graceful error pages
  - Fixed memory leak in error page generation
- **Editable Pin Configuration** - Configure button GPIO pins directly in web editor System Config
- **Tap Tempo LED Blink** - All LEDs blink on tap with custom color feedback
- **Button Name Font Size** - Adjustable font size for OLED button name display (1-5)
- **Internal Preset Commands** - Switch to specific preset via PRESET_1/2/3/4 button actions
- **Offline Editor** - Standalone HTML file for editing configurations without device connection
- **Gradient Header** - Web editor now features a stylish gradient "Chocotone" title matching the presentation page
- **OLED Refresh on Preset Change** - Display updates when changing presets via web editor

### Fixed
- **BLE + WiFi Crash** - Properly stops BLE Server advertising when turning WiFi on (prevents radio conflicts)
- **Special Actions Save Bug** - Saving from Special Actions view no longer erases RGB values or main message settings
- **Alternate Mode Reset** - isAlternate checkbox preserved when saving from Special Actions view
- **Web Editor Crashes** - Added request throttling and heap checks to prevent crashes
- **Duplicate Variable Definition** - Resolved linker error for `serverConnected` variable

### Changed
- Web editor subtitle updated to "MIDI Editor - by André Solis - v1.1"
- Lowered OLED update heap threshold from 50KB to 25KB for better WiFi compatibility
- BLE Mode persists across reboots via NVS storage
- Increased WiFi startup delay for BLE resource release

## [v1.0] - 2024-12-13 (Initial Release)

### Added
- Web-based configuration interface for editing MIDI mappings
- WiFi access point mode for wireless configuration
- NVS (non-volatile storage) persistence for all settings
- Export/import functionality for preset configurations (including system settings)
- Tap tempo mode with rhythm pattern selection (1/8, 1/8d, 1/4, 1/2)
- Encoder-based BPM adjustment in tap tempo mode
- BLE client-only mode for SPM (Sonicake Pocket Master) connectivity
- Automatic BLE scanning and reconnection
- Button name display on OLED when pressed
- Configurable LED brightness (on/dim states)
- Configurable button debounce timing
- Font size customization for button names
- Factory reset functionality
- BLE bond clearing option
- WiFi on at boot configuration option
- Offline editor HTML file for configuration without device connection

### Fixed
- NVS persistence issues for system settings and presets
- BLE connection stability improvements
- Device freezing during problematic BLE connections
- Tap tempo BPM calculation and message sending
- WiFi on at Boot menu option now selectable (was hidden due to incorrect menu count)

### Changed
- BLE architecture: client-only mode (no server mode)
- Improved OLED display layout with connection status
- Enhanced menu system with scrolling support
- Web interface completely redesigned with modern dark theme
- Web interface now mobile-responsive with 2-column grid on small screens
- Menu header changed from "Menu SPM" to "Menu CHOCOTONE"
- Wi-Fi Config menu option renamed to "Wi-Fi Editor"
- Startup screen updated with "Chocotone MIDI v1.0" branding
- Web interface now supports JSON export/import of system settings (BLE, WiFi)
- Wi-Fi Editor menu option now displays current status (ON/OFF) in label
- WiFi On at Boot now toggles directly without submenu and displays current status
- WiFi On at Boot setting now properly auto-starts WiFi when device boots

## [v8] - chocotone_v8

### Added
- Enhanced web interface
- Multiple preset support (4 presets)
- Improved OLED menu system

## [v7] - chocotone_v7

### Added
- Initial web interface implementation
- Basic BLE MIDI functionality
- OLED display support
- NeoPixel LED feedback
- Rotary encoder navigation
