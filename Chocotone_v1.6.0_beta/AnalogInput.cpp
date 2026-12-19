#include "AnalogInput.h"
#include "BleMidi.h"
#include "Globals.h"
#include "Storage.h"
#include "SysexScrollData.h"
#include "UI_Display.h"
#include <Arduino.h>

// Global array
AnalogInputConfig analogInputs[MAX_ANALOG_INPUTS];

// Per-input, per-message deduplication cache for SYSEX_SCROLL list indices
// Kept outside AnalogInputConfig to preserve /analog_inputs.bin v1 binary layout
static int16_t s_lastScrollIndex[MAX_ANALOG_INPUTS][4];

bool isValidAdcPin(uint8_t pin) {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  // ESP32-S3 ADC1 = GPIO 1..10, ADC2 = GPIO 11..20 (GPIO 0 and 21..48 have NO ADC!)
  if (pin < 1 || pin > 20) {
    return false;
  }
  // Protect Native USB D- (19) and D+ (20) when USB Host or USB Device mode is active
  if (isUsbMode(systemConfig.bleMode) && (pin == 19 || pin == 20)) {
    return false;
  }
  return true;
#else
  // Classic ESP32 ADC1 = 32..39, ADC2 = 0, 2, 4, 12..15, 25..27 (6..11 are SPI Flash!)
  return (pin == 0 || pin == 2 || pin == 4 || (pin >= 12 && pin <= 15) ||
          (pin >= 25 && pin <= 27) || (pin >= 32 && pin <= 39));
#endif
}

uint16_t readOversampled(uint8_t pin) {
  if (!isValidAdcPin(pin)) {
    return 0;
  }
  uint32_t sum = 0;
  for (int i = 0; i < OVERSAMPLE_COUNT; i++) {
    sum += analogRead(pin);
  }
  return sum / OVERSAMPLE_COUNT;
}

uint16_t readMux(uint8_t channel) {
  if (!systemConfig.multiplexer.enabled)
    return 0;
  for (int i = 0; i < 4; i++) {
    digitalWrite(systemConfig.multiplexer.selectPins[i], (channel >> i) & 0x01);
  }
  delayMicroseconds(10); // Settle time
  return readOversampled(systemConfig.multiplexer.signalPin);
}

// Initialize analog input pins
void setupAnalogInputs() {
  Serial.println("Setting up analog inputs...");

  if (systemConfig.multiplexer.enabled) {
    for (int i = 0; i < 4; i++) {
      pinMode(systemConfig.multiplexer.selectPins[i], OUTPUT);
    }
    // If used for buttons, common pin needs pullup
    if (strstr(systemConfig.multiplexer.useFor, "buttons") != NULL ||
        strstr(systemConfig.multiplexer.useFor, "both") != NULL) {
      pinMode(systemConfig.multiplexer.signalPin, INPUT_PULLUP);
    }
  }

  for (int i = 0; i < MAX_ANALOG_INPUTS; i++) {
    AnalogInputConfig &cfg = analogInputs[i];
    for (int m = 0; m < 4; m++) {
      s_lastScrollIndex[i][m] = -1;
    }

    // Always sanitize runtime fields loaded from raw SPIFFS struct dump
    cfg.lastMidiValue = 255;
    cfg.switchState = false;
    cfg.peakValue = 0;
    cfg.isPeakScanning = false;
    cfg.isInMask = false;
    cfg.calibrating = false;
    cfg.lastReadTime = 0;

    if (!cfg.enabled) {
      continue;
    }

    if (cfg.source == AIN_SOURCE_GPIO) {
      if (isValidAdcPin(cfg.pin)) {
        pinMode(cfg.pin, INPUT);
        analogSetPinAttenuation(cfg.pin, ADC_11db);
        cfg.smoothedValue = readOversampled(cfg.pin);
      } else {
        Serial.printf("  ⚠️ A%d: Skipping invalid ADC GPIO%d\n", i + 1, cfg.pin);
        cfg.smoothedValue = 0;
      }
    } else if (cfg.source == AIN_SOURCE_MUX) {
      cfg.smoothedValue = readMux(cfg.pin);
    }

    Serial.printf("  A%d: %s%d, Mode=%d, Msgs=%d\n", i + 1,
                  (cfg.source == AIN_SOURCE_MUX) ? "MUX" : "GPIO", cfg.pin,
                  cfg.inputMode, cfg.messageCount);
  }
}

bool readMuxDigital(uint8_t channel) {
  if (!systemConfig.multiplexer.enabled)
    return HIGH;
  for (int i = 0; i < 4; i++) {
    digitalWrite(systemConfig.multiplexer.selectPins[i], (channel >> i) & 0x01);
  }
  delayMicroseconds(5); // Settle time (faster for digital)
  return digitalRead(systemConfig.multiplexer.signalPin);
}

// Logic to trigger actions based on value/velocity
void triggerAnalogActions(AnalogInputConfig &cfg, int value, int velocity) {
  int ainIndex = (int)(&cfg - analogInputs);
  if (ainIndex < 0 || ainIndex >= MAX_ANALOG_INPUTS) {
    ainIndex = 0;
  }
  int valuePct = map(value, 0, 127, 0, 100);

  for (int i = 0; i < cfg.messageCount && i < 4; i++) {
    ActionMessage &msg = cfg.messages[i];

    // Check Range
    if (valuePct < msg.minInput || valuePct > msg.maxInput)
      continue;

    // Dispatch based on type
    int outVal = value;
    if (msg.type != SYSEX_SCROLL) {
      if (cfg.inputMode == AIN_MODE_POT || cfg.inputMode == AIN_MODE_FSR) {
        outVal = map(value, 0, 127, msg.minOut, msg.maxOut);
      } else if (cfg.inputMode == AIN_MODE_PIEZO) {
        outVal = map(velocity, 0, 127, msg.minOut, msg.maxOut);
      }
      outVal = constrain(outVal, 0, 127);
    }

    switch (msg.type) {
    case CC:
      sendMidiCC(msg.channel, msg.data1, outVal);
      break;
    case PC:
      sendMidiPC(msg.channel, outVal);
      break;
    case NOTE_ON:
    case NOTE_MOMENTARY:
      if (cfg.inputMode == AIN_MODE_PIEZO) {
        sendMidiNoteOn(msg.channel, msg.data1, outVal);
        // Immediate Note Off (one-shot drum trigger)
        sendMidiNoteOff(msg.channel, msg.data1, 0);
      } else if (cfg.inputMode == AIN_MODE_SWITCH) {
        if (outVal > 0) {
          sendMidiNoteOn(msg.channel, msg.data1, 127);
        } else {
          sendMidiNoteOff(msg.channel, msg.data1, 0);
        }
      } else {
        sendMidiNoteOn(msg.channel, msg.data1, outVal);
      }
      break;
    case NOTE_OFF:
      sendMidiNoteOff(msg.channel, msg.data1, outVal);
      break;
    case SYSEX:
      if (msg.sysex.length > 0 && msg.sysex.length <= 48) {
        sendSysex(msg.sysex.data, msg.sysex.length);
      }
      break;
    case SYSEX_SCROLL: {
      // SYSEX_SCROLL minOut / maxOut represent 0..100% of the parameter table
      // (auto-migrate legacy maxOut == 127 -> 100%)
      uint8_t minPct = (msg.minOut > 100) ? 100 : msg.minOut;
      uint8_t maxPct = (msg.maxOut > 100) ? 100 : msg.maxOut;
      int srcVal = (cfg.inputMode == AIN_MODE_PIEZO) ? velocity : value;
      int inSpan = (int)msg.maxInput - (int)msg.minInput;
      int norm1000 =
          (inSpan > 0)
              ? constrain(((valuePct - (int)msg.minInput) * 1000) / inSpan, 0,
                          1000)
              : map(srcVal, 0, 127, 0, 1000);
      int targetPct10 =
          (int)minPct * 10 + (((int)maxPct - (int)minPct) * norm1000) / 100;
      targetPct10 = constrain(targetPct10, 0, 1000);

      SysexScrollParamId paramId = (SysexScrollParamId)msg.data1;
      const SysexScrollList *list = getSysexScrollList(paramId);

      // Fallback to PITCH_HIGH if paramId is unset/invalid
      if (!list) {
        paramId = SYSEX_PARAM_PITCH_HIGH;
        list = getSysexScrollList(paramId);
      }

      if (list && list->msgCount > 0) {
        int listIndex =
            (list->msgCount > 1)
                ? ((targetPct10 * (list->msgCount - 1) + 500) / 1000)
                : 0;
        listIndex = constrain(listIndex, 0, list->msgCount - 1);

        // Deduplicate: do not spam identical SysEx packet on sub-step ADC movement
        if (s_lastScrollIndex[ainIndex][i] == listIndex) {
          break;
        }
        s_lastScrollIndex[ainIndex][i] = (int16_t)listIndex;

        // Get message from PROGMEM
        uint8_t msgLen = 0;
        const uint8_t *msgData =
            getSysexScrollMessage(paramId, listIndex, &msgLen);
        if (msgData && msgLen > 0) {
          uint8_t buffer[SYSEX_SCROLL_MSG_MAX_LEN];
          for (int j = 0; j < msgLen && j < SYSEX_SCROLL_MSG_MAX_LEN; j++) {
            buffer[j] = pgm_read_byte(msgData + j);
          }
          // Locate F7 terminator (entries are zero-padded to 41 bytes)
          int actualLen = msgLen;
          for (int k = msgLen - 1; k >= 2; k--) {
            if (buffer[k] == 0xF7) {
              actualLen = k + 1;
              break;
            }
          }

          // Skip 0x80 0x80 BLE header in PROGMEM table - sendSysex() frames per transport
          if (actualLen > 2) {
#ifdef DEBUG_MIDI
            Serial.printf("SYSEX_SCROLL: param=%d idx=%d/%d (%dB)\n", paramId,
                          listIndex, list->msgCount, actualLen - 2);
#endif
            sendSysex(buffer + 2, actualLen - 2);
          }
        }
      }
      break;
    }
    // Add other types as needed
    default:
      break;
    }
  }
}

// Processing for Continuous Inputs (Pot, FSR)
void processContinuous(AnalogInputConfig &cfg, uint16_t raw) {
  // EMA Smoothing
  cfg.smoothedValue =
      (cfg.emaAlpha * raw) + ((1.0f - cfg.emaAlpha) * cfg.smoothedValue);

  // FSR Gate
  if (cfg.inputMode == AIN_MODE_FSR && cfg.smoothedValue < cfg.fsrThreshold) {
    cfg.smoothedValue = 0; // Silence noise
  }

  // Map to MIDI 0-127 (guard against minVal == maxVal divide-by-zero)
  int mapped = 0;
  if (cfg.maxVal > cfg.minVal) {
    mapped = map((int)cfg.smoothedValue, cfg.minVal, cfg.maxVal, 0, 127);
  }
  if (cfg.inverted)
    mapped = 127 - mapped;
  mapped = constrain(mapped, 0, 127);

  // Apply Curves (v1.5)
  if (cfg.actionType == AIN_ACTION_LOG || cfg.actionType == AIN_ACTION_EXP) {
    float x = (float)mapped / 127.0f;
    float y = x;
    float k = cfg.curve;
    if (k > 0.001f) {
      if (cfg.actionType == AIN_ACTION_LOG) {
        y = log(1.0f + k * x) / log(1.0f + k);
      } else {
        y = (exp(k * x) - 1.0f) / (exp(k) - 1.0f);
      }
    }
    mapped = constrain((int)(y * 127.0f), 0, 127);
  } else if (cfg.actionType == AIN_ACTION_JOYSTICK) {
    int adc = (int)cfg.smoothedValue;
    int dz = (int)((cfg.maxVal - cfg.minVal) *
                   (cfg.deadzone / 200.0f)); // Half for each side
    if (adc > cfg.center + dz && (int)cfg.maxVal > (int)cfg.center + dz) {
      mapped = map(adc, cfg.center + dz, cfg.maxVal, 64, 127);
    } else if (adc < cfg.center - dz && (int)cfg.center - dz > (int)cfg.minVal) {
      mapped = map(adc, cfg.minVal, cfg.center - dz, 0, 64);
    } else {
      mapped = 64;
    }
    mapped = constrain(mapped, 0, 127);
  }

  // First sample after boot: seed lastMidiValue silently without sending an unsolicited MIDI burst
  if (cfg.lastMidiValue == 255) {
    cfg.lastMidiValue = (uint8_t)mapped;
    return;
  }

  // Hysteresis
  if (abs(mapped - (int)cfg.lastMidiValue) > cfg.hysteresis) {
    triggerAnalogActions(cfg, mapped, 0);
    cfg.lastMidiValue = mapped;

    // LED Feedback (v1.5)
    if (cfg.ledIndex >= 0 &&
        cfg.ledIndex < (int)strip.numPixels()) {
      // Scale brightness based on value (0-127)
      uint8_t r = (uint16_t)cfg.rgb[0] * mapped / 127;
      uint8_t g = (uint16_t)cfg.rgb[1] * mapped / 127;
      uint8_t b = (uint16_t)cfg.rgb[2] * mapped / 127;
      updateIndividualLed(cfg.ledIndex, r, g, b);
    }
  }
}

// Processing for Piezo (Peak Detect)
void processPiezo(AnalogInputConfig &cfg, uint16_t raw) {
  unsigned long now = millis();

  // 1. Masking Window (Debounce)
  if (cfg.isInMask) {
    if (now > cfg.maskEndTime) {
      cfg.isInMask = false;
    } else {
      return; // Ignore signal during mask
    }
  }

  // 2. Threshold Check to start scan
  if (!cfg.isPeakScanning) {
    if (raw > cfg.piezoThreshold) {
      cfg.isPeakScanning = true;
      cfg.peakStartTime = now;
      cfg.peakValue = raw;
    }
  } else {
    // 3. Peak Scanning
    if (raw > cfg.peakValue) {
      cfg.peakValue = raw;
    }

    // Check if scan time expired
    if (now - cfg.peakStartTime >= cfg.piezoScanTime) {
      // Scan done - we have the peak!
      // Map peak to velocity (1-127) based on Threshold..MaxVal (guard against divide-by-zero)
      int velocity =
          (cfg.maxVal > cfg.piezoThreshold)
              ? map(cfg.peakValue, cfg.piezoThreshold, cfg.maxVal, 1, 127)
              : 127;
      velocity = constrain(velocity, 1, 127);

      // Trigger Actions
      triggerAnalogActions(cfg, velocity,
                           velocity); // Value=Velocity, Vel=Velocity

      // Enter Mask Phase
      cfg.isPeakScanning = false;
      cfg.isInMask = true;
      cfg.maskEndTime = now + cfg.piezoMaskTime;
    }
  }
}

// Processing for Switch
void processSwitch(AnalogInputConfig &cfg, uint16_t raw) {
  // Simple threshold at 50%
  bool newState = (raw > 2048);

  if (newState != cfg.switchState) {
    cfg.switchState = newState;
    // Trigger? Could send CC 127 on press, 0 on release
    // Re-use triggerAnalogActions?
    // If Switch is ON (Press), trigger with val 127.
    // If Switch is OFF (Release), trigger with val 0.
    triggerAnalogActions(cfg, newState ? 127 : 0, 0);
  }
}

void readAnalogInputs() {
  for (int i = 0; i < MAX_ANALOG_INPUTS; i++) {
    AnalogInputConfig &cfg = analogInputs[i];
    if (!cfg.enabled)
      continue;
    if (cfg.source == AIN_SOURCE_GPIO && !isValidAdcPin(cfg.pin))
      continue;

    unsigned long now = millis();
    if (now - cfg.lastReadTime < ANALOG_READ_INTERVAL_MS)
      continue;
    cfg.lastReadTime = now;

    uint16_t raw = (cfg.source == AIN_SOURCE_MUX) ? readMux(cfg.pin)
                                                  : readOversampled(cfg.pin);

    if (cfg.calibrating) {
      if (raw < cfg.calMinSeen)
        cfg.calMinSeen = raw;
      if (raw > cfg.calMaxSeen)
        cfg.calMaxSeen = raw;
    }

    // In Analog Debug screen mode, update smoothed ADC readout without firing MIDI actions
    if (systemConfig.debugAnalogIn) {
      cfg.smoothedValue =
          (cfg.emaAlpha * raw) + ((1.0f - cfg.emaAlpha) * cfg.smoothedValue);
      continue;
    }

    switch (cfg.inputMode) {
    case AIN_MODE_PIEZO:
      processPiezo(cfg, raw);
      break;
    case AIN_MODE_SWITCH:
      processSwitch(cfg, raw);
      break;
    case AIN_MODE_POT:
    case AIN_MODE_FSR:
    default:
      processContinuous(cfg, raw);
      break;
    }
  }
}

void startCalibration(uint8_t index) {
  if (index < MAX_ANALOG_INPUTS) {
    analogInputs[index].calibrating = true;
    analogInputs[index].calMinSeen = 4095;
    analogInputs[index].calMaxSeen = 0;
  }
}

void stopCalibration(uint8_t index) {
  if (index < MAX_ANALOG_INPUTS && analogInputs[index].calibrating) {
    analogInputs[index].calibrating = false;
    if (analogInputs[index].calMaxSeen - analogInputs[index].calMinSeen > 100) {
      analogInputs[index].minVal = analogInputs[index].calMinSeen;
      analogInputs[index].maxVal = analogInputs[index].calMaxSeen;
      saveAnalogInputs(); // Save immediately
    }
  }
}
