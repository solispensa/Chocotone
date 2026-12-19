# Wiring Diagram

Visual pin connection guide for the Chocotone MIDI Controller.

## Quick Reference Table

| Component | Component Pin | ESP32 GPIO | Notes |
|-----------|---------------|------------|-------|
| **OLED Display** | | | **I2C Mode (Default)** |
| | VCC | 3.3V | |
| | GND | GND | |
| | SCL | GPIO 22 | |
| | SDA | GPIO 21 | |
| **TFT Display** | | | **SPI Mode (128x128 / 128x160)** |
| | VCC | 3.3V | |
| | GND | GND | |
| | SCL (SCLK) | GPIO 18 | *Default Encoder A is 18 - Conflict* |
| | SDA (MOSI) | GPIO 23 | *Default Encoder Btn is 23 - Conflict* |
| | RES (RST) | GPIO 4 | |
| | DC | GPIO 2 | *Strapping pin* |
| | CS | GPIO 15 | *Default NeoPixel DIN is 15 (`Config.h`) - Move NeoPixel to GPIO 5* |
| | BLK (LED) | GPIO 32 | *Default Button 6 is 32 - Conflict* |
| **Rotary Encoder** | | | |
| | VCC/+ | 3.3V / 5V | |
| | GND | GND | |
| | CLK (A) | GPIO 18 | **Conflict with TFT**. Use free pin (e.g., 25 or 13) |
| | DT (B) | GPIO 19 | |
| | SW (Btn) | GPIO 23 | **Conflict with TFT**. Use free pin (e.g., 26 or 12) |
| **NeoPixel Strip** | | | |
| | VCC | 5V | Buffer logic level if unstable |
| | GND | GND | |
| | DIN | GPIO 15 (or 5) | `Config.h` defaults to GPIO 15; use GPIO 5 when using SPI TFT CS on 15 |
| **Analog Input** | | | **Expression Pedal / Pot** |
| | VCC | 3.3V | |
| | GND | GND | |
| | Signal | GPIO 36/39 | Only use INPUT-ONLY pins (34-39) |

## Display Wiring

### Option A: I2C OLED (Default)
Most common for 128x64 or 128x32 OLEDs.
- **SDA**: GPIO 21
- **SCL**: GPIO 22

### Option B: SPI TFT (128x128 or 128x160)
For color ST7735 1.44" (`128x128`) or 1.8" (`128x160`) displays. **Note:** This requires more pins and creates conflicts with the default encoder/NeoPixel/button layout on Classic ESP32.
- **MOSI (SDA)**: GPIO 23
- **SCLK (SCK)**: GPIO 18
- **CS**: GPIO 15
- **DC (A0)**: GPIO 2
- **RST**: GPIO 4
- **LED (BLK)**: GPIO 32

**⚠️ IMPORTANT: SPI Pin Conflicts (Classic ESP32)**
When using the TFT display on Classic ESP32, pins 18, 23, 15, 2, 4, and 32 are occupied. Move overlapping components to free pins:
- **Encoder A (18)** -> Move to e.g., GPIO 13
- **Encoder Btn (23)** -> Move to e.g., GPIO 12
- **Button 6 (32)** -> Move to e.g., GPIO 34 (requires external 10kΩ pull-up)
- **NeoPixel DIN (15)** -> Move to GPIO 5

*The firmware will attempt to auto-resolve conflicts, but it is best to wire them to free pins manually.*

## Analog Input Recommendation

For adding an Expression Pedal or Potentiometer input (e.g., for Volume, Wah), follow this circuit:

**Recommended Components:**
- **Potentiometer:** 10kΩ Linear (B-Taper)
- **Resistor:** 1kΩ (Series protection)

**Wiring:**
```
       3.3V
         │
         │
      ┌──┴──┐
      │ Pot │ 10kΩ Linear (B)
      │     │
      └──┬──┘
         │      1kΩ Resistor
   Wiper ├───────[////]───────→ ESP32 Analog Pin (e.g., GPIO 36, 39)
         │
         │
        GND
```
*The 1kΩ resistor protects the GPIO from high current if the pin is accidentally configured as output.*

### Notes on Pins
- **Use Input-Only Pins:** GPIO 34, 35, 36, 39 are best for Analog Inputs as they lack internal pull-ups and are input-only, reducing interference.
- **Avoid:** GPIO 0, 2, 12, 15 (Strapping pins) for inputs if possible, or ensure they are not held low/high at boot.

## GPIO Pin Layout (ESP32-DevKitC — `Config.h` 8-Button Default)

```
                     ESP32-DevKitC
          ┌───────────────────────────────┐
          │                               │
      3V3 │●                            ●│ GND
      EN  │●                            ●│ GPIO 23  ← Encoder Btn (or TFT MOSI)
GPIO 36   │●← Analog In (VP)            ●│ GPIO 22  ← OLED SCL
GPIO 39   │●← Analog In (VN)            ●│ TXD0
GPIO 34   │●← Analog In A1 (Default)    ●│ RXD0
GPIO 35   │●← Analog In                 ●│ GPIO 21  ← OLED SDA
GPIO 32   │●← Button 6 (or TFT LED)     ●│ GND
GPIO 33   │●← Button 5                  ●│ GPIO 19  ← Encoder B
GPIO 25   │●← Button 4                  ●│ GPIO 18  ← Encoder A (or TFT SCLK)
GPIO 26   │●← Button 3                  ●│ GPIO 5   ← NeoPixel DIN (alt)
GPIO 27   │●← Button 2                  ●│ GPIO 17  ← Button 8
GPIO 14   │●← Button 1                  ●│ GPIO 16  ← Button 7
GPIO 12   │●← Free (Alt Enc Btn)        ●│ GPIO 4   ← Free / Btn 9 / TFT RST
      GND │●                            ●│ GPIO 0
GPIO 13   │●← Free (Alt Enc A)          ●│ GPIO 2   ← Free / Btn 10 / TFT DC
     SHD  │●                            ●│ GPIO 15  ← NeoPixel DIN (or TFT CS)
     SCK  │●                            ●│ GND
          │                               │
          │         [USB Port]            │
          └───────────────────────────────┘
```

## ESP32-S3 Wiring Guide (N16R8 / N8R8 / DevKitC-1)

**Safe Pinout (WiFi / BLE / USB Host & USB DAW Compatible)**

> **⚠️ ESP32-S3 Reserved Pins:**
> - **Never use `GPIO 26–37`** on ESP32-S3 N8R8/N16R8 modules — they are wired internally to SPI Flash and Octal PSRAM (and have no ADC functionality).
> - **Do not assign `GPIO 19` or `GPIO 20`** to buttons/encoders/LEDs when using Native USB OTG (**USB HOST** or **USB DAW** modes), as they carry USB `D-` and `D+`.
> - **Valid ESP32-S3 `ADC1` pins** (safe alongside WiFi/BLE): `GPIO 1–10` (`ADC1_CH0` through `ADC1_CH9`).

This layout matches the **"ESP32-S3 Default (8-btn)"** editor template and the Web Editor's **ESP32-S3 Safe Pins** quick-preset button.

| Component | Pin Function | ESP32-S3 GPIO | Notes |
|-----------|--------------|---------------|-------|
| **Buttons** | Button 1 | GPIO 38 | |
| | Button 2 | GPIO 39 | |
| | Button 3 | GPIO 40 | |
| | Button 4 | GPIO 41 | |
| | Button 5 | GPIO 42 | |
| | Button 6 | GPIO 21 | |
| | Button 7 | GPIO 8 | |
| | Button 8 | GPIO 9 | |
| **Encoder** | A | GPIO 16 | |
| | B | GPIO 17 | |
| | Btn | GPIO 18 | |
| **Display** | CS | GPIO 10 | SPI (FSPI) — 128x128 or 128x160 |
| | MOSI | GPIO 11 | |
| | SCLK | GPIO 12 | |
| | DC | GPIO 13 | |
| | RST | GPIO 14 | |
| | LED | GPIO 15 | Backlight |
| **LED** | WS2812 DIN | GPIO 48 | Built-in RGB / External Strip |
| **USB OTG** | USB D- / D+ | GPIO 19 / 20 | Native USB Host / USB DAW Port |
| **Power** | Battery ADC | GPIO 3 (optional) | `ADC1_CH2` (set `0` / disabled if unwired) |
| **Analog** | A1 | GPIO 4 | `ADC1_CH3` |
| | A2 | GPIO 5 | `ADC1_CH4` |
| | A3 | GPIO 7 | `ADC1_CH6` |
| | A4 | GPIO 6 | `ADC1_CH5` |

---

## Wiring Schematics

### V2 Wiring (Classic ESP32)
![V2 Wiring](../images/wiring_schematic_v2.png)

### V3 Wiring (ESP32-S3)
![V3 Wiring](../images/wiring_schematic_v3.png)

