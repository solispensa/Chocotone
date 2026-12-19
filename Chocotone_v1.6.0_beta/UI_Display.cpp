#include "UI_Display.h"
#include "AnalogInput.h"
#include "SysexScrollData.h"
#include "UsbHostMidi.h"
#include <SPI.h> // For TFT displays
#include <Wire.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans18pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeMono9pt7b.h>
#include <Fonts/FreeMonoBold9pt7b.h>
#include <Fonts/FreeMonoBold12pt7b.h>
#include <Fonts/FreeMonoBold18pt7b.h>
#include <Fonts/FreeSerifBold9pt7b.h>
#include <Fonts/FreeSerifBold12pt7b.h>
#include <Fonts/FreeSerifBold18pt7b.h>
#include <Fonts/FreeSansBoldOblique9pt7b.h>
#include <Fonts/FreeSansBoldOblique12pt7b.h>
#include <Fonts/FreeSansBoldOblique18pt7b.h>
#include <Fonts/Org_01.h>
#include <Fonts/Picopixel.h>
#include <Fonts/TomThumb.h>

#if defined(CONFIG_IDF_TARGET_ESP32S3)
#include "class/midi/midi_device.h"
#endif

// Color abstraction
#define DISPLAY_WHITE                                                          \
  ((oledConfig.type == TFT_128X128 || oledConfig.type == TFT_128X160)          \
       ? ST7735_WHITE                                                          \
       : SSD1306_WHITE)
#define DISPLAY_BLACK                                                          \
  ((oledConfig.type == TFT_128X128 || oledConfig.type == TFT_128X160)          \
       ? ST7735_BLACK                                                          \
       : SSD1306_BLACK)

// Helper: Convert 8-bit R,G,B to 16-bit RGB565
static inline uint16_t rgbTo565(uint8_t r, uint8_t g, uint8_t b) {
  return ((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (b >> 3);
}

// Helper: Determine whether a button is currently in its active/engaged state
static bool isButtonActiveForDisplay(int btnIdx) {
  if (btnIdx < 0 || btnIdx >= systemConfig.buttonCount)
    return false;
  const ButtonConfig &cfg = buttonConfigs[currentPreset][btnIdx];
  PresetLedMode pMode = presetLedModes[currentPreset];
  int8_t selBtn = presetSelectionState[currentPreset];
  if (pMode == PRESET_LED_SELECTION) {
    return (btnIdx == selBtn);
  } else if (pMode == PRESET_LED_HYBRID && cfg.inSelectionGroup) {
    return (btnIdx == selBtn);
  } else {
    return (cfg.ledMode == LED_TOGGLE) ? ledToggleState[btnIdx]
                                       : buttonPinActive[btnIdx];
  }
}

// Helper: Apply v1.6 font style for a specific UI role, then print at top-left (x, y)
// role: 0=label, 1=title, 2=bpm, 3=status, 4=overlay
// fontStyle:
//   0 = Classic 5x7 Pixel
//   1 = Modern Sans Bold (FreeSansBold)
//   2 = Clean Sans Regular (FreeSans)
//   3 = Studio Mono Bold (FreeMonoBold)
//   4 = Classic Serif Bold (FreeSerifBold)
//   5 = Cyber Oblique (FreeSansBoldOblique)
//   6 = Sci-Fi Vector (Org_01)
//   7 = Micro Pixel (TomThumb / Picopixel)
static void applyConfiguredFont(uint8_t fontStyle, uint8_t role, uint8_t sizeParam) {
  if (displayPtr == nullptr)
    return;
  if (sizeParam < 1)
    sizeParam = 1;

  // role 5 = Tap Tempo hero BPM (sizes 1..5). Must match editor getCanvasFontSpec(role 5).
  if (role == 5) {
    const GFXfont *f9 = nullptr, *f12 = nullptr, *f18 = nullptr;
    switch (fontStyle) {
    case 1: f9 = &FreeSansBold9pt7b; f12 = &FreeSansBold12pt7b; f18 = &FreeSansBold18pt7b; break;
    case 2: f9 = &FreeSans9pt7b; f12 = &FreeSans12pt7b; f18 = &FreeSans18pt7b; break;
    case 3: f9 = &FreeMonoBold9pt7b; f12 = &FreeMonoBold12pt7b; f18 = &FreeMonoBold18pt7b; break;
    case 4: f9 = &FreeSerifBold9pt7b; f12 = &FreeSerifBold12pt7b; f18 = &FreeSerifBold18pt7b; break;
    case 5: f9 = &FreeSansBoldOblique9pt7b; f12 = &FreeSansBoldOblique12pt7b; f18 = &FreeSansBoldOblique18pt7b; break;
    case 6: displayPtr->setFont(&Org_01); displayPtr->setTextSize(sizeParam + 1); return;
    case 7: displayPtr->setFont(&TomThumb); displayPtr->setTextSize(sizeParam + 1); return;
    default: displayPtr->setFont(NULL); displayPtr->setTextSize(sizeParam); return;
    }
    if (sizeParam <= 1) { displayPtr->setFont(f9); displayPtr->setTextSize(1); }
    else if (sizeParam == 2) { displayPtr->setFont(f12); displayPtr->setTextSize(1); }
    else if (sizeParam == 3 || fontStyle == 3) { displayPtr->setFont(f18); displayPtr->setTextSize(1); }
    else { displayPtr->setFont(f12); displayPtr->setTextSize(2); } // 4..5: 12pt x2 (fits 128px)
    return;
  }

  auto pick3Sizes = [&](const GFXfont *f9, const GFXfont *f12, const GFXfont *f18, uint8_t s) {
    if (s <= 1) {
      displayPtr->setFont(f9);
      displayPtr->setTextSize(1);
    } else if (s == 2) {
      displayPtr->setFont(f12);
      displayPtr->setTextSize(1);
    } else if (s == 3) {
      displayPtr->setFont(f18);
      displayPtr->setTextSize(1);
    } else {
      displayPtr->setFont(f12);
      displayPtr->setTextSize(2);
    }
  };

  switch (fontStyle) {
  case 1: // Modern Sans Bold
    if (role == 1 || role == 4) {
      pick3Sizes(&FreeSansBold9pt7b, &FreeSansBold12pt7b, &FreeSansBold18pt7b, sizeParam);
    } else if (role == 2) {
      if (sizeParam == 1) { displayPtr->setFont(&Org_01); displayPtr->setTextSize(2); }
      else if (sizeParam == 2) { displayPtr->setFont(&FreeMonoBold9pt7b); displayPtr->setTextSize(1); }
      else { displayPtr->setFont(&FreeMonoBold12pt7b); displayPtr->setTextSize(1); }
    } else if (role == 0) {
      if (sizeParam == 1) { displayPtr->setFont(NULL); displayPtr->setTextSize(1); }
      else if (sizeParam == 2) { displayPtr->setFont(&FreeSansBold9pt7b); displayPtr->setTextSize(1); }
      else { displayPtr->setFont(&FreeSansBold12pt7b); displayPtr->setTextSize(1); }
    } else {
      if (sizeParam == 1) { displayPtr->setFont(&TomThumb); displayPtr->setTextSize(1); }
      else if (sizeParam == 2) { displayPtr->setFont(NULL); displayPtr->setTextSize(1); }
      else { displayPtr->setFont(&FreeSans9pt7b); displayPtr->setTextSize(1); }
    }
    break;

  case 2: // Clean Sans Regular
    if (role == 1 || role == 4) {
      pick3Sizes(&FreeSans9pt7b, &FreeSans12pt7b, &FreeSans18pt7b, sizeParam);
    } else if (role == 2) {
      if (sizeParam == 1) { displayPtr->setFont(NULL); displayPtr->setTextSize(1); }
      else if (sizeParam == 2) { displayPtr->setFont(&FreeMono9pt7b); displayPtr->setTextSize(1); }
      else { displayPtr->setFont(&FreeMonoBold12pt7b); displayPtr->setTextSize(1); }
    } else if (role == 0) {
      if (sizeParam == 1) { displayPtr->setFont(NULL); displayPtr->setTextSize(1); }
      else if (sizeParam == 2) { displayPtr->setFont(&FreeSans9pt7b); displayPtr->setTextSize(1); }
      else { displayPtr->setFont(&FreeSans12pt7b); displayPtr->setTextSize(1); }
    } else {
      if (sizeParam == 1) { displayPtr->setFont(&TomThumb); displayPtr->setTextSize(1); }
      else if (sizeParam == 2) { displayPtr->setFont(NULL); displayPtr->setTextSize(1); }
      else { displayPtr->setFont(&FreeSans9pt7b); displayPtr->setTextSize(1); }
    }
    break;

  case 3: // Studio Mono Bold
    if (role == 1 || role == 4 || role == 2) {
      pick3Sizes(&FreeMonoBold9pt7b, &FreeMonoBold12pt7b, &FreeMonoBold18pt7b, sizeParam);
    } else if (role == 0) {
      if (sizeParam == 1) { displayPtr->setFont(NULL); displayPtr->setTextSize(1); }
      else if (sizeParam == 2) { displayPtr->setFont(&FreeMonoBold9pt7b); displayPtr->setTextSize(1); }
      else { displayPtr->setFont(&FreeMonoBold12pt7b); displayPtr->setTextSize(1); }
    } else {
      displayPtr->setFont(NULL);
      displayPtr->setTextSize(sizeParam > 1 ? 2 : 1);
    }
    break;

  case 4: // Classic Serif Bold
    if (role == 1 || role == 4) {
      pick3Sizes(&FreeSerifBold9pt7b, &FreeSerifBold12pt7b, &FreeSerifBold18pt7b, sizeParam);
    } else if (role == 2) {
      if (sizeParam == 1) { displayPtr->setFont(&FreeSerifBold9pt7b); displayPtr->setTextSize(1); }
      else { displayPtr->setFont(&FreeSerifBold12pt7b); displayPtr->setTextSize(1); }
    } else if (role == 0) {
      if (sizeParam == 1) { displayPtr->setFont(NULL); displayPtr->setTextSize(1); }
      else { displayPtr->setFont(&FreeSerifBold9pt7b); displayPtr->setTextSize(1); }
    } else {
      displayPtr->setFont(NULL);
      displayPtr->setTextSize(1);
    }
    break;

  case 5: // Cyber Oblique (Italic Bold)
    if (role == 1 || role == 4) {
      pick3Sizes(&FreeSansBoldOblique9pt7b, &FreeSansBoldOblique12pt7b, &FreeSansBoldOblique18pt7b, sizeParam);
    } else if (role == 2) {
      if (sizeParam == 1) { displayPtr->setFont(&Org_01); displayPtr->setTextSize(2); }
      else { displayPtr->setFont(&FreeSansBoldOblique9pt7b); displayPtr->setTextSize(1); }
    } else if (role == 0) {
      if (sizeParam == 1) { displayPtr->setFont(&Org_01); displayPtr->setTextSize(1); }
      else { displayPtr->setFont(&FreeSansBoldOblique9pt7b); displayPtr->setTextSize(1); }
    } else {
      displayPtr->setFont(&Org_01);
      displayPtr->setTextSize(sizeParam);
    }
    break;

  case 6: // Sci-Fi Vector (Org_01)
    displayPtr->setFont(&Org_01);
    displayPtr->setTextSize((role == 1 || role == 4) ? (sizeParam + 1)
                            : (role == 2)            ? (sizeParam + 1)
                                                     : sizeParam);
    break;

  case 7: // Micro Pixel (TomThumb / Picopixel)
    displayPtr->setFont(role == 3 ? &Picopixel : &TomThumb);
    displayPtr->setTextSize((role == 1 || role == 4) ? (sizeParam + 1)
                            : (role == 2)            ? (sizeParam + 1)
                                                     : sizeParam);
    break;

  default: // 0 = Classic 5x7 Pixel Font
    displayPtr->setFont(NULL);
    displayPtr->setTextSize(sizeParam);
    break;
  }
}

// Helper: Max characters per Top/Bottom row cell. MUST match editor rowLabelMaxChars().
// Compact fonts (6 = Org_01, 7 = TomThumb) fit one extra character.
static int rowLabelMaxChars(uint8_t fontStyle, int itemCount) {
  bool compact = (fontStyle == 6 || fontStyle == 7);
  if (itemCount > 4)
    return compact ? 4 : 3;
  return compact ? 6 : 5;
}

// Helper: Measure text bounds with current font and draw so its visual top-left is at (x, y)
static void drawStyledText(const char *text, int x, int y, uint16_t color) {
  if (displayPtr == nullptr || text == nullptr || text[0] == '\0')
    return;
  int16_t bx, by;
  uint16_t bw, bh;
  displayPtr->getTextBounds(text, 0, 0, &bx, &by, &bw, &bh);
  displayPtr->setTextColor(color);
  displayPtr->setCursor(x - bx, y - by);
  displayPtr->print(text);
}

// Helper to flush display (OLED needs this, TFT doesn't or at least not the
// same way)
void flushDisplay() {
  if (displayPtr == nullptr)
    return;
  if (oledConfig.type != TFT_128X128 && oledConfig.type != TFT_128X160) {
    static_cast<Adafruit_SSD1306 *>(displayPtr)->display();
  }
}

// Helper to clear display buffer
void clearDisplayBuffer() {
  if (displayPtr == nullptr)
    return;
  if (oledConfig.type == TFT_128X128 || oledConfig.type == TFT_128X160) {
    displayPtr->fillScreen(ST7735_BLACK);
  } else {
    static_cast<Adafruit_SSD1306 *>(displayPtr)->clearDisplay();
  }
}

// ============================================
// BATTERY MONITORING (v1.5)
// ============================================

// Read battery voltage and update percentage (0-100)
// Auto-calibrates by tracking the highest and lowest ADC readings seen.
// Percentage is linearly mapped between min and max.
void updateBatteryLevel() {
  if (systemConfig.batteryAdcPin == 0 ||
      !isValidAdcPin(systemConfig.batteryAdcPin))
    return;
  if (millis() - lastBatteryRead < 5000)
    return; // Read every 5 seconds

  lastBatteryRead = millis();

  // Take multiple samples and average to reduce fluctuation
  long adcSum = 0;
  for (int i = 0; i < 16; i++) {
    adcSum += analogRead(systemConfig.batteryAdcPin);
    delayMicroseconds(500);
  }
  int rawAdc = adcSum / 16;

  // Auto-calibrate: track highest and lowest readings
  bool calibrationChanged = false;
  if (rawAdc > batteryAdcMax) {
    batteryAdcMax = rawAdc;
    calibrationChanged = true;
  }
  if (rawAdc < batteryAdcMin) {
    batteryAdcMin = rawAdc;
    calibrationChanged = true;
  }

  // Calculate percentage from calibrated range using signed math before clamping
  int range = batteryAdcMax - batteryAdcMin;
  if (range > 50) {
    int pct = ((rawAdc - batteryAdcMin) * 100) / range;
    batteryPercent = (uint8_t)constrain(pct, 0, 100);
  } else {
    // Not enough calibration data yet - show 100% until range builds up
    batteryPercent = 100;
  }

  // Save calibration to NVS periodically (every 5 minutes) to avoid flash wear
  static unsigned long lastCalibrationSave = 0;
  if (calibrationChanged && (millis() - lastCalibrationSave > 300000)) {
    lastCalibrationSave = millis();
    Preferences prefs;
    if (prefs.begin("midi_presets", false)) {
      prefs.putInt("s_batMax", batteryAdcMax);
      prefs.putInt("s_batMin", batteryAdcMin);
      prefs.end();
      Serial.printf("[BAT] Calibration saved: min=%d max=%d\n", batteryAdcMin,
                    batteryAdcMax);
    }
  }

  Serial.printf("[BAT] Pin:%d ADC:%d -> %d%% (range: %d-%d)\n",
                systemConfig.batteryAdcPin, rawAdc, batteryPercent,
                batteryAdcMin, batteryAdcMax);
}

// Draw battery icon at specified position with scale factor
// Base size: 13x7 pixels + 2x3 tip, with optional percentage readout (bit 0x10 of scaleAndFlags)
// Uses white for OLED and green for TFT displays
void drawBatteryIcon(int x, int y, int scaleAndFlags) {
  if (displayPtr == nullptr)
    return;
  bool showPct = (scaleAndFlags & 0x10) != 0;
  int scale = scaleAndFlags & 0x07;
  if (scale < 1)
    scale = 1;
  if (scale > 3)
    scale = 3;

  int w = 13 * scale;   // Main body width
  int h = 7 * scale;    // Main body height
  int tipW = 2 * scale; // Tip width
  int tipH = 3 * scale; // Tip height
  int innerW = w - 2;   // Interior fill width
  int innerH = h - 2;   // Interior fill height
  int screenW = displayPtr->width();
  int screenH = displayPtr->height();

  // Clamp X/Y so battery icon + tip never clip off the right/bottom edges
  if (x + w + tipW > screenW)
    x = screenW - w - tipW;
  if (x < 0)
    x = 0;
  if (y + h > screenH)
    y = screenH - h;
  if (y < 0)
    y = 0;

  bool isTft = (oledConfig.type == TFT_128X128 || oledConfig.type == TFT_128X160);
  // Use emerald green for TFT, white for OLED
  uint16_t battColor = isTft ? rgbTo565(34, 197, 94) : DISPLAY_WHITE;

  // Battery outline
  displayPtr->drawRect(x, y, w, h, battColor);
  // Battery tip (positive terminal)
  displayPtr->fillRect(x + w, y + (h - tipH) / 2, tipW, tipH, battColor);

  // Calculate proportional fill width based on percentage (loading bar style)
  int fillW = (innerW * batteryPercent) / 100;
  if (fillW > innerW)
    fillW = innerW;
  if (fillW < 0)
    fillW = 0;

  // Draw filled portion (proportional loading bar)
  if (fillW > 0) {
    displayPtr->fillRect(x + 1, y + 1, fillW, innerH, battColor);
  }

  // Optional battery percentage text (v1.6)
  if (showPct) {
    char pctStr[8];
    snprintf(pctStr, sizeof(pctStr), "%d%%", batteryPercent);
    applyConfiguredFont(oledConfig.main.fontStyle, 3, 1);
    int16_t bx, by;
    uint16_t bw, bh;
    displayPtr->getTextBounds(pctStr, 0, 0, &bx, &by, &bw, &bh);
    int th = (bh > 0) ? bh : 7;
    int tx = x - (int)bw - 3;
    int ty = y + (h - th) / 2;
    if (tx < 2) {
      // If battery is near left edge, place percentage to the right of the tip
      int rightX = x + w + tipW + 3;
      if (rightX + (int)bw <= screenW) {
        tx = rightX;
      } else {
        tx = x + (w - (int)bw) / 2;
        ty = (y + h + 2 + th <= screenH) ? (y + h + 2) : (y - th - 2);
      }
    }
    drawStyledText(pctStr, tx, ty, battColor);
    displayPtr->setFont(NULL);
    displayPtr->setTextSize(1);
  }
}

// MIDI Note Names
const char *MIDI_NOTE_NAMES[] = {"C",  "C#", "D",  "D#", "E",  "F",
                                 "F#", "G",  "G#", "A",  "A#", "B"};

void midiNoteNumberToString(char *b, size_t s, int n) {
  if (n < 0 || n > 127) {
    snprintf(b, s, "N/A");
    return;
  }
  snprintf(b, s, "%s%d", MIDI_NOTE_NAMES[n % 12], (n / 12 - 1));
}

// Get button summary from command type and data
void getButtonSummary(char *b, size_t s, MidiCommandType type, int data1) {
  char n[8];
  b[0] = '\0';
  switch (type) {
  case NOTE_MOMENTARY:
    midiNoteNumberToString(n, 8, data1);
    snprintf(b, s, "%.4s", n);
    break;
  case NOTE_ON:
    midiNoteNumberToString(n, 8, data1);
    snprintf(b, s, "^%.3s", n);
    break;
  case NOTE_OFF:
    midiNoteNumberToString(n, 8, data1);
    snprintf(b, s, "v%.3s", n);
    break;
  case CC:
    snprintf(b, s, "CC%d", data1);
    break;
  case PC:
    snprintf(b, s, "PC%d", data1);
    break;
  case TAP_TEMPO:
    strncpy(b, "TAP", s - 1);
    b[s - 1] = '\0';
    break;
  case PRESET_UP:
    strncpy(b, ">", s - 1);
    b[s - 1] = '\0';
    break;
  case PRESET_DOWN:
    strncpy(b, "<", s - 1);
    b[s - 1] = '\0';
    break;
  case PRESET_1:
    snprintf(b, s, "%.10s", presetNames[0]);
    break;
  case PRESET_2:
    snprintf(b, s, "%.10s", presetNames[1]);
    break;
  case PRESET_3:
    snprintf(b, s, "%.10s", presetNames[2]);
    break;
  case PRESET_4:
    snprintf(b, s, "%.10s", presetNames[3]);
    break;
  case WIFI_TOGGLE:
    strncpy(b, "WiFi", s - 1);
    b[s - 1] = '\0';
    break;
  case CLEAR_BLE_BONDS:
    strncpy(b, "xBLE", s - 1);
    b[s - 1] = '\0';
    break;
  case SYSEX:
    strncpy(b, "SYS", s - 1);
    b[s - 1] = '\0';
    break;
  case SYSEX_SCROLL:
    strncpy(b, "SXSC", s - 1);
    b[s - 1] = '\0';
    break;
  case MENU_TOGGLE:
    strncpy(b, "MENU", s - 1);
    b[s - 1] = '\0';
    break;
  case MENU_UP:
    strncpy(b, "M.UP", s - 1);
    b[s - 1] = '\0';
    break;
  case MENU_DOWN:
    strncpy(b, "M.DN", s - 1);
    b[s - 1] = '\0';
    break;
  case MENU_ENTER:
    strncpy(b, "M.OK", s - 1);
    b[s - 1] = '\0';
    break;
  case MIDI_OFF:
    strncpy(b, "OFF", s - 1);
    b[s - 1] = '\0';
    break;
  default:
    break;
  }
}

// Logic to get a label string for an input ID (e.g. "1", "A1")
void getInputLabel(char *target, size_t targetSize, const char *labelId,
                   int maxCharsDisplay) {
  if (labelId[0] == 'A' || labelId[0] == 'a') {
    int aIdx = atoi(&labelId[1]) - 1;
    if (aIdx >= 0 && aIdx < MAX_ANALOG_INPUTS && analogInputs[aIdx].enabled) {
      snprintf(target, targetSize, "%.*s", maxCharsDisplay,
               analogInputs[aIdx].name);
    } else {
      snprintf(target, targetSize, "%.*s", maxCharsDisplay, labelId);
    }
  } else {
    int bIdx = atoi(labelId) - 1;
    if (bIdx >= 0 && bIdx < systemConfig.buttonCount) {
      const ButtonConfig &config = buttonConfigs[currentPreset][bIdx];
      char defaultName[21];
      snprintf(defaultName, sizeof(defaultName), "B%d", bIdx + 1);
      if (strncmp(config.name, defaultName, 20) == 0 ||
          strlen(config.name) == 0) {
        char summary[10];
        ActionMessage *firstAction = (config.messageCount > 0)
                                         ? (ActionMessage *)&config.messages[0]
                                         : nullptr;
        if (firstAction) {
          getButtonSummary(summary, sizeof(summary), firstAction->type,
                           firstAction->data1);
        } else {
          strncpy(summary, "---", sizeof(summary));
        }
        snprintf(target, targetSize, "%.*s", maxCharsDisplay, summary);
      } else {
        snprintf(target, targetSize, "%.*s", maxCharsDisplay, config.name);
      }
    } else {
      snprintf(target, targetSize, "%.*s", maxCharsDisplay, labelId);
    }
  }
}

void displayOLED() {
  // Skip display updates when heap is critically low (WiFi uses lots of memory)
  if (ESP.getFreeHeap() < 20000) {
    return;
  }

  // Skip if no display configured (OLED_NONE)
  if (displayPtr == nullptr || oledConfig.type == OLED_NONE) {
    return;
  }

  // Check if in tap tempo mode
  if (inTapTempoMode) {
    displayTapTempoMode();
    return;
  }

  if (buttonNameDisplayUntil > 0) {
    if (millis() < buttonNameDisplayUntil) {
      displayButtonName();
      return;
    } else {
      buttonNameDisplayUntil = 0;
    }
  }

  clearDisplayBuffer();

  // Get layout config from oledConfig (v1.5 - 128x32 support, v1.6 - Modern HUD)
  uint8_t topRowY = oledConfig.main.topRowY;
  uint8_t titleY = oledConfig.main.titleY;
  uint8_t statusY = oledConfig.main.statusY;
  uint8_t bpmY = oledConfig.main.bpmY;
  uint8_t bottomRowY = oledConfig.main.bottomRowY;
  uint8_t labelSize = oledConfig.main.labelSize;
  uint8_t titleSize = oledConfig.main.titleSize;
  uint8_t statusSize = oledConfig.main.statusSize;
  uint8_t bpmSize = oledConfig.main.bpmSize;
  bool showBpm = oledConfig.main.showBpm;
  bool showTopRow = oledConfig.main.showTopRow;
  bool showBottomRow = oledConfig.main.showBottomRow;
  uint8_t titleAlign = oledConfig.main.titleAlign;
  uint8_t statusAlign = oledConfig.main.statusAlign;
  uint8_t bpmAlign = oledConfig.main.bpmAlign;
  uint8_t fontStyle = oledConfig.main.fontStyle;
  uint8_t stripStyle = oledConfig.main.stripStyle;
  bool isTft = (oledConfig.type == TFT_128X128 || oledConfig.type == TFT_128X160);
  bool modernHud = isTft && oledConfig.main.modernHud;

  // For 128x32, adjust bottomRowY if using default 128x64 value
  int screenHeight = (oledConfig.type == OLED_128X32)   ? 32
                     : (oledConfig.type == TFT_128X128) ? 128
                     : (oledConfig.type == TFT_128X160) ? 160
                                                        : 64;
  if (oledConfig.type == OLED_128X32 && bottomRowY > 24) {
    bottomRowY = 24; // Clamp for 128x32
  }

  displayPtr->setFont(NULL);
  displayPtr->setTextSize(labelSize);
  displayPtr->setTextColor(DISPLAY_WHITE);
  char summary[10];

  // Dynamic layout based on button count and orientation
  // Rotation index: 0=0°, 1=90°, 2=180°, 3=270°
  bool isVertical = (oledConfig.rotation == 1 || oledConfig.rotation == 3);
  int w = displayPtr->width();
  int h = displayPtr->height();

  // Text bounds variables
  int16_t bx, by;
  uint16_t bw, bh;

  // Helper lambda to draw a single Top/Bottom row cell (Classic or Filled Pill)
  auto drawRowItem = [&](int colIdx, int dynColWidth, int rowY, bool isTopRow,
                         uint8_t rowAlign, const char *labelToken,
                         const char *colorToken, int dynMaxChars) {
    char label[11];
    getInputLabel(label, sizeof(label), labelToken, dynMaxChars);

    int colStart = colIdx * dynColWidth;
    int maxStripW = dynColWidth - 2;
    int stripH = oledConfig.main.colorStripHeight > 0
                     ? oledConfig.main.colorStripHeight
                     : 4;

    // Determine item color & active state
    uint16_t itemColor = DISPLAY_WHITE;
    bool isAnalogItem = (colorToken && (colorToken[0] == 'A' || colorToken[0] == 'a'));
    bool isBtnActive = false;
    float analogPct = 1.0f;
    uint8_t rgb[3] = {255, 255, 255};

    if (isAnalogItem) {
      int ainIdx = atoi(&colorToken[1]) - 1;
      if (ainIdx >= 0 && ainIdx < MAX_ANALOG_INPUTS && analogInputs[ainIdx].enabled) {
        memcpy(rgb, analogInputs[ainIdx].rgb, 3);
        itemColor = isTft ? rgbTo565(rgb[0], rgb[1], rgb[2]) : DISPLAY_WHITE;
        analogPct = analogInputs[ainIdx].smoothedValue / 4095.0f;
        isBtnActive = (analogPct > 0.05f);
      }
    } else if (colorToken) {
      int btnIdx = atoi(colorToken) - 1;
      if (btnIdx >= 0 && btnIdx < MAX_BUTTONS) {
        ButtonConfig &btn = buttonConfigs[currentPreset][btnIdx];
        if (btn.messageCount > 0) {
          memcpy(rgb, btn.messages[0].rgb, 3);
          itemColor = isTft ? rgbTo565(rgb[0], rgb[1], rgb[2]) : DISPLAY_WHITE;
        }
        isBtnActive = isButtonActiveForDisplay(btnIdx);
      }
    }

    applyConfiguredFont(fontStyle, 0, labelSize);
    displayPtr->getTextBounds(label, 0, 0, &bx, &by, &bw, &bh);
    int textH = (bh > 0) ? bh : (labelSize * 7);

    // Modern Filled Color Pill Mode on TFT
    if (isTft && oledConfig.main.showColorStrips && stripStyle == 1) {
      int pillH = textH + 6;
      int pillY = rowY;
      if (!isTopRow && (pillY + pillH > h)) {
        pillY = h - pillH;
      }
      uint16_t darkBg = rgbTo565(20, 23, 34); // Deep slate card
      uint16_t textColor = ST7735_WHITE;

      if (!isAnalogItem && isBtnActive) {
        // Active Footswitch: Solid filled colored pill with high-contrast text!
        displayPtr->fillRoundRect(colStart + 1, pillY, maxStripW, pillH, 3, itemColor);
        int luma = (rgb[0] * 299 + rgb[1] * 587 + rgb[2] * 114) / 1000;
        textColor = (luma > 140) ? ST7735_BLACK : ST7735_WHITE;
      } else {
        // Bypassed Footswitch or Analog Input: Dark slate pill + colored accent strip
        displayPtr->fillRoundRect(colStart + 1, pillY, maxStripW, pillH, 3, darkBg);
        int accentY = isTopRow ? (pillY + pillH) : (pillY - stripH - 1);
        if (accentY < 0) accentY = 0;
        int fillW = isAnalogItem ? (int)(maxStripW * analogPct) : maxStripW;
        if (isAnalogItem && fillW < 1 && analogPct > 0.01f) fillW = 1;
        displayPtr->fillRect(colStart + 1, accentY, fillW, stripH, itemColor);
        textColor = isTft ? rgbTo565(220, 230, 242) : ST7735_WHITE;
      }

      int textX = colStart + 3;
      if (rowAlign == 1) {
        textX = colStart + 1 + (maxStripW - (int)bw) / 2;
      } else if (rowAlign == 2) {
        textX = colStart + 1 + maxStripW - (int)bw - 2;
      }
      int textY = pillY + (pillH - textH) / 2;
      drawStyledText(label, textX, textY, textColor);
      return;
    }

    // Classic Label + Strip Rendering (works with all fontStyles)
    int textX = colStart;
    if (rowAlign == 1) {
      textX = colStart + (dynColWidth - (int)bw) / 2;
    } else if (rowAlign == 2) {
      textX = colStart + dynColWidth - (int)bw;
    }
    drawStyledText(label, textX, rowY, DISPLAY_WHITE);

    if (isTft && oledConfig.main.showColorStrips && colorToken != NULL) {
      int stripY = isTopRow ? (rowY + textH + 2) : (rowY - stripH - 2);
      if (stripY < 0) stripY = 0;
      int stripW = isAnalogItem ? (int)(maxStripW * analogPct) : maxStripW;
      if (isAnalogItem && stripW < 1 && analogPct > 0.01f) stripW = 1;
      displayPtr->fillRect(colStart, stripY, stripW, stripH, itemColor);
    }
  };

  // Top Row (conditional on showTopRow)
  if (showTopRow) {
    char tempMap[34];
    strncpy(tempMap, oledConfig.main.topRowMap, 33);
    tempMap[33] = '\0';
    int itemCount = 0;
    char *p = tempMap;
    while (*p) {
      if (*p == ',')
        itemCount++;
      p++;
    }
    if (strlen(tempMap) > 0)
      itemCount++;

    if (itemCount > 0) {
      if (isVertical) {
        int yOffset = topRowY;
        int maxVerticalChars = (w < 40) ? 4 : 8;
        char *token = strtok(tempMap, ",");
        while (token != NULL) {
          char label[11];
          getInputLabel(label, sizeof(label), token, maxVerticalChars);
          applyConfiguredFont(fontStyle, 0, labelSize);
          drawStyledText(label, 1, yOffset, DISPLAY_WHITE);
          yOffset += labelSize * 8 + 2;
          token = strtok(NULL, ",");
          if (yOffset > h / 2)
            break;
        }
      } else {
        int dynColWidth = w / itemCount;
        int dynMaxChars = rowLabelMaxChars(fontStyle, itemCount);

        char parseMap[34];
        strncpy(parseMap, oledConfig.main.topRowMap, 33);
        parseMap[33] = '\0';

        char *saveptr1 = NULL;
        char *saveptr2 = NULL;
        char *token = strtok_r(tempMap, ",", &saveptr1);
        char *colorToken = strtok_r(parseMap, ",", &saveptr2);
        int i = 0;
        while (token != NULL) {
          drawRowItem(i, dynColWidth, topRowY, true, oledConfig.main.topRowAlign,
                      token, colorToken, dynMaxChars);
          token = strtok_r(NULL, ",", &saveptr1);
          colorToken = colorToken ? strtok_r(NULL, ",", &saveptr2) : NULL;
          i++;
        }
      }
    }
  }

  // Bottom Row (conditional on showBottomRow)
  if (showBottomRow) {
    char tempMap[34];
    strncpy(tempMap, oledConfig.main.bottomRowMap, 33);
    tempMap[33] = '\0';
    int itemCount = 0;
    char *p = tempMap;
    while (*p) {
      if (*p == ',')
        itemCount++;
      p++;
    }
    if (strlen(tempMap) > 0)
      itemCount++;

    if (itemCount > 0) {
      if (isVertical) {
        int yOffset = h - (itemCount * (labelSize * 8 + 2)) - 2;
        if (yOffset < h / 2)
          yOffset = h / 2;
        int maxVerticalChars = (w < 40) ? 4 : 8;
        char *token = strtok(tempMap, ",");
        while (token != NULL) {
          char label[11];
          getInputLabel(label, sizeof(label), token, maxVerticalChars);
          applyConfiguredFont(fontStyle, 0, labelSize);
          drawStyledText(label, 1, yOffset, DISPLAY_WHITE);
          yOffset += labelSize * 8 + 2;
          token = strtok(NULL, ",");
        }
      } else {
        int dynColWidth = w / itemCount;
        int dynMaxChars = rowLabelMaxChars(fontStyle, itemCount);

        char parseMap[34];
        strncpy(parseMap, oledConfig.main.bottomRowMap, 33);
        parseMap[33] = '\0';

        char *saveptr1 = NULL;
        char *saveptr2 = NULL;
        char *token = strtok_r(tempMap, ",", &saveptr1);
        char *colorToken = strtok_r(parseMap, ",", &saveptr2);
        int i = 0;
        while (token != NULL) {
          drawRowItem(i, dynColWidth, bottomRowY, false,
                      oledConfig.main.bottomRowAlign, token, colorToken,
                      dynMaxChars);
          token = strtok_r(NULL, ",", &saveptr1);
          colorToken = colorToken ? strtok_r(NULL, ",", &saveptr2) : NULL;
          i++;
        }
      }
    }
  }

  // Middle Area - Vertical layout
  if (isVertical) {
    int midY = h / 2 - (titleSize * 4);
    char truncatedName[9];
    snprintf(truncatedName, sizeof(truncatedName), "%.8s",
             presetNames[currentPreset]);
    applyConfiguredFont(fontStyle, 1, titleSize);
    displayPtr->getTextBounds(truncatedName, 0, 0, &bx, &by, &bw, &bh);
    int titleX = (titleAlign == 0)   ? 0
                 : (titleAlign == 2) ? (w - bw)
                                     : (w - bw) / 2;
    drawStyledText(truncatedName, titleX, midY, DISPLAY_WHITE);

    if (showBpm) {
      applyConfiguredFont(fontStyle, 2, bpmSize);
      char bpmStr[8];
      snprintf(bpmStr, sizeof(bpmStr), "%.1f", currentBPM);
      displayPtr->getTextBounds(bpmStr, 0, 0, &bx, &by, &bw, &bh);
      int bpmX = (bpmAlign == 0)   ? 0
                 : (bpmAlign == 2) ? (w - bw)
                                   : (w - bw) / 2;
      drawStyledText(bpmStr, bpmX, midY + (titleSize * 8) + 2, DISPLAY_WHITE);
    }
    displayPtr->setFont(NULL);
    flushDisplay();
    return;
  }

  // Middle Area - Horizontal Layout
  if (oledConfig.type == OLED_128X32) {
    // === 128x32 COMPACT HORIZONTAL LAYOUT ===
    char truncatedName[7];
    snprintf(truncatedName, sizeof(truncatedName), "%.6s",
             presetNames[currentPreset]);
    applyConfiguredFont(fontStyle, 1, titleSize);
    displayPtr->getTextBounds(truncatedName, 0, 0, &bx, &by, &bw, &bh);
    int titleX = (titleAlign == 0)   ? 0
                 : (titleAlign == 2) ? (w - bw)
                                     : (w - bw) / 2;
    drawStyledText(truncatedName, titleX, titleY, DISPLAY_WHITE);

    applyConfiguredFont(fontStyle, 3, statusSize);
    const char *statusText =
        (systemConfig.bleMode == MIDI_USB_ONLY)
            ? (isUsbHostMidiConnected() ? "SYNC" : "USB")
        : (systemConfig.bleMode == MIDI_USB_DEVICE)
            ? "DAW"
        : clientConnected
            ? "SYNC"
        : (systemConfig.bleMode == BLE_SERVER_ONLY)
            ? "SRV"
            : "BLE";
    if (oledConfig.main.showAnalog) {
      statusText = "A1";
    }
    displayPtr->getTextBounds(statusText, 0, 0, &bx, &by, &bw, &bh);
    int statusX = (statusAlign == 0)   ? 0
                  : (statusAlign == 2) ? (w - bw)
                                       : (w - bw) / 2;
    drawStyledText(statusText, statusX, titleY, DISPLAY_WHITE);

    if (showBpm) {
      applyConfiguredFont(fontStyle, 2, bpmSize);
      char bpmStr[8];
      snprintf(bpmStr, sizeof(bpmStr), "%.1f", currentBPM);
      displayPtr->getTextBounds(bpmStr, 0, 0, &bx, &by, &bw, &bh);
      int bpmX = (bpmAlign == 0)   ? 0
                 : (bpmAlign == 2) ? (w - bw - 2)
                                   : (w - bw) / 2;
      drawStyledText(bpmStr, bpmX, titleY, DISPLAY_WHITE);
    }
  } else {
    // === STANDARD 128x64 / 128x128 / 128x160 LAYOUT ===
    char truncatedName[13];
    snprintf(truncatedName, sizeof(truncatedName), "%.12s",
             presetNames[currentPreset]);
    applyConfiguredFont(fontStyle, 1, titleSize);
    displayPtr->getTextBounds(truncatedName, 0, 0, &bx, &by, &bw, &bh);
    int titleX = (titleAlign == 0)   ? 0
                 : (titleAlign == 2) ? (w - bw)
                                     : (w - bw) / 2;

    if (modernHud) {
      // Draw rounded Studio HUD banner at titleY, vertically & horizontally centering the title
      int textH = (bh > 0) ? bh : 14;
      int bannerH = textH + 10;
      int bannerY = titleY;
      if (bannerY + bannerH > h) bannerY = h - bannerH;
      displayPtr->fillRoundRect(2, bannerY, w - 4, bannerH, 4, rgbTo565(18, 21, 32));
      displayPtr->drawRoundRect(2, bannerY, w - 4, bannerH, 4, rgbTo565(56, 62, 92));

      // Preset Number Pill (P1..P4) on left inside banner
      char pBadge[8];
      snprintf(pBadge, sizeof(pBadge), "P%d",
               constrain(currentPreset + 1, 1, 99));
      int badgeW = 16;
      int badgeH = 11;
      int badgeX = 6;
      int badgeY = bannerY + (bannerH - badgeH) / 2;
      displayPtr->setFont(NULL);
      displayPtr->setTextSize(1);
      displayPtr->fillRoundRect(badgeX, badgeY, badgeW, badgeH, 2, rgbTo565(140, 129, 223));
      displayPtr->setTextColor(ST7735_BLACK);
      displayPtr->setCursor(badgeX + 2, badgeY + 2);
      displayPtr->print(pBadge);

      // Draw Preset Title aligned cleanly relative to the banner
      applyConfiguredFont(fontStyle, 1, titleSize);
      displayPtr->getTextBounds(truncatedName, 0, 0, &bx, &by, &bw, &bh);
      int textY = bannerY + (bannerH - textH) / 2;
      if (titleAlign == 0) {
        titleX = badgeX + badgeW + 5;
      } else if (titleAlign == 2) {
        titleX = w - 6 - bw;
      } else {
        // True center on screen; shift right only if it would collide with the P# badge
        titleX = (w - (int)bw) / 2;
        if (titleX < badgeX + badgeW + 3) {
          int availX = badgeX + badgeW + 3;
          titleX = availX + ((w - 4 - availX) - (int)bw) / 2;
        }
      }
      drawStyledText(truncatedName, titleX, textY, ST7735_WHITE);
    } else {
      drawStyledText(truncatedName, titleX, titleY, DISPLAY_WHITE);
    }

    // BPM Display (if enabled) - use bpmSize and bpmY
    if (showBpm) {
      applyConfiguredFont(fontStyle, 2, bpmSize);
      char bpmStr[16];
      snprintf(bpmStr, sizeof(bpmStr), "%.1f BPM", currentBPM);
      displayPtr->getTextBounds(bpmStr, 0, 0, &bx, &by, &bw, &bh);
      int textH = (bh > 0) ? bh : 8;
      uint16_t bpmColor = modernHud ? rgbTo565(143, 253, 255) : DISPLAY_WHITE;
      if (modernHud) {
        // Center the [dot + gap + BPM text] group together so it never looks off-center
        int dotR = 2;
        int gap = 5;
        int totalW = (dotR * 2) + gap + bw;
        int groupX = (bpmAlign == 0)   ? 4
                     : (bpmAlign == 2) ? (w - totalW - 4)
                                       : (w - totalW) / 2;
        uint16_t dotColor = tapBlinkState ? rgbTo565(34, 197, 94) : rgbTo565(34, 140, 90);
        displayPtr->fillCircle(groupX + dotR, bpmY + textH / 2, dotR, dotColor);
        drawStyledText(bpmStr, groupX + (dotR * 2) + gap, bpmY, bpmColor);
      } else {
        int bpmX = (bpmAlign == 0)   ? 0
                   : (bpmAlign == 2) ? (w - bw)
                                     : (w - bw) / 2;
        drawStyledText(bpmStr, bpmX, bpmY, bpmColor);
      }
    }
  }

  // Status Line - Show connection mode and state
  int statusLineY = statusY; // Use absolute statusY from config
  if (oledConfig.type == OLED_128X32) {
    // For 128x32, skip status line entirely (no room)
  } else if (oledConfig.main.showStatus) {
    applyConfiguredFont(fontStyle, 3, statusSize);
    if (isWifiOn) {
      const char *wifiMsg = "- WIFI CONFIG -";
      displayPtr->getTextBounds(wifiMsg, 0, 0, &bx, &by, &bw, &bh);
      uint16_t c = modernHud ? rgbTo565(245, 158, 11) : DISPLAY_WHITE;
      drawStyledText(wifiMsg, (w - bw) / 2, statusLineY, c);
    } else if (isBtSerialOn) {
      const char *btMsg = "- BL Serial -";
      displayPtr->getTextBounds(btMsg, 0, 0, &bx, &by, &bw, &bh);
      uint16_t c = modernHud ? rgbTo565(143, 253, 255) : DISPLAY_WHITE;
      drawStyledText(btMsg, (w - bw) / 2, statusLineY, c);
    } else {
      char statusLine[32];
      uint16_t statusColor = DISPLAY_WHITE;

      if (systemConfig.bleMode == MIDI_USB_ONLY) {
        bool hostReady = isUsbHostMidiConnected();
        snprintf(statusLine, sizeof(statusLine), "USB:HOST %s",
                 hostReady ? "Synced" : "Wait");
        if (modernHud) {
          statusColor = hostReady ? rgbTo565(34, 197, 94)    // Emerald green when Pocket Master/pedal connected
                                  : rgbTo565(167, 139, 250); // Violet when waiting for USB pedal
        }
      } else if (systemConfig.bleMode == MIDI_USB_DEVICE) {
        bool dawMounted = false;
#if defined(CONFIG_IDF_TARGET_ESP32S3)
        dawMounted = tud_midi_mounted();
#endif
        snprintf(statusLine, sizeof(statusLine), "USB:DAW %s",
                 dawMounted ? "Ready" : "Wait");
        if (modernHud) {
          statusColor = dawMounted ? rgbTo565(34, 197, 94)
                                   : rgbTo565(167, 139, 250);
        }
      } else {
        const char *bleMode =
            bleConfigMode                             ? "EDIT"
            : systemConfig.bleMode == BLE_CLIENT_ONLY ? "CLIENT"
            : systemConfig.bleMode == BLE_SERVER_ONLY ? "SERVER"
                                                      : "DUAL";
        const char *bleState = clientConnected ? "Synced" : "Scanning";

        if (systemConfig.bleMode == BLE_SERVER_ONLY || bleConfigMode) {
          bleState = clientConnected ? "Synced" : "";
        }

        if (strlen(bleState) > 0) {
          snprintf(statusLine, sizeof(statusLine), "BLE:%s %s", bleMode,
                   bleState);
        } else {
          snprintf(statusLine, sizeof(statusLine), "BLE:%s", bleMode);
        }

        if (modernHud) {
          statusColor = clientConnected ? rgbTo565(34, 197, 94)    // Emerald green when Synced
                      : bleConfigMode   ? rgbTo565(245, 158, 11)   // Amber in Edit mode
                                        : rgbTo565(143, 253, 255); // Cyan when Scanning/Server
        }
      }

      displayPtr->getTextBounds(statusLine, 0, 0, &bx, &by, &bw, &bh);
      // If battery icon is on the same horizontal band, auto-compact status text so they never overlap
      if (oledConfig.main.showBattery && systemConfig.batteryAdcPin > 0) {
        int bScale = oledConfig.main.batteryScale & 0x07;
        if (bScale < 1) bScale = 1;
        bool bPct = (oledConfig.main.batteryScale & 0x10) != 0;
        int bW = 15 * bScale + (bPct ? 24 : 0);
        int bH = 7 * bScale;
        int bX = oledConfig.main.batteryX;
        if (bX + 15 * bScale > w) bX = w - 15 * bScale;
        int bLeft = bX - (bPct ? 24 : 0);
        int bY = oledConfig.main.batteryY;
        int sH = (bh > 0 ? bh : 7) + (modernHud ? 6 : 0);
        bool yOverlap = (statusLineY < bY + bH + 2) && (statusLineY + sH > bY - 2);
        if (yOverlap && statusAlign == 0 && ((int)bw + (modernHud ? 14 : 4) > bLeft)) {
          if (systemConfig.bleMode == MIDI_USB_ONLY) {
            snprintf(statusLine, sizeof(statusLine), "USB:HST %s",
                     isUsbHostMidiConnected() ? "Sync" : "Wait");
          } else if (systemConfig.bleMode == MIDI_USB_DEVICE) {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
            snprintf(statusLine, sizeof(statusLine), "USB:DAW%s",
                     tud_midi_mounted() ? " Rdy" : "");
#else
            snprintf(statusLine, sizeof(statusLine), "USB:DAW");
#endif
          } else {
            // Compact BLE status string (e.g. "BLE:CLI Scan" / "BLE:CLI Sync")
            const char *shortMode =
                bleConfigMode                             ? "EDIT"
                : systemConfig.bleMode == BLE_CLIENT_ONLY ? "CLI"
                : systemConfig.bleMode == BLE_SERVER_ONLY ? "SRV"
                                                          : "DUAL";
            const char *shortState = clientConnected ? "Sync" : "Scan";
            if (systemConfig.bleMode == BLE_SERVER_ONLY || bleConfigMode) {
              shortState = clientConnected ? "Sync" : "";
            }
            if (strlen(shortState) > 0) {
              snprintf(statusLine, sizeof(statusLine), "BLE:%s %s", shortMode, shortState);
            } else {
              snprintf(statusLine, sizeof(statusLine), "BLE:%s", shortMode);
            }
          }
          displayPtr->getTextBounds(statusLine, 0, 0, &bx, &by, &bw, &bh);
        }
      }
      int textH = (bh > 0) ? bh : 7;
      if (modernHud) {
        int pillW = bw + 10;
        int pillH = textH + 6;
        int pillX = (statusAlign == 0)   ? 2
                    : (statusAlign == 2) ? (w - pillW - 2)
                                         : (w - pillW) / 2;
        int pillY = statusLineY;
        displayPtr->fillRoundRect(pillX, pillY, pillW, pillH, 3, rgbTo565(16, 24, 32));
        displayPtr->drawRoundRect(pillX, pillY, pillW, pillH, 3, statusColor);
        drawStyledText(statusLine, pillX + (pillW - bw) / 2, pillY + (pillH - textH) / 2, statusColor);
      } else {
        int statusX = (statusAlign == 0)   ? 0
                      : (statusAlign == 2) ? (w - bw)
                                           : (w - bw) / 2;
        drawStyledText(statusLine, statusX, statusLineY, statusColor);
      }
    }
  }

  // Reset font to default 5x7 for icons and subsequent screens
  displayPtr->setFont(NULL);

  // Battery indicator (v1.5 / v1.6) - configurable position, scale, and % readout
  if (oledConfig.main.showBattery && systemConfig.batteryAdcPin > 0) {
    updateBatteryLevel();
    int battX = oledConfig.main.batteryX;
    int battY = oledConfig.main.batteryY;
    int battScaleFlags = oledConfig.main.batteryScale;
    if ((battScaleFlags & 0x07) < 1)
      battScaleFlags = (battScaleFlags & 0x10) | 1;
    drawBatteryIcon(battX, battY, battScaleFlags);
  }

  flushDisplay();
}

// Partial update for analog color strips only (no flicker)
// Only redraws the color strip areas for analog inputs, not the entire screen
void updateAnalogColorStrips() {
  if (displayPtr == nullptr)
    return;
  if (oledConfig.type != TFT_128X128 && oledConfig.type != TFT_128X160)
    return;
  if (!oledConfig.main.showColorStrips)
    return;
  if (oledConfig.rotation == 1 || oledConfig.rotation == 3)
    return; // Vertical rotation omits horizontal color strips

  // Use live rotated dimensions and exact drawRowItem() geometry so Pill Mode & Classic Mode match 1:1
  int w = displayPtr->width();
  int h = displayPtr->height();
  uint8_t fontStyle = oledConfig.main.fontStyle;
  int labelSize = oledConfig.main.labelSize > 0 ? oledConfig.main.labelSize : 1;
  int stripH = oledConfig.main.colorStripHeight > 0
                   ? oledConfig.main.colorStripHeight
                   : 4;
  int topRowY = oledConfig.main.topRowY;
  int bottomRowY = oledConfig.main.bottomRowY;
  bool isPillMode = (oledConfig.main.stripStyle == 1);

  auto redrawAnalogRow = [&](const char *rowMapStr, int rowY, bool isTopRow) {
    char tempMap[34];
    strncpy(tempMap, rowMapStr, 33);
    tempMap[33] = '\0';
    int itemCount = 0;
    for (char *p = tempMap; *p; p++) {
      if (*p == ',')
        itemCount++;
    }
    if (strlen(tempMap) > 0)
      itemCount++;
    if (itemCount <= 0)
      return;

    int dynColWidth = w / itemCount;
    int dynMaxChars = rowLabelMaxChars(fontStyle, itemCount);
    int maxStripW = dynColWidth - 2;

    char *saveptr = NULL;
    char *token = strtok_r(tempMap, ",", &saveptr);
    int i = 0;
    while (token != NULL) {
      if (token[0] == 'A' || token[0] == 'a') {
        int ainIdx = atoi(&token[1]) - 1;
        if (ainIdx >= 0 && ainIdx < MAX_ANALOG_INPUTS &&
            analogInputs[ainIdx].enabled) {
          char label[11];
          getInputLabel(label, sizeof(label), token, dynMaxChars);
          applyConfiguredFont(fontStyle, 0, labelSize);
          int16_t bx, by;
          uint16_t bw, bh;
          displayPtr->getTextBounds(label, 0, 0, &bx, &by, &bw, &bh);
          int textH = (bh > 0) ? bh : (labelSize * 7);

          int colStart = i * dynColWidth;
          int stripX = isPillMode ? (colStart + 1) : colStart;
          int stripY = 0;
          if (isPillMode) {
            int pillH = textH + 6;
            int pillY = rowY;
            if (!isTopRow && (pillY + pillH > h)) {
              pillY = h - pillH;
            }
            stripY = isTopRow ? (pillY + pillH) : (pillY - stripH - 1);
          } else {
            stripY = isTopRow ? (rowY + textH + 2) : (rowY - stripH - 2);
          }
          if (stripY < 0)
            stripY = 0;

          uint8_t *rgb = analogInputs[ainIdx].rgb;
          uint16_t color = rgbTo565(rgb[0], rgb[1], rgb[2]);
          float percent =
              constrain(analogInputs[ainIdx].smoothedValue / 4095.0f, 0.0f, 1.0f);
          int stripW = (int)(maxStripW * percent);
          if (stripW < 1 && percent > 0.01f)
            stripW = 1;

          displayPtr->fillRect(stripX, stripY, maxStripW, stripH, ST7735_BLACK);
          if (stripW > 0) {
            displayPtr->fillRect(stripX, stripY, stripW, stripH, color);
          }
        }
      }
      token = strtok_r(NULL, ",", &saveptr);
      i++;
    }
  };

  if (oledConfig.main.showTopRow) {
    redrawAnalogRow(oledConfig.main.topRowMap, topRowY, true);
  }
  if (oledConfig.main.showBottomRow) {
    redrawAnalogRow(oledConfig.main.bottomRowMap, bottomRowY, false);
  }
  displayPtr->setFont(NULL);
}

void displayTapTempoMode() {
  if (displayPtr == nullptr || oledConfig.type == OLED_NONE)
    return;
  clearDisplayBuffer();
  displayPtr->setTextColor(DISPLAY_WHITE);

  // Get layout config from oledConfig.tap
  uint8_t labelSize = oledConfig.tap.labelSize;
  uint8_t bpmSize = oledConfig.tap.titleSize;
  uint8_t patternSize = oledConfig.tap.statusSize;
  uint8_t topRowY = oledConfig.tap.topRowY;
  uint8_t bpmY = oledConfig.tap.titleY;
  uint8_t patternY = oledConfig.tap.statusY;
  uint8_t bottomRowY = oledConfig.tap.bottomRowY;

  // For 128x32, adjust Y positions if needed
  if (oledConfig.type == OLED_128X32) {
    if (bpmY > 8)
      bpmY = 8;
    if (patternY > 20)
      patternY = 20;
    if (bottomRowY > 24)
      bottomRowY = 24;
  }

  bool isTft = (oledConfig.type == TFT_128X128 || oledConfig.type == TFT_128X160);
  bool hud = isTft && oledConfig.main.modernHud;
  uint8_t fs = oledConfig.main.fontStyle;
  int w = displayPtr->width();
  int h = displayPtr->height();
  if (labelSize < 1) labelSize = 1;
  if (bpmSize < 1) bpmSize = 1;
  if (patternSize < 1) patternSize = 1;

  // TFT fallback: if the stored layout is still the 128x64 default (never
  // customised for TFT), use the TFT layout. The editor applies the exact same
  // rule (and writes these values when you switch to TFT), so preview == device.
  if (isTft && bottomRowY <= 64 && bpmY <= 40 && patternY <= 64) {
    bool tall = (oledConfig.type == TFT_128X160);
    topRowY = 4;
    bpmY = tall ? 40 : 30;
    patternY = tall ? 104 : 84;
    bottomRowY = tall ? 144 : 112;
  }

  int16_t bx, by;
  uint16_t bw, bh;

  // Corner action label: classic text, or Studio HUD pill on TFT
  auto drawCorner = [&](const char *text, bool right, int y, bool bottom,
                        uint16_t accent, bool filled) {
    applyConfiguredFont(fs, 0, labelSize);
    displayPtr->getTextBounds(text, 0, 0, &bx, &by, &bw, &bh);
    int textH = (bh > 0) ? bh : labelSize * 7;
    if (hud) {
      int pillW = bw + 10;
      int pillH = textH + 6;
      int px = right ? (w - pillW - 2) : 2;
      int py = y;
      if (bottom && py + pillH > h) py = h - pillH;
      if (filled) {
        displayPtr->fillRoundRect(px, py, pillW, pillH, 3, accent);
      } else {
        displayPtr->fillRoundRect(px, py, pillW, pillH, 3, rgbTo565(20, 23, 34));
        displayPtr->drawRoundRect(px, py, pillW, pillH, 3, accent);
      }
      drawStyledText(text, px + (pillW - (int)bw) / 2, py + (pillH - textH) / 2,
                     filled ? ST7735_BLACK : rgbTo565(220, 230, 242));
    } else {
      drawStyledText(text, right ? (w - (int)bw - 2) : 0, y, DISPLAY_WHITE);
    }
  };

  uint16_t violet = rgbTo565(140, 129, 223);
  uint16_t amber = rgbTo565(245, 158, 11);
  uint16_t cyan = rgbTo565(143, 253, 255);

  // Top row: NEXT (left) and LOCK indicator (right)
  drawCorner("NEXT", false, topRowY, false, violet, false);
  drawCorner(tapModeLocked ? "LOCKED" : "LOCK", true, topRowY, false, amber,
             tapModeLocked);

  // Hero BPM - centered, uses the configured font family (role 5)
  char bpmStr[8];
  snprintf(bpmStr, sizeof(bpmStr), "%.1f", currentBPM);
  applyConfiguredFont(fs, 5, bpmSize);
  displayPtr->getTextBounds(bpmStr, 0, 0, &bx, &by, &bw, &bh);
  int heroH = (bh > 0) ? bh : bpmSize * 7;
  if (hud) {
    int cardW = min(w - 8, (int)bw + 24);
    int cardH = heroH + 18;
    int cardX = (w - cardW) / 2;
    int cardY = bpmY;
    if (cardY + cardH > h) cardY = h - cardH;
    displayPtr->fillRoundRect(cardX, cardY, cardW, cardH, 6, rgbTo565(18, 21, 32));
    displayPtr->drawRoundRect(cardX, cardY, cardW, cardH, 6, rgbTo565(56, 62, 92));
    // Beat dot (top-left) + "BPM" tag (top-right), classic 5x7 font
    displayPtr->fillCircle(cardX + 8, cardY + 6, 2,
                           tapBlinkState ? rgbTo565(34, 197, 94) : rgbTo565(34, 90, 60));
    displayPtr->setFont(NULL);
    displayPtr->setTextSize(1);
    displayPtr->setTextColor(cyan);
    displayPtr->setCursor(cardX + cardW - 22, cardY + 3);
    displayPtr->print("BPM");
    applyConfiguredFont(fs, 5, bpmSize);
    drawStyledText(bpmStr, (w - (int)bw) / 2, cardY + 12, ST7735_WHITE);
  } else {
    drawStyledText(bpmStr, (w - (int)bw) / 2, bpmY, DISPLAY_WHITE);
  }

  // Pattern (left) and delay time (right)
  float finalDelayMs =
      (60000.0 / currentBPM) * rhythmMultipliers[rhythmPattern];
  char patStr[24];
  snprintf(patStr, sizeof(patStr), "Pattern: %s", rhythmNames[rhythmPattern]);
  char delayStr[12];
  snprintf(delayStr, sizeof(delayStr), "%dms", (int)finalDelayMs);
  applyConfiguredFont(fs, 3, patternSize);
  drawStyledText(patStr, hud ? 4 : 0, patternY, DISPLAY_WHITE);
  displayPtr->getTextBounds(delayStr, 0, 0, &bx, &by, &bw, &bh);
  drawStyledText(delayStr, w - (int)bw - (hud ? 4 : 2), patternY,
                 hud ? cyan : DISPLAY_WHITE);

  // Bottom row: PREV (left) and TAP (right) - skip on 128x32 if no room
  if (oledConfig.type != OLED_128X32 || bottomRowY < 30) {
    drawCorner("PREV", false, bottomRowY, true, violet, false);
    drawCorner("TAP", true, bottomRowY, true, cyan, tapBlinkState);
  }

  displayPtr->setFont(NULL);
  displayPtr->setTextSize(1);
  flushDisplay();
}

void displayButtonName() {
  if (displayPtr == nullptr || oledConfig.type == OLED_NONE)
    return;
  clearDisplayBuffer();

  // Get layout config from oledConfig.overlay (unified with menu "Name Font
  // Size")
  uint8_t textSize = oledConfig.overlay.titleSize > 0
                         ? oledConfig.overlay.titleSize
                         : 2; // Default to 2 if not set
  int screenHeight = (oledConfig.type == TFT_128X128)   ? 128
                     : (oledConfig.type == TFT_128X160) ? 160
                     : (oledConfig.type == OLED_128X32) ? 32
                                                        : 64;
  bool isTft = (oledConfig.type == TFT_128X128 || oledConfig.type == TFT_128X160);

  applyConfiguredFont(oledConfig.main.fontStyle, 4, textSize);
  int16_t x1, y1;
  uint16_t w, h;
  displayPtr->getTextBounds(buttonNameToShow, 0, 0, &x1, &y1, &w, &h);

  if (isTft && oledConfig.main.modernHud) {
    int cardW = min((int)SCREEN_WIDTH - 8, (int)w + 20);
    int cardH = min(screenHeight - 16, (int)h + 18);
    int cardX = (SCREEN_WIDTH - cardW) / 2;
    int cardY = (screenHeight - cardH) / 2;
    displayPtr->fillRoundRect(cardX, cardY, cardW, cardH, 6, rgbTo565(22, 26, 40));
    displayPtr->drawRoundRect(cardX, cardY, cardW, cardH, 6, rgbTo565(140, 129, 223));
  }

  drawStyledText(buttonNameToShow, (SCREEN_WIDTH - w) / 2,
                 (screenHeight - h) / 2, DISPLAY_WHITE);
  displayPtr->setFont(NULL);
  displayPtr->setTextSize(1);
  flushDisplay();
}

void displayMenu() {
  if (displayPtr == nullptr || oledConfig.type == OLED_NONE)
    return;
  clearDisplayBuffer();
  displayPtr->setTextColor(DISPLAY_WHITE);

  // Get layout config from oledConfig.menu
  uint8_t headerSize =
      oledConfig.menu.titleSize > 0 ? oledConfig.menu.titleSize : 1;
  uint8_t itemSize =
      oledConfig.menu.labelSize > 0 ? oledConfig.menu.labelSize : 1;
  uint8_t headerY = oledConfig.menu.topRowY;
  uint8_t itemStartY = oledConfig.menu.titleY > 0 ? oledConfig.menu.titleY : 14;
  bool menuIsTft = (oledConfig.type == TFT_128X128 || oledConfig.type == TFT_128X160);
  int menuScreenH = displayPtr->height();
  // Same spacing formula as the editor preview: itemSize*8 + (TFT ? 4 : 2)
  int lineHeight = itemSize * 8 + (menuIsTft ? 4 : 2);

  // Adjust for 128x32 to fit items below header without clipping
  if (oledConfig.type == OLED_128X32) {
    itemStartY = 9; // Start just below header (header ends ~8px)
    lineHeight = 8; // 8px per line means items at Y=9, 17, 25 (all fit in 32px)
  }

  int maxVisibleItems = (menuScreenH - itemStartY) / lineHeight;
  if (maxVisibleItems < 1)
    maxVisibleItems = 1;

  displayPtr->setFont(NULL);
  displayPtr->setTextSize(itemSize);

  // Build menu items dynamically to show status
  char menuItems[15][25]; // Array to hold menu item strings
  strncpy(menuItems[0], "Save and Exit", 25);
  strncpy(menuItems[1], "Exit without Saving", 25);
  snprintf(menuItems[2], 25, "Wi-Fi LoadCfg (%s)", isWifiOn ? "ON" : "OFF");
  snprintf(menuItems[3], 25, "BT SerialEdit (%s)", isBtSerialOn ? "ON" : "OFF");
  strncpy(menuItems[4], "LED Bright (On)", 25);
  strncpy(menuItems[5], "LED Bright (Dim)", 25);
  strncpy(menuItems[6], "Pad Debounce", 25);
  strncpy(menuItems[7], "Clear BLE Bonds", 25);
  strncpy(menuItems[8], "Reboot", 25);
  strncpy(menuItems[9], "Factory Reset", 25);
  strncpy(menuItems[10], "Name Font Size", 25);
  snprintf(menuItems[11], 25, "Wifi %s at Boot",
           systemConfig.wifiOnAtBoot ? "ON" : "OFF");
  // MIDI Mode display - includes USB Host & USB DAW options for ESP32-S3, EDIT for config mode
  const char *midiModeStr = bleConfigMode                               ? "EDIT"
                            : systemConfig.bleMode == MIDI_USB_ONLY     ? "USB HOST"
                            : systemConfig.bleMode == MIDI_USB_DEVICE   ? "USB DAW"
                            : systemConfig.bleMode == BLE_CLIENT_ONLY   ? "CLIENT"
                            : systemConfig.bleMode == BLE_DUAL_MODE     ? "DUAL"
                                                                        : "SERVER";
  snprintf(menuItems[12], 25, "MIDI Mode: %s", midiModeStr);
  snprintf(menuItems[13], 25, "Analog Debug %s",
           systemConfig.debugAnalogIn ? "ON" : "OFF");
  strncpy(menuItems[14], "Edit Commands", 25);

  int numMenuItems = 15;

  if (!factoryResetConfirm) {
    displayPtr->setTextSize(headerSize);
    displayPtr->setCursor(0, headerY);
    displayPtr->printf("-- Menu CHOCOTONE --");
    displayPtr->setTextSize(itemSize);
  }

  if (factoryResetConfirm) {
    // Factory Reset confirmation submenu
    displayPtr->setCursor(0, 0);
    displayPtr->printf("-- WARNING! --");
    displayPtr->setCursor(0, 14);
    displayPtr->print("Clear all settings?");
    displayPtr->setCursor(0, 28);
    displayPtr->print("This cannot be undone!");

    // Show Yes/No options
    displayPtr->setCursor(10, 46);
    if (editingValue == 0) {
      displayPtr->print("> Yes, Reset");
    } else {
      displayPtr->print("  Yes, Reset");
    }
    displayPtr->setCursor(10, 56);
    if (editingValue == 1) {
      displayPtr->print("> No, Go Back");
    } else {
      displayPtr->print("  No, Go Back");
    }
  } else if (inSubMenu) {
    displayPtr->setCursor(10, 20);
    displayPtr->printf("Editing: %s", menuItems[menuSelection]);
    displayPtr->setTextSize(2);
    char valueStr[10];
    snprintf(valueStr, sizeof(valueStr), "%d", editingValue);
    int16_t x1, y1;
    uint16_t w, h;
    displayPtr->getTextBounds(valueStr, 0, 0, &x1, &y1, &w, &h);
    displayPtr->setCursor((SCREEN_WIDTH - w) / 2, 40);
    displayPtr->print(valueStr);
    displayPtr->setTextSize(1);
  } else {
    // Show menu items with scrolling
    int lineOffset = menuSelection - (maxVisibleItems / 2);
    if (lineOffset < 0)
      lineOffset = 0;
    if (lineOffset > numMenuItems - maxVisibleItems)
      lineOffset = numMenuItems - maxVisibleItems;

    for (int i = 0; i < numMenuItems; i++) {
      int displayLine = i - lineOffset;
      if (displayLine >= 0 && displayLine < maxVisibleItems) {
        displayPtr->setCursor(0, itemStartY + (displayLine * lineHeight));
        if (i == menuSelection) {
          displayPtr->print("> ");
        } else {
          displayPtr->print("  ");
        }
        displayPtr->print(menuItems[i]);
      }
    }
  }
  flushDisplay();
}

// ============================================================================
// EDIT COMMANDS SUBMENU (v1.5)
// On-device action editor for buttons and analog inputs
// ============================================================================

// Helper: Short name for MidiCommandType
static const char *getTypeName(MidiCommandType t) {
  switch (t) {
  case MIDI_OFF:
    return "OFF";
  case NOTE_MOMENTARY:
    return "NtMom";
  case NOTE_ON:
    return "NtOn";
  case NOTE_OFF:
    return "NtOff";
  case CC:
    return "CC";
  case PC:
    return "PC";
  case SYSEX:
    return "SysEx";
  case SYSEX_SCROLL:
    return "SxScr";
  case TAP_TEMPO:
    return "Tap";
  case PRESET_UP:
    return "Pre+";
  case PRESET_DOWN:
    return "Pre-";
  case PRESET_1:
    return "Pre1";
  case PRESET_2:
    return "Pre2";
  case PRESET_3:
    return "Pre3";
  case PRESET_4:
    return "Pre4";
  case CLEAR_BLE_BONDS:
    return "ClrBL";
  case WIFI_TOGGLE:
    return "WiFi";
  case MENU_TOGGLE:
    return "Menu";
  case MENU_UP:
    return "MnUp";
  case MENU_DOWN:
    return "MnDn";
  case MENU_ENTER:
    return "MnOk";
  default:
    return "?";
  }
}

// Helper: Short name for ActionType
static const char *getActionName(ActionType a) {
  switch (a) {
  case ACTION_NONE:
    return "NONE";
  case ACTION_PRESS:
    return "PRESS";
  case ACTION_2ND_PRESS:
    return "2PRESS";
  case ACTION_RELEASE:
    return "REL";
  case ACTION_2ND_RELEASE:
    return "2REL";
  case ACTION_LONG_PRESS:
    return "LONG";
  case ACTION_2ND_LONG_PRESS:
    return "2LONG";
  case ACTION_DOUBLE_TAP:
    return "DTAP";
  case ACTION_COMBO:
    return "COMBO";
  case ACTION_NO_ACTION:
    return "NONE";
  default:
    return "?";
  }
}

static const char *getSysexParamName(uint8_t id) {
  switch ((SysexScrollParamId)id) {
  case SYSEX_PARAM_PITCH_HIGH:
    return "PitchHi";
  case SYSEX_PARAM_DRV_GAIN:
    return "DrvGain";
  case SYSEX_PARAM_DLY_FBK:
    return "DlyFbk";
  case SYSEX_PARAM_FX1_RATE:
    return "Fx1Rate";
  case SYSEX_PARAM_RVB_MIX:
    return "RvbMix";
  case SYSEX_PARAM_AMP_GAIN:
    return "AmpGain";
  case SYSEX_PARAM_PITCH_LOW:
    return "PitchLo";
  default:
    return "None";
  }
}

// HSV to RGB conversion (H: 0-360, S: 0-100, V: 0-100)
void hsvToRgb(int h, int s, int v, uint8_t *r, uint8_t *g, uint8_t *b) {
  float fH = h / 60.0f;
  float fS = s / 100.0f;
  float fV = v / 100.0f;
  int i = (int)fH;
  float f = fH - i;
  float p = fV * (1.0f - fS);
  float q = fV * (1.0f - fS * f);
  float t = fV * (1.0f - fS * (1.0f - f));
  float rr, gg, bb;
  switch (i % 6) {
  case 0:
    rr = fV;
    gg = t;
    bb = p;
    break;
  case 1:
    rr = q;
    gg = fV;
    bb = p;
    break;
  case 2:
    rr = p;
    gg = fV;
    bb = t;
    break;
  case 3:
    rr = p;
    gg = q;
    bb = fV;
    break;
  case 4:
    rr = t;
    gg = p;
    bb = fV;
    break;
  default:
    rr = fV;
    gg = p;
    bb = q;
    break;
  }
  *r = (uint8_t)(rr * 255);
  *g = (uint8_t)(gg * 255);
  *b = (uint8_t)(bb * 255);
}

// RGB to HSV conversion
void rgbToHsv(uint8_t r, uint8_t g, uint8_t b, int *h, int *s, int *v) {
  float rr = r / 255.0f, gg = g / 255.0f, bb = b / 255.0f;
  float maxC = max(rr, max(gg, bb));
  float minC = min(rr, min(gg, bb));
  float delta = maxC - minC;
  *v = (int)(maxC * 100);
  *s = (maxC > 0) ? (int)(delta / maxC * 100) : 0;
  if (delta == 0) {
    *h = 0;
    return;
  }
  float hue;
  if (maxC == rr)
    hue = 60.0f * fmod((gg - bb) / delta, 6.0f);
  else if (maxC == gg)
    hue = 60.0f * ((bb - rr) / delta + 2.0f);
  else
    hue = 60.0f * ((rr - gg) / delta + 4.0f);
  if (hue < 0)
    hue += 360;
  *h = (int)hue;
}

void displayEditMenu() {
  if (displayPtr == nullptr || oledConfig.type == OLED_NONE)
    return;
  clearDisplayBuffer();
  displayPtr->setTextColor(DISPLAY_WHITE);
  displayPtr->setTextSize(1);

  int lineHeight = (oledConfig.type == OLED_128X32) ? 8 : 10;
  if (oledConfig.type == TFT_128X128 || oledConfig.type == TFT_128X160)
    lineHeight = 12;
  int maxVisible = (oledConfig.type == OLED_128X32)   ? 3
                   : (oledConfig.type == TFT_128X128) ? 9
                   : (oledConfig.type == TFT_128X160) ? 11
                                                      : 5;
  int headerY = 3;
  int itemStartY = (oledConfig.type == OLED_128X32) ? 12 : 17;
  if (oledConfig.type == TFT_128X128 || oledConfig.type == TFT_128X160)
    itemStartY = 19;

  switch (editMenuState) {

  case EDIT_ROOT: {
    // Center the title
    char title[] = "-- Edit Commands --";
    int16_t x1, y1;
    uint16_t tw, th;
    displayPtr->getTextBounds(title, 0, 0, &x1, &y1, &tw, &th);
    displayPtr->setCursor((SCREEN_WIDTH - tw) / 2, headerY);
    displayPtr->print(title);
    const char *items[] = {"Buttons", "Analog Inputs", "<< Back"};
    for (int i = 0; i < 3; i++) {
      displayPtr->setCursor(0, itemStartY + i * lineHeight);
      displayPtr->print(i == editSubSelection ? "> " : "  ");
      displayPtr->print(items[i]);
    }
    break;
  }

  case EDIT_BTN_LISTEN: {
    char title[] = "-- Select Button --";
    int16_t x1, y1;
    uint16_t tw, th;
    displayPtr->getTextBounds(title, 0, 0, &x1, &y1, &tw, &th);
    displayPtr->setCursor((SCREEN_WIDTH - tw) / 2, headerY);
    displayPtr->print(title);
    displayPtr->setCursor(0, itemStartY);
    displayPtr->print("Press any button...");
    displayPtr->setCursor(0, itemStartY + lineHeight * 2);
    displayPtr->print("> << Back");
    break;
  }

  case EDIT_BTN_ACTIONS: {
    ButtonConfig &btn = buttonConfigs[currentPreset][editBtnIndex];
    // Centered title
    char title[30];
    snprintf(title, sizeof(title), "BTN %d: %s", editBtnIndex + 1, btn.name);
    int16_t x1, y1;
    uint16_t tw, th;
    displayPtr->getTextBounds(title, 0, 0, &x1, &y1, &tw, &th);
    displayPtr->setCursor((SCREEN_WIDTH - tw) / 2, headerY);
    displayPtr->print(title);

    // List action slots + Back
    int totalItems = btn.messageCount + 1; // +1 for Back
    int offset = editSubSelection - (maxVisible - 1) / 2;
    if (offset < 0)
      offset = 0;
    if (offset > totalItems - maxVisible)
      offset = totalItems - maxVisible;
    if (offset < 0)
      offset = 0;

    for (int vi = 0; vi < maxVisible && (vi + offset) < totalItems; vi++) {
      int idx = vi + offset;
      displayPtr->setCursor(0, itemStartY + vi * lineHeight);
      displayPtr->print(idx == editSubSelection ? "> " : "  ");
      if (idx < btn.messageCount) {
        ActionMessage &m = btn.messages[idx];
        // Show RGB color swatch (filled rectangle)
        int swatchX = SCREEN_WIDTH - 12;
        int swatchY = itemStartY + vi * lineHeight;
        uint16_t color565 = ((m.rgb[0] & 0xF8) << 8) |
                            ((m.rgb[1] & 0xFC) << 3) | (m.rgb[2] >> 3);
        displayPtr->fillRect(swatchX, swatchY, 10, lineHeight - 1, color565);
        displayPtr->printf("%s:%s Ch%d", getActionName(m.action),
                           getTypeName(m.type), m.channel);
      } else {
        displayPtr->print("<< Back");
      }
    }
    break;
  }

  case EDIT_BTN_FIELD: {
    ButtonConfig &btn = buttonConfigs[currentPreset][editBtnIndex];
    ActionMessage &m = btn.messages[editActionIndex];
    // Centered title
    char title[30];
    snprintf(title, sizeof(title), "%s %s", btn.name, getActionName(m.action));
    int16_t x1, y1;
    uint16_t tw, th;
    displayPtr->getTextBounds(title, 0, 0, &x1, &y1, &tw, &th);
    displayPtr->setCursor((SCREEN_WIDTH - tw) / 2, headerY);
    displayPtr->print(title);

    // Fields: Type, Channel, Data1, Data2, H, S, V, Back
    int fieldCount = 8;
    for (int i = 0; i < fieldCount; i++) {
      int dispIdx = i;
      // Scrolling if needed
      int lineOff = editFieldIndex - (maxVisible - 1) / 2;
      if (lineOff < 0)
        lineOff = 0;
      if (lineOff > fieldCount - maxVisible)
        lineOff = fieldCount - maxVisible;
      if (lineOff < 0)
        lineOff = 0;
      if (i < lineOff || i >= lineOff + maxVisible)
        continue;
      int row = i - lineOff;

      displayPtr->setCursor(0, itemStartY + row * lineHeight);
      displayPtr->print(i == editFieldIndex ? "> " : "  ");
      if (i == 0) {
        displayPtr->printf("Type: %s", getTypeName(m.type));
      } else if (i == 1) {
        displayPtr->printf("Channel: %d", m.channel);
      } else if (i == 2) {
        displayPtr->printf("Data1: %d", m.data1);
      } else if (i == 3) {
        displayPtr->printf("Data2: %d", m.data2);
      } else if (i == 4) {
        int h, s, v;
        rgbToHsv(m.rgb[0], m.rgb[1], m.rgb[2], &h, &s, &v);
        displayPtr->printf("Hue: %d", h);
      } else if (i == 5) {
        int h, s, v;
        rgbToHsv(m.rgb[0], m.rgb[1], m.rgb[2], &h, &s, &v);
        displayPtr->printf("Sat: %d%%", s);
      } else if (i == 6) {
        int h, s, v;
        rgbToHsv(m.rgb[0], m.rgb[1], m.rgb[2], &h, &s, &v);
        displayPtr->printf("Val: %d%%", v);
      } else {
        displayPtr->print("<< Back");
      }
    }

    // Show color preview swatch
    uint16_t previewColor =
        ((m.rgb[0] & 0xF8) << 8) | ((m.rgb[1] & 0xFC) << 3) | (m.rgb[2] >> 3);
    displayPtr->fillRect(SCREEN_WIDTH - 14, headerY, 12, 10, previewColor);

    // Show editing indicator with large value
    if (inSubMenu && editFieldIndex < 7) {
      displayPtr->setTextSize(2);
      char val[10];
      if (editFieldIndex == 0)
        snprintf(val, sizeof(val), "%s",
                 getTypeName((MidiCommandType)editingValue));
      else
        snprintf(val, sizeof(val), "%d", editingValue);
      int16_t vx1, vy1;
      uint16_t vw, vh;
      displayPtr->getTextBounds(val, 0, 0, &vx1, &vy1, &vw, &vh);
      int editY = itemStartY + min(fieldCount, maxVisible) * lineHeight + 2;
      displayPtr->setCursor((SCREEN_WIDTH - vw) / 2, editY);
      displayPtr->print(val);
      displayPtr->setTextSize(1);
    }
    break;
  }

  case EDIT_AIN_LIST: {
    char title[] = "-- Analog Inputs --";
    int16_t x1, y1;
    uint16_t tw, th;
    displayPtr->getTextBounds(title, 0, 0, &x1, &y1, &tw, &th);
    displayPtr->setCursor((SCREEN_WIDTH - tw) / 2, headerY);
    displayPtr->print(title);

    int ainCount = systemConfig.analogInputCount;
    int totalItems = ainCount + 1; // +1 for Back
    int offset = editSubSelection - (maxVisible - 1) / 2;
    if (offset < 0)
      offset = 0;
    if (offset > totalItems - maxVisible)
      offset = totalItems - maxVisible;
    if (offset < 0)
      offset = 0;

    for (int vi = 0; vi < maxVisible && (vi + offset) < totalItems; vi++) {
      int idx = vi + offset;
      displayPtr->setCursor(0, itemStartY + vi * lineHeight);
      displayPtr->print(idx == editSubSelection ? "> " : "  ");
      if (idx < ainCount) {
        AnalogInputConfig &ain = analogInputs[idx];
        // Show name + ON/OFF + type info
        if (!ain.enabled) {
          displayPtr->printf("%s OFF", ain.name);
        } else if (ain.messageCount > 0 &&
                   ain.messages[0].type == SYSEX_SCROLL) {
          displayPtr->printf("%s %s", ain.name,
                             getSysexParamName(ain.messages[0].data1));
        } else if (ain.messageCount > 0) {
          displayPtr->printf("%s %s", ain.name,
                             getTypeName(ain.messages[0].type));
        } else {
          displayPtr->printf("%s ON", ain.name);
        }
      } else {
        displayPtr->print("<< Back");
      }
    }
    break;
  }

  case EDIT_AIN_DETAIL: {
    AnalogInputConfig &ain = analogInputs[editAinIndex];
    // Centered title
    char title[30];
    snprintf(title, sizeof(title), "-- %s --", ain.name);
    int16_t x1, y1;
    uint16_t tw, th;
    displayPtr->getTextBounds(title, 0, 0, &x1, &y1, &tw, &th);
    displayPtr->setCursor((SCREEN_WIDTH - tw) / 2, headerY);
    displayPtr->print(title);

    // Items: Enabled, then each action (with sysex info), then Back
    int totalItems = 1 + ain.messageCount + 1; // enabled + actions + back
    int offset = editSubSelection - (maxVisible - 1) / 2;
    if (offset < 0)
      offset = 0;
    if (offset > totalItems - maxVisible)
      offset = totalItems - maxVisible;
    if (offset < 0)
      offset = 0;

    for (int vi = 0; vi < maxVisible && (vi + offset) < totalItems; vi++) {
      int i = vi + offset;
      displayPtr->setCursor(0, itemStartY + vi * lineHeight);
      displayPtr->print(i == editSubSelection ? "> " : "  ");
      if (i == 0) {
        displayPtr->printf("Enabled: %s", ain.enabled ? "ON" : "OFF");
      } else if (i <= ain.messageCount) {
        ActionMessage &m = ain.messages[i - 1];
        if (m.type == SYSEX_SCROLL) {
          displayPtr->printf("SxScr:%s %d-%d", getSysexParamName(m.data1),
                             m.minOut, m.maxOut);
        } else {
          displayPtr->printf("%s Ch%d #%d", getTypeName(m.type), m.channel,
                             m.data1);
        }
      } else {
        displayPtr->print("<< Back");
      }
    }
    break;
  }

  case EDIT_AIN_FIELD: {
    AnalogInputConfig &ain = analogInputs[editAinIndex];
    ActionMessage &m = ain.messages[editActionIndex];
    // Centered title
    char title[30];
    snprintf(title, sizeof(title), "%s Action %d", ain.name,
             editActionIndex + 1);
    int16_t x1, y1;
    uint16_t tw, th;
    displayPtr->getTextBounds(title, 0, 0, &x1, &y1, &tw, &th);
    displayPtr->setCursor((SCREEN_WIDTH - tw) / 2, headerY);
    displayPtr->print(title);

    // SysEx Scroll: show Param, MinRange, MaxRange, Back
    // Others: Type, Channel, Data1, Data2, Back
    bool isSysexScroll = (m.type == SYSEX_SCROLL);
    int fieldCount = isSysexScroll ? 5 : 5;

    for (int i = 0; i < fieldCount; i++) {
      displayPtr->setCursor(0, itemStartY + i * lineHeight);
      displayPtr->print(i == editFieldIndex ? "> " : "  ");
      if (isSysexScroll) {
        if (i == 0)
          displayPtr->printf("Type: %s", getTypeName(m.type));
        else if (i == 1)
          displayPtr->printf("Param: %s", getSysexParamName(m.data1));
        else if (i == 2)
          displayPtr->printf("Min%%: %d", m.minOut);
        else if (i == 3)
          displayPtr->printf("Max%%: %d", m.maxOut);
        else
          displayPtr->print("<< Back");
      } else {
        if (i == 0)
          displayPtr->printf("Type: %s", getTypeName(m.type));
        else if (i == 1)
          displayPtr->printf("Channel: %d", m.channel);
        else if (i == 2)
          displayPtr->printf("Data1: %d", m.data1);
        else if (i == 3)
          displayPtr->printf("Data2: %d", m.data2);
        else
          displayPtr->print("<< Back");
      }
    }
    if (inSubMenu && editFieldIndex < fieldCount - 1) {
      displayPtr->setTextSize(2);
      char val[10];
      if (editFieldIndex == 0)
        snprintf(val, sizeof(val), "%s",
                 getTypeName((MidiCommandType)editingValue));
      else if (isSysexScroll && editFieldIndex == 1)
        snprintf(val, sizeof(val), "%s", getSysexParamName(editingValue));
      else
        snprintf(val, sizeof(val), "%d", editingValue);
      int16_t vx1, vy1;
      uint16_t vw, vh;
      displayPtr->getTextBounds(val, 0, 0, &vx1, &vy1, &vw, &vh);
      int editY = itemStartY + fieldCount * lineHeight + 2;
      displayPtr->setCursor((SCREEN_WIDTH - vw) / 2, editY);
      displayPtr->print(val);
      displayPtr->setTextSize(1);
    }
    break;
  }

  default:
    break;
  }
  flushDisplay();
}

// ============================================================================
// ANALOG DEBUG SCREEN (v1.5)
// Dedicated screen for viewing all analog input values
// Activated via menu "Analog Debug" or editor checkbox
// Press encoder button to exit back to menu
// ============================================================================
void displayAnalogDebug() {
  if (displayPtr == nullptr || oledConfig.type == OLED_NONE)
    return;
  clearDisplayBuffer();
  displayPtr->setTextColor(DISPLAY_WHITE);

  bool is32 = (oledConfig.type == OLED_128X32);
  bool is128 = (oledConfig.type == TFT_128X128);
  bool is160 = (oledConfig.type == TFT_128X160);

  // Header
  displayPtr->setTextSize(1);
  displayPtr->setCursor(0, 0);
  displayPtr->print("ANALOG DEBUG");

  // Show exit hint on right side
  displayPtr->setCursor(90, 0);
  displayPtr->print("[ENC]");

  // Count ONLY enabled inputs (not all inputs when debug mode is on)
  int enabledCount = 0;
  for (int i = 0; i < MAX_ANALOG_INPUTS; i++) {
    if (analogInputs[i].enabled) {
      enabledCount++;
    }
  }

  if (enabledCount == 0) {
    // No analog inputs enabled - show helpful message
    displayPtr->setCursor(0, is32 ? 12 : 20);
    displayPtr->print("Enable Analog Inputs");
    displayPtr->setCursor(0, is32 ? 22 : 32);
    displayPtr->print("in your Config Profile");
    flushDisplay();
    return;
  }

  // Compact grid layout to fit up to 16 values
  // 128x64: 2 columns, 8 rows (need smaller text or tighter spacing)
  // 128x32: 2 columns, 2 rows (limited)
  int cols = 2;
  int colWidth = SCREEN_WIDTH / cols; // 64 pixels per column
  int startY = 10;                    // Below header
  int lineHeight = is32 ? 10 : 7;     // Tighter for 128x64 to fit 8 rows
  int maxRows = is160 ? 16 : (is128 ? 12 : (is32 ? 2 : 8));

  int col = 0;
  int row = 0;
  int displayedCount = 0;

  for (int i = 0; i < MAX_ANALOG_INPUTS && displayedCount < (maxRows * cols);
       i++) {
    // Only show ENABLED analog inputs
    if (!analogInputs[i].enabled) {
      continue;
    }

    // Get raw ADC value (smoothed)
    int rawVal = (int)analogInputs[i].smoothedValue;

    // Format: "A1:0000" - always use index+1 for label
    char buf[12];
    snprintf(buf, sizeof(buf), "A%d:%04d", i + 1, rawVal);

    int x = col * colWidth;
    int y = startY + (row * lineHeight);

    displayPtr->setCursor(x, y);
    displayPtr->print(buf);

    displayedCount++;
    col++;
    if (col >= cols) {
      col = 0;
      row++;
    }
  }

  flushDisplay();
}

void updateLeds() {
  // USB MIDI MODES: LEDs are disabled on ESP32-S3 (RMT/USB hardware conflict)
  // strip.begin() was never called, so skip all LED processing
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  if (isUsbMode(systemConfig.bleMode)) {
    return; // LEDs disabled in USB MIDI modes
  }
#endif

  // WiFi-safe LED updates: use increased heap threshold and rate limiting
  // ESP32 RMT peripheral handles NeoPixel timing, but WiFi can still
  // interfere

  // Skip LED updates when heap is critically low
  // Threshold lowered for TFT+BLE configs which use more memory (~12KB typical)
  uint32_t heapThreshold = isWifiOn ? 8000U : 10000U;
  if (ESP.getFreeHeap() < heapThreshold) {
    static unsigned long lastHeapWarn = 0;
    if (millis() - lastHeapWarn > 5000) { // Only warn every 5 seconds
      Serial.printf("LED update skipped: heap %lu < %lu\n",
                    (unsigned long)ESP.getFreeHeap(),
                    (unsigned long)heapThreshold);
      lastHeapWarn = millis();
    }
    return; // Safety: prevent crash from memory pressure
  }

  // Rate limit: don't update LEDs more than every 50ms when WiFi is on
  // This gives WiFi stack time to process packets between LED updates
  static unsigned long lastLedUpdate = 0;
  if (isWifiOn && (millis() - lastLedUpdate < 50)) {
    return; // Throttle to prevent WiFi interference
  }
  lastLedUpdate = millis();

  bool needsUpdate = false;

  // Update tap tempo blink timing (non-blocking state machine)
  if (currentMode == 0 && currentBPM > 0) {
    // Calculate the FINAL delay ms (with rhythm pattern applied) - same as
    // sent to SPM
    float finalDelayMs =
        (60000.0 / currentBPM) * rhythmMultipliers[rhythmPattern];
    unsigned long blinkInterval = (unsigned long)finalDelayMs;
    unsigned long now = millis();

    // State machine: OFF -> ON (at beat) -> OFF (after 50ms flash)
    if (tapBlinkState && (now - lastTapBlinkTime >= 50)) {
      tapBlinkState = false;
    } else if (!tapBlinkState && (now - lastTapBlinkTime >= blinkInterval)) {
      tapBlinkState = true;
      lastTapBlinkTime = now;
    }
  } else {
    tapBlinkState = false;
  }

  // LEDs per button - determines single LED mode (with mapping) vs strip mode
  // (sequential)
  uint8_t lpb = systemConfig.ledsPerButton;
  if (lpb < 1)
    lpb = 1; // Safety minimum

  for (int i = 0; i < systemConfig.buttonCount; i++) {
    const ButtonConfig &config = buttonConfigs[currentPreset][i];

    // Safety: bounds check messageCount to prevent garbage data crashes
    uint8_t safeMessageCount = config.messageCount;
    if (safeMessageCount > MAX_ACTIONS_PER_BUTTON)
      safeMessageCount = 0;

    // Find the active message (PRESS or 2ND_PRESS based on toggle state)
    const ActionMessage *msg = nullptr;
    ActionType targetAction =
        config.isAlternate ? ACTION_2ND_PRESS : ACTION_PRESS;
    for (int m = 0; m < safeMessageCount; m++) {
      if (config.messages[m].action == targetAction) {
        msg = &config.messages[m];
        break;
      }
    }
    // Fallback to first message if target action not found
    if (!msg && safeMessageCount > 0) {
      msg = &config.messages[0];
    }

    // TAP_TEMPO buttons use blink state, others use normal brightness
    bool isTapTempo = (msg && msg->type == TAP_TEMPO);
    int brightness;

    if (isTapTempo && tapBlinkState) {
      brightness = ledBrightnessTap; // Use configured brightness during flash
    } else if (isTapTempo) {
      // v1.5.5: TAP_TEMPO buttons always show at dim state when not blinking
      // This ensures they're visible even when not in tap tempo mode
      brightness = ledBrightnessDim > 0 ? ledBrightnessDim : 30;
    } else {
      // Determine LED active state based on preset LED mode
      bool ledActive;
      PresetLedMode presetMode = presetLedModes[currentPreset];
      int8_t selectedBtn = presetSelectionState[currentPreset];

      if (presetMode == PRESET_LED_SELECTION) {
        // All buttons in selection mode - selected button is ON
        ledActive = (i == selectedBtn);
      } else if (presetMode == PRESET_LED_HYBRID && config.inSelectionGroup) {
        // This button is in selection group - check if it's the selected one
        ledActive = (i == selectedBtn);
      } else {
        // Normal mode or Hybrid non-selection button - use existing
        // Toggle/Momentary logic
        if (config.ledMode == LED_TOGGLE) {
          ledActive = ledToggleState[i]; // Use toggle state (persistent)
        } else {
          ledActive =
              buttonPinActive[i]; // Use physical press state (momentary)
        }
      }
      brightness = ledActive ? ledBrightnessOn : ledBrightnessDim;
    }

    // Get RGB from message (default to dim purple if no message)
    int r = msg ? (msg->rgb[0] * brightness) / 255 : 0;
    int g = msg ? (msg->rgb[1] * brightness) / 255 : 0;
    int b = msg ? (msg->rgb[2] * brightness) / 255 : 0;

    uint32_t newColor = strip.Color(r, g, b);

    if (lpb == 1) {
      // SINGLE LED MODE: Use systemConfig.ledMap for backward compatibility
      // ledMap remaps button index to physical LED index
      if (isTapTempo || newColor != lastLedColors[i]) {
        strip.setPixelColor(systemConfig.ledMap[i], newColor);
        lastLedColors[i] = newColor;
        needsUpdate = true;
      }
    } else {
      // STRIP MODE: Each button controls a segment of consecutive LEDs
      // Button i controls LEDs: (i * lpb) to ((i+1) * lpb - 1)
      int startLed = i * lpb;
      int endLed = startLed + lpb;

      for (int led = startLed; led < endLed; led++) {
        if (isTapTempo || newColor != lastLedColors[i]) {
          strip.setPixelColor(led, newColor);
          needsUpdate = true;
        }
      }
      lastLedColors[i] = newColor; // Track by button
    }
  }

  // Only call strip.show() if something actually changed
  if (needsUpdate) {
    yield(); // Give WiFi stack time before LED update
    strip.show();
    yield(); // Give WiFi stack time after LED update
  }
}

void updateIndividualLed(uint8_t index, uint8_t r, uint8_t g, uint8_t b) {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  if (isUsbMode(systemConfig.bleMode)) {
    return; // LEDs disabled in USB MIDI modes (RMT/USB hardware conflict)
  }
#endif
  if (index >= strip.numPixels())
    return;
  strip.setPixelColor(index, strip.Color(r, g, b));
  strip.show();
}

void blinkAllLeds() {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  if (isUsbMode(systemConfig.bleMode)) {
    return; // LEDs disabled in USB MIDI modes (RMT/USB hardware conflict)
  }
#endif
  uint16_t numPixels = strip.numPixels();
  if (numPixels == 0)
    return;
  if (numPixels > 256)
    numPixels = 256;
  // Save current state
  uint32_t savedColors[256];
  for (uint16_t i = 0; i < numPixels; i++) {
    savedColors[i] = strip.getPixelColor(i);
  }

  // Flash at REDUCED brightness (25% instead of 100%)
  // Prevents power spike: 60mA instead of 480mA
  for (uint16_t i = 0; i < numPixels; i++) {
    strip.setPixelColor(i, strip.Color(64, 64, 64)); // Was 255,255,255
  }
  strip.show();
  delay(100);

  // Restore
  for (uint16_t i = 0; i < numPixels; i++) {
    strip.setPixelColor(i, savedColors[i]);
  }
  strip.show();
}

void blinkTapButton(int buttonIndex) {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  if (isUsbMode(systemConfig.bleMode)) {
    return; // LEDs disabled in USB MIDI modes (RMT/USB hardware conflict)
  }
#endif
  if (buttonIndex < 0 || buttonIndex >= MAX_BUTTONS ||
      strip.numPixels() == 0) {
    return;
  }
  // Blink only the tap tempo button's LED using configurable brightness
  uint8_t lpb = systemConfig.ledsPerButton;
  if (lpb < 1)
    lpb = 1;
  if (lpb > 32)
    lpb = 32;

  // Calculate white color at configured brightness
  uint8_t tapBright = constrain(ledBrightnessTap, 0, 255);

  if (lpb == 1) {
    // Single LED mode - use ledMap
    int ledIndex = systemConfig.ledMap[buttonIndex];
    uint32_t savedColor = strip.getPixelColor(ledIndex);

    strip.setPixelColor(ledIndex, strip.Color(tapBright, tapBright, tapBright));
    strip.show();
    delay(50);

    strip.setPixelColor(ledIndex, savedColor);
    strip.show();
  } else {
    // Strip mode - button controls multiple LEDs
    int startLed = buttonIndex * lpb;
    int endLed = startLed + lpb;
    uint32_t savedColors[lpb];

    // Save and flash
    for (int i = startLed; i < endLed; i++) {
      savedColors[i - startLed] = strip.getPixelColor(i);
      strip.setPixelColor(i, strip.Color(tapBright, tapBright, tapBright));
    }
    strip.show();
    delay(50);

    // Restore
    for (int i = startLed; i < endLed; i++) {
      strip.setPixelColor(i, savedColors[i - startLed]);
    }
    strip.show();
  }
}

// ============================================================================
// OLED Health Monitoring & Auto-Recovery System
// ============================================================================

bool checkOledHealth() {
  // NOTE: Uses global oledHealthy from Globals.cpp (not static local)
  static unsigned long lastOledCheck = 0;

  // TFT displays use SPI, not I2C - always consider them healthy
  if (oledConfig.type == TFT_128X128 || oledConfig.type == TFT_128X160) {
    return true;
  }

  if (displayPtr == nullptr) {
    return false;
  }

  // Check every 500ms to avoid overhead
  if (millis() - lastOledCheck < 500) {
    return oledHealthy;
  }
  lastOledCheck = millis();

  // Try a simple I2C communication test to 0x3C (OLED address)
  Wire.beginTransmission(0x3C);
  byte error = Wire.endTransmission();

  if (error != 0) {
    // OLED not responding
    if (oledHealthy) {
      Serial.println("OLED not responding, attempting recovery...");
    }
    oledHealthy = false;
    recoverOled();
  } else {
    if (!oledHealthy) {
      Serial.println("OLED communication restored");
    }
    oledHealthy = true;
  }

  return oledHealthy;
}

void recoverOled() {
  Serial.println("Attempting display recovery...");

  // Try to reinitialize display
  bool success = false;
  if (oledConfig.type == TFT_128X128 || oledConfig.type == TFT_128X160) {
    // TFT uses SPI, not I2C - skip I2C recovery
    // For TFT, we could potentially re-init the display, but typically SPI
    // doesn't fail
    success = true;
  } else {
    // Reset I2C bus for OLED displays
    Wire.end();
    delay(10);
    Wire.begin(systemConfig.oledSdaPin, systemConfig.oledSclPin);
    Wire.setClock(100000); // 100kHz for stability
    delay(10);

    // Reinitialize OLED
    success = static_cast<Adafruit_SSD1306 *>(displayPtr)
                  ->begin(SSD1306_SWITCHCAPVCC, 0x3C);
  }

  if (success) {
    oledHealthy = true;
    Serial.println("OLED recovered successfully!");
    displayOLED(); // Redraw screen
  } else {
    Serial.println("OLED recovery failed - will retry");
  }
}

void safeDisplayOLED() {
  // v1.5.5: Removed I2C health check as it interferes with BLE scanning
  // and causes display freezes. The OLED library handles errors internally.
  displayOLED();
}

// Hardware Init
void initDisplayHardware() {
  // Skip display initialization if OLED_NONE is set
  if (oledConfig.type == OLED_NONE) {
    Serial.println("Display type is NONE - skipping initialization");
    displayPtr = nullptr;
    return;
  }

  if (displayPtr != nullptr) {
    delete displayPtr;
    displayPtr = nullptr;
  }

  if (oledConfig.type == TFT_128X128 || oledConfig.type == TFT_128X160) {
    // ST7735 TFT Initialization - use configurable pins
    bool is160 = (oledConfig.type == TFT_128X160);
    Serial.printf("Initializing TFT %s...\n", is160 ? "128x160" : "128x128");
    Serial.printf("SPI Pins - CS:%d, DC:%d, RST:%d, MOSI:%d, SCLK:%d, LED:%d\n",
                  systemConfig.tftCsPin, systemConfig.tftDcPin,
                  systemConfig.tftRstPin, systemConfig.tftMosiPin,
                  systemConfig.tftSclkPin, systemConfig.tftLedPin);

    Adafruit_ST7735 *tft = new Adafruit_ST7735(
        systemConfig.tftCsPin, systemConfig.tftDcPin, systemConfig.tftRstPin);

    // Initialize based on display type
    if (is160) {
      Serial.println("Calling initR(INITR_BLACKTAB) for 128x160...");
      tft->initR(INITR_BLACKTAB); // 128x160 1.8" displays
      // Alternative initializations to try if BLACKTAB doesn't work:
      // tft->initR(INITR_GREENTAB);   // Try this if BLACKTAB doesn't work
      // tft->initR(INITR_18GREENTAB); // Some 1.8" displays need this
    } else {
      Serial.println("Calling initR(INITR_144GREENTAB) for 128x128...");
      tft->initR(INITR_144GREENTAB); // 128x128 1.44" displays
      // Alternative initializations to try if GREENTAB doesn't work:
      // tft->initR(INITR_BLACKTAB);   // Try this if GREENTAB doesn't work
      // tft->initR(INITR_REDTAB);     // Or this
    }

    Serial.println("Setting rotation...");
    // Apply rotation (Config stores 0-3 index)
    tft->setRotation(oledConfig.rotation);

    Serial.println("Clearing screen...");
    tft->fillScreen(ST7735_BLACK);

    // Setup Backlight - use configurable pin
    Serial.println("Setting up backlight...");
    pinMode(systemConfig.tftLedPin, OUTPUT);
    digitalWrite(systemConfig.tftLedPin, HIGH); // Turn on backlight

    displayPtr = tft;
    Serial.printf("TFT %s Initialized Successfully!\n",
                  is160 ? "128x160" : "128x128");
  } else {
    // SSD1306 OLED Initialization - use configurable I2C pins
    int h = (oledConfig.type == OLED_128X32) ? 32 : 64;
    Serial.printf("Initializing OLED %dx%d on I2C: SDA=%d, SCL=%d\n",
                  SCREEN_WIDTH, h, systemConfig.oledSdaPin,
                  systemConfig.oledSclPin);

    Adafruit_SSD1306 *oled =
        new Adafruit_SSD1306(SCREEN_WIDTH, h, &Wire, OLED_RESET);

    if (!oled->begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
      Serial.println(F("SSD1306 allocation failed (re-init)"));
      delete oled;
      return;
    }

    oled->setRotation(oledConfig.rotation);
    oled->clearDisplay();
    oled->setTextColor(SSD1306_WHITE);
    oled->display();

    displayPtr = oled;
    Serial.printf("OLED Initialized: %dx%d, rotation=%d\n", SCREEN_WIDTH, h,
                  oledConfig.rotation);
  }
}
