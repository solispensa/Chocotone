#include "UsbHostMidi.h"
#include "Globals.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3)

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <usb/usb_host.h>

// ============================================================================
// Internal State
// ============================================================================

static usb_host_client_handle_t s_clientHdl = nullptr;
static usb_device_handle_t s_devHdl = nullptr;
static TaskHandle_t s_usbLibTaskHdl = nullptr;
static TaskHandle_t s_usbClientTaskHdl = nullptr;

static SemaphoreHandle_t s_txMutex = nullptr;
static SemaphoreHandle_t s_outDoneSem = nullptr;

static usb_transfer_t *s_inXfer = nullptr;
static usb_transfer_t *s_outXfer = nullptr;

static uint8_t s_claimedIfNum = 0;
static bool s_interfaceClaimed = false;
static uint8_t s_epInAddr = 0;
static uint16_t s_epInMps = 64;
static uint8_t s_epOutAddr = 0;
static uint16_t s_epOutMps = 64;

static volatile bool s_hostInstalled = false;
static volatile bool s_connected = false;
static volatile bool s_devGonePending = false;
static bool s_devGoneFlushed = false;
static unsigned long s_devGoneAtMs = 0;
static volatile uint8_t s_newDevAddrPending = 0;
static volatile bool s_inPending = false;
static volatile bool s_outPending = false;

// Initial sync trigger (~250ms after Pocket Master / GP-5 enumerates)
static volatile bool s_initialSyncArmed = false;
static volatile unsigned long s_connectedAtMs = 0;

// Lock-free SPSC ring buffer for incoming 4-byte USB-MIDI Event Packets
// 256 packets = 1024 bytes (holds full multi-chunk SPM/GP-5 preset dumps)
static constexpr uint16_t RX_RING_CAP = 256;
static uint8_t s_rxRing[RX_RING_CAP][4];
static volatile uint16_t s_rxHead = 0;
static volatile uint16_t s_rxTail = 0;

static inline void _pushRxPacket(const uint8_t *p) {
  uint16_t nextHead = (s_rxHead + 1) & (RX_RING_CAP - 1);
  if (nextHead == s_rxTail) {
    return; // Ring full, drop oldest/newest safely without blocking ISR/task
  }
  s_rxRing[s_rxHead][0] = p[0];
  s_rxRing[s_rxHead][1] = p[1];
  s_rxRing[s_rxHead][2] = p[2];
  s_rxRing[s_rxHead][3] = p[3];
  s_rxHead = nextHead;
}

bool popUsbHostMidiRxPacket(uint8_t outPkt[4]) {
  if (s_rxTail == s_rxHead) {
    return false;
  }
  outPkt[0] = s_rxRing[s_rxTail][0];
  outPkt[1] = s_rxRing[s_rxTail][1];
  outPkt[2] = s_rxRing[s_rxTail][2];
  outPkt[3] = s_rxRing[s_rxTail][3];
  s_rxTail = (s_rxTail + 1) & (RX_RING_CAP - 1);
  return true;
}

bool isUsbHostMidiConnected() { return s_connected; }

bool consumeUsbHostInitialSyncDue() {
  if (!s_connected || !s_initialSyncArmed) {
    return false;
  }
  if (millis() - s_connectedAtMs >= 250) {
    s_initialSyncArmed = false;
    return true;
  }
  return false;
}

// ============================================================================
// USB Transfer Callbacks (run on Core 0 inside usb_host_client_handle_events)
// ============================================================================

static void _inTransferCb(usb_transfer_t *xfer) {
  s_inPending = false;
  if (xfer == nullptr) {
    return;
  }

  if (xfer->status == USB_TRANSFER_STATUS_COMPLETED && s_connected) {
    for (int i = 0; i + 4 <= xfer->actual_num_bytes; i += 4) {
      const uint8_t *pkt = &xfer->data_buffer[i];
      if ((pkt[0] & 0x0F) != 0) {
        _pushRxPacket(pkt);
      }
    }
  } else if (xfer->status == USB_TRANSFER_STATUS_NO_DEVICE ||
             xfer->status == USB_TRANSFER_STATUS_CANCELED || !s_connected ||
             s_devGonePending) {
    return;
  } else if (xfer->status == USB_TRANSFER_STATUS_STALL && s_devHdl != nullptr) {
    usb_host_endpoint_clear(s_devHdl, xfer->bEndpointAddress);
  }

  // Re-submit IN transfer for continuous MIDI reception
  if (s_connected && !s_devGonePending && s_devHdl != nullptr) {
    xfer->device_handle = s_devHdl;
    xfer->bEndpointAddress = s_epInAddr;
    xfer->num_bytes = s_epInMps;
    if (usb_host_transfer_submit(xfer) == ESP_OK) {
      s_inPending = true;
    }
  }
}

static void _outTransferCb(usb_transfer_t *xfer) {
  s_outPending = false;
  if (xfer != nullptr && xfer->status == USB_TRANSFER_STATUS_STALL &&
      s_devHdl != nullptr && s_connected && !s_devGonePending) {
    usb_host_endpoint_clear(s_devHdl, xfer->bEndpointAddress);
  }
  if (s_outDoneSem != nullptr) {
    xSemaphoreGive(s_outDoneSem);
  }
}

// ============================================================================
// Descriptor Parser (Supports Composite USB Audio + USB MIDI Devices like SPM)
// ============================================================================

struct MidiIfCandidate {
  bool valid;
  uint8_t ifNum;
  uint8_t altSetting;
  uint8_t ifClass;
  uint8_t ifSubClass;
  uint8_t epInAddr;
  uint16_t epInMps;
  uint8_t epOutAddr;
  uint16_t epOutMps;
};

static MidiIfCandidate _findMidiInterface(const usb_config_desc_t *cfgDesc) {
  MidiIfCandidate bestStd = {};
  MidiIfCandidate bestFallback = {};
  if (cfgDesc == nullptr) {
    return bestStd;
  }

  const uint8_t *p = (const uint8_t *)cfgDesc;
  const uint16_t totalLen = cfgDesc->wTotalLength;

  MidiIfCandidate cur = {};
  bool inCandidateIf = false;

  auto commitCurrent = [&]() {
    if (!inCandidateIf) return;
    // Must have at least an OUT endpoint (or IN endpoint)
    if (cur.epOutAddr == 0 && cur.epInAddr == 0) return;

    // Priority 1: Standard USB Audio Class (0x01), MIDI Streaming SubClass (0x03)
    if (cur.ifClass == 0x01 && cur.ifSubClass == 0x03) {
      if (!bestStd.valid ||
          (cur.epOutAddr != 0 && cur.epInAddr != 0 &&
           (bestStd.epOutAddr == 0 || bestStd.epInAddr == 0))) {
        bestStd = cur;
        bestStd.valid = true;
      }
    }
    // Priority 2: Vendor-specific MIDI interface (0xFF) with Bulk/Intr OUT + IN
    // (common on Roland/Yamaha/Zoom/composite guitar processors)
    else if (cur.ifClass == 0xFF && cur.epOutAddr != 0) {
      if (!bestFallback.valid ||
          (cur.epInAddr != 0 && bestFallback.epInAddr == 0)) {
        bestFallback = cur;
        bestFallback.valid = true;
      }
    }
  };

  uint16_t offset = 0;
  while (offset + 2 <= totalLen) {
    uint8_t bLength = p[offset];
    uint8_t bDescType = p[offset + 1];
    if (bLength == 0 || offset + bLength > totalLen) {
      break;
    }

    if (bDescType == 0x04 && bLength >= 9) { // INTERFACE descriptor
      commitCurrent();
      memset(&cur, 0, sizeof(cur));
      cur.ifNum = p[offset + 2];
      cur.altSetting = p[offset + 3];
      cur.ifClass = p[offset + 5];
      cur.ifSubClass = p[offset + 6];
      // Never claim Isochronous Audio Streaming (0x01 / 0x02) or HID (0x03)
      inCandidateIf = (cur.ifClass == 0x01 && cur.ifSubClass == 0x03) ||
                      (cur.ifClass == 0xFF);
    } else if (bDescType == 0x05 && bLength >= 7 && inCandidateIf) { // ENDPOINT
      uint8_t epAddr = p[offset + 2];
      uint8_t bmAttr = p[offset + 3];
      uint16_t mps = (uint16_t)(p[offset + 4] | (p[offset + 5] << 8)) & 0x07FF;
      uint8_t xferType = bmAttr & 0x03;

      // Accept Bulk (0x02) or Interrupt (0x03) endpoints with valid MPS
      if ((xferType == 0x02 || xferType == 0x03) && mps >= 4 && mps <= 512) {
        if ((epAddr & 0x80) != 0) {
          if (cur.epInAddr == 0) {
            cur.epInAddr = epAddr;
            cur.epInMps = mps;
          }
        } else {
          if (cur.epOutAddr == 0) {
            cur.epOutAddr = epAddr;
            cur.epOutMps = mps;
          }
        }
      }
    }

    offset += bLength;
  }
  commitCurrent();

  return bestStd.valid ? bestStd : bestFallback;
}

// ============================================================================
// Device Open / Claim / Cleanup Lifecycle
// ============================================================================

static void _haltAndFlushEndpoints() {
  if (s_devHdl == nullptr || !s_interfaceClaimed) {
    return;
  }
  if (s_epInAddr != 0) {
    usb_host_endpoint_halt(s_devHdl, s_epInAddr);
    usb_host_endpoint_flush(s_devHdl, s_epInAddr);
    usb_host_endpoint_clear(s_devHdl, s_epInAddr);
  }
  if (s_epOutAddr != 0) {
    usb_host_endpoint_halt(s_devHdl, s_epOutAddr);
    usb_host_endpoint_flush(s_devHdl, s_epOutAddr);
    usb_host_endpoint_clear(s_devHdl, s_epOutAddr);
  }
}

static void _cleanupDevice() {
  s_connected = false;
  s_initialSyncArmed = false;

  if (s_devHdl != nullptr && s_interfaceClaimed && !s_devGoneFlushed) {
    _haltAndFlushEndpoints();
    s_devGoneFlushed = true;
  }

  if (s_inXfer != nullptr && !s_inPending) {
    usb_host_transfer_free(s_inXfer);
    s_inXfer = nullptr;
  }
  if (s_outXfer != nullptr && !s_outPending) {
    usb_host_transfer_free(s_outXfer);
    s_outXfer = nullptr;
  }
  if (s_devHdl != nullptr) {
    if (s_interfaceClaimed) {
      usb_host_interface_release(s_clientHdl, s_devHdl, s_claimedIfNum);
      s_interfaceClaimed = false;
    }
    usb_host_device_close(s_clientHdl, s_devHdl);
    s_devHdl = nullptr;
  }

  s_epInAddr = 0;
  s_epOutAddr = 0;
  s_devGonePending = false;
  s_devGoneFlushed = false;
  pendingDisplayUpdate = true;
}

static void _openAndClaimDevice(uint8_t devAddr) {
  if (s_devHdl != nullptr || s_clientHdl == nullptr) {
    return;
  }

  usb_device_handle_t devHdl = nullptr;
  esp_err_t err = usb_host_device_open(s_clientHdl, devAddr, &devHdl);
  if (err != ESP_OK || devHdl == nullptr) {
    Serial.printf("✗ USB Host: Failed to open device addr %d (err=0x%x)\n",
                  devAddr, err);
    return;
  }

  const usb_device_desc_t *devDesc = nullptr;
  if (usb_host_get_device_descriptor(devHdl, &devDesc) == ESP_OK &&
      devDesc != nullptr) {
    Serial.printf("🔌 USB Host: Device connected VID=0x%04X PID=0x%04X\n",
                  devDesc->idVendor, devDesc->idProduct);
  }

  const usb_config_desc_t *cfgDesc = nullptr;
  err = usb_host_get_active_config_descriptor(devHdl, &cfgDesc);
  if (err != ESP_OK || cfgDesc == nullptr) {
    Serial.printf("✗ USB Host: Failed to read config descriptor (err=0x%x)\n",
                  err);
    usb_host_device_close(s_clientHdl, devHdl);
    return;
  }

  MidiIfCandidate midiIf = _findMidiInterface(cfgDesc);
  if (!midiIf.valid) {
    Serial.println("✗ USB Host: No USB MIDI interface found on connected device");
    usb_host_device_close(s_clientHdl, devHdl);
    return;
  }

  err = usb_host_interface_claim(s_clientHdl, devHdl, midiIf.ifNum,
                                 midiIf.altSetting);
  if (err != ESP_OK) {
    Serial.printf("✗ USB Host: Failed to claim IF#%d Alt#%d (err=0x%x)\n",
                  midiIf.ifNum, midiIf.altSetting, err);
    usb_host_device_close(s_clientHdl, devHdl);
    return;
  }

  s_devHdl = devHdl;
  s_claimedIfNum = midiIf.ifNum;
  s_interfaceClaimed = true;
  s_epInAddr = midiIf.epInAddr;
  s_epInMps = midiIf.epInMps > 0 ? midiIf.epInMps : 64;
  s_epOutAddr = midiIf.epOutAddr;
  s_epOutMps = midiIf.epOutMps > 0 ? midiIf.epOutMps : 64;

  Serial.printf(
      "✓ USB Host MIDI Ready: IF#%d (Class 0x%02X/0x%02X) OUT=0x%02X(%dB) "
      "IN=0x%02X(%dB)\n",
      midiIf.ifNum, midiIf.ifClass, midiIf.ifSubClass, s_epOutAddr, s_epOutMps,
      s_epInAddr, s_epInMps);

  // Allocate OUT transfer (0 isoc packets — avoids 36KB RAM waste!)
  if (s_epOutAddr != 0) {
    size_t outAlloc = max((size_t)64, (size_t)s_epOutMps);
    err = usb_host_transfer_alloc(outAlloc, 0, &s_outXfer);
    if (err != ESP_OK || s_outXfer == nullptr) {
      Serial.printf("✗ USB Host: OUT transfer alloc failed (0x%x)\n", err);
      _cleanupDevice();
      return;
    }
    s_outXfer->device_handle = s_devHdl;
    s_outXfer->bEndpointAddress = s_epOutAddr;
    s_outXfer->callback = _outTransferCb;
    s_outXfer->context = nullptr;
  }

  // Allocate & start IN transfer for bidirectional state sync (SPM / GP-5)
  if (s_epInAddr != 0) {
    err = usb_host_transfer_alloc(s_epInMps, 0, &s_inXfer);
    if (err == ESP_OK && s_inXfer != nullptr) {
      s_inXfer->device_handle = s_devHdl;
      s_inXfer->bEndpointAddress = s_epInAddr;
      s_inXfer->num_bytes = s_epInMps; // Must be integer multiple of MPS for IN
      s_inXfer->callback = _inTransferCb;
      s_inXfer->context = nullptr;
    } else {
      Serial.printf("⚠️ USB Host: IN transfer alloc failed (0x%x)\n", err);
    }
  }

  s_devGonePending = false;
  s_devGoneFlushed = false;
  s_outPending = false;
  s_connected = true;
  s_connectedAtMs = millis();
  s_initialSyncArmed = true;
  pendingDisplayUpdate = true;

  if (s_inXfer != nullptr) {
    if (usb_host_transfer_submit(s_inXfer) == ESP_OK) {
      s_inPending = true;
    }
  }
}

static void _clientEventCb(const usb_host_client_event_msg_t *eventMsg,
                           void *arg) {
  if (eventMsg == nullptr) return;

  switch (eventMsg->event) {
  case USB_HOST_CLIENT_EVENT_NEW_DEV:
    if (s_devHdl == nullptr && !s_devGonePending) {
      s_newDevAddrPending = eventMsg->new_dev.address;
    }
    break;

  case USB_HOST_CLIENT_EVENT_DEV_GONE:
    if (s_devHdl != nullptr && eventMsg->dev_gone.dev_hdl == s_devHdl) {
      Serial.println("🔌 USB Host: MIDI device disconnected");
      s_connected = false;
      s_initialSyncArmed = false;
      s_devGonePending = true;
      s_devGoneAtMs = millis();
      if (s_outDoneSem != nullptr) {
        xSemaphoreGive(s_outDoneSem);
      }
      pendingDisplayUpdate = true;
    }
    break;

  default:
    break;
  }
}

// Dedicated USB Host Library daemon task (Core 0): blocks purely on root-port /
// HCD interrupts with zero polling overhead and sub-50us wakeup latency.
static void _usbHostLibTask(void *arg) {
  while (true) {
    uint32_t eventFlags = 0;
    usb_host_lib_handle_events(portMAX_DELAY, &eventFlags);
  }
}

// Dedicated USB Host Client task (Core 0): wakes immediately on transfer
// completions (_inTransferCb / _outTransferCb) and attach/detach events.
static void _usbHostClientTask(void *arg) {
  usb_host_client_config_t clientCfg = {};
  clientCfg.is_synchronous = false;
  clientCfg.max_num_event_msg = 10;
  clientCfg.async.client_event_callback = _clientEventCb;
  clientCfg.async.callback_arg = nullptr;

  esp_err_t err = usb_host_client_register(&clientCfg, &s_clientHdl);
  if (err != ESP_OK || s_clientHdl == nullptr) {
    Serial.printf("✗ USB Host: Client register failed (0x%x)\n", err);
    vTaskDelete(nullptr);
    return;
  }

  Serial.println("✓ USB Host MIDI tasks running (waiting for Pocket Master / USB MIDI pedal...)");

  // Check if a device already enumerated before client registration completed
  uint8_t devList[4] = {0};
  int numDevs = 0;
  if (usb_host_device_addr_list_fill(4, devList, &numDevs) == ESP_OK &&
      numDevs > 0) {
    s_newDevAddrPending = devList[0];
  }

  while (true) {
    if (s_clientHdl != nullptr) {
      usb_host_client_handle_events(s_clientHdl, pdMS_TO_TICKS(20));
    }

    // Flush active pipes on disconnect so any in-flight IN/OUT URBs return promptly
    if (s_devGonePending && !s_devGoneFlushed) {
      _haltAndFlushEndpoints();
      s_devGoneFlushed = true;
      if (s_clientHdl != nullptr) {
        usb_host_client_handle_events(s_clientHdl, 0);
      }
    }

    // Finalize cleanup once all canceled transfers have returned (or safety timeout)
    if (s_devGonePending &&
        ((!s_inPending && !s_outPending) || (millis() - s_devGoneAtMs > 250))) {
      _cleanupDevice();
    }

    // Open newly attached USB MIDI device outside callback
    if (s_newDevAddrPending != 0 && s_devHdl == nullptr && !s_devGonePending) {
      uint8_t addr = s_newDevAddrPending;
      s_newDevAddrPending = 0;
      _openAndClaimDevice(addr);
    }
  }
}

// ============================================================================
// Public API: Initialization & Thread-Safe USB-MIDI 1.0 Transmission
// ============================================================================

bool initUsbHostMidi() {
  if (s_hostInstalled) {
    return true;
  }

  if (s_txMutex == nullptr) {
    s_txMutex = xSemaphoreCreateMutex();
  }
  if (s_outDoneSem == nullptr) {
    s_outDoneSem = xSemaphoreCreateBinary();
  }

  usb_host_config_t hostCfg = {};
  hostCfg.skip_phy_setup = false;
  hostCfg.intr_flags = ESP_INTR_FLAG_LEVEL1;

  esp_err_t err = usb_host_install(&hostCfg);
  if (err != ESP_OK) {
    Serial.printf(
        "✗ USB Host install failed (err=0x%x). Ensure 'USB CDC On Boot' is "
        "Disabled so TinyUSB does not claim the OTG PHY before setup()!\n",
        err);
    return false;
  }

  s_hostInstalled = true;
  BaseType_t okLib = xTaskCreatePinnedToCore(
      _usbHostLibTask, "usb_host_lib", 3072, nullptr, 5, &s_usbLibTaskHdl, 0);
  BaseType_t okCli = xTaskCreatePinnedToCore(_usbHostClientTask,
                                             "usb_host_cli", 4096, nullptr, 5,
                                             &s_usbClientTaskHdl, 0);
  if (okLib != pdPASS || okCli != pdPASS) {
    Serial.println("✗ USB Host: Failed to spawn FreeRTOS tasks");
    return false;
  }
  return true;
}

// Internal helper: transmit raw pre-packed 4-byte USB-MIDI Event Packets
// in s_epOutMps-sized USB Bulk/Intr OUT transfers.
static bool _transmitRawUsbMidiBytes(const uint8_t *usbBytes, size_t totalBytes) {
  if (!s_connected || s_devGonePending || s_outXfer == nullptr ||
      s_epOutAddr == 0 || totalBytes == 0 || (totalBytes & 0x03) != 0) {
    return false;
  }
  if (s_txMutex == nullptr || s_outDoneSem == nullptr) {
    return false;
  }

  if (xSemaphoreTake(s_txMutex, pdMS_TO_TICKS(50)) != pdTRUE) {
    return false;
  }

  bool allOk = true;
  size_t maxChunk = s_outXfer->data_buffer_size;
  if (s_epOutMps >= 4 && s_epOutMps < maxChunk) {
    maxChunk = s_epOutMps & ~((size_t)3); // Multiple of 4 bytes <= MPS
  }

  size_t offset = 0;
  while (offset < totalBytes) {
    if (!s_connected || s_devGonePending || s_devHdl == nullptr ||
        s_outXfer == nullptr || s_outPending) {
      allOk = false;
      break;
    }

    size_t chunk = totalBytes - offset;
    if (chunk > maxChunk) {
      chunk = maxChunk;
    }

    // Clear any stale semaphore signal before submitting
    xSemaphoreTake(s_outDoneSem, 0);

    memcpy(s_outXfer->data_buffer, usbBytes + offset, chunk);
    s_outXfer->device_handle = s_devHdl;
    s_outXfer->bEndpointAddress = s_epOutAddr;
    s_outXfer->num_bytes = (int)chunk;
    s_outPending = true;

    esp_err_t err = usb_host_transfer_submit(s_outXfer);
    if (err != ESP_OK) {
      s_outPending = false;
      allOk = false;
      break;
    }

    // Wait for transfer completion callback
    if (xSemaphoreTake(s_outDoneSem, pdMS_TO_TICKS(50)) != pdTRUE) {
      // Timed out: cancel in-flight URB via halt+flush+clear so HCD releases
      // s_outXfer cleanly via _outTransferCb before we drop s_txMutex
      if (s_outPending && s_devHdl != nullptr && !s_devGonePending) {
        usb_host_endpoint_halt(s_devHdl, s_epOutAddr);
        usb_host_endpoint_flush(s_devHdl, s_epOutAddr);
        usb_host_endpoint_clear(s_devHdl, s_epOutAddr);
        xSemaphoreTake(s_outDoneSem, pdMS_TO_TICKS(25));
      }
      allOk = false;
      break;
    }

    if (s_outPending || s_devGonePending ||
        s_outXfer->status != USB_TRANSFER_STATUS_COMPLETED) {
      allOk = false;
      break;
    }

    offset += chunk;
  }

  xSemaphoreGive(s_txMutex);
  return allOk;
}

bool sendUsbHostMidiPacket(uint8_t headerCin, uint8_t b1, uint8_t b2,
                           uint8_t b3) {
  uint8_t pkt[4] = {(uint8_t)(headerCin & 0x0F), b1, b2, b3};
  return _transmitRawUsbMidiBytes(pkt, 4);
}

bool sendUsbHostMidiSysex(const uint8_t *data, size_t length) {
  if (data == nullptr || length == 0 || !s_connected) {
    return false;
  }

  // Strip optional 0x80 0x80 BLE-MIDI timestamp prefix if present
  if (length >= 4 && data[0] == 0x80 && data[1] == 0x80 && data[2] == 0xF0) {
    data += 2;
    length -= 2;
  }

  // Trim any trailing zero-padding after 0xF7
  while (length > 1 && data[length - 1] != 0xF7 && data[length - 1] == 0x00) {
    length--;
  }
  if (length < 2 || data[0] != 0xF0) {
    return false;
  }

  // Stream 3 SysEx bytes per 4-byte USB-MIDI 1.0 Event Packet (Cable 0) in
  // 256-byte chunks so arbitrary-length SysEx messages are never truncated:
  //   CIN 0x04 = SysEx starts or continues (3 bytes)
  //   CIN 0x05 = SysEx ends with following single byte (F7, 00, 00)
  //   CIN 0x06 = SysEx ends with following two bytes   (xx, F7, 00)
  //   CIN 0x07 = SysEx ends with following three bytes (xx, yy, F7)
  uint8_t usbBuf[256];
  size_t pos = 0;
  bool appendEndMarker = (data[length - 1] != 0xF7);

  while (pos < length || appendEndMarker) {
    size_t outLen = 0;
    while ((pos < length || appendEndMarker) && outLen + 4 <= sizeof(usbBuf)) {
      size_t rem = length - pos;
      if (rem > 3 || (rem == 3 && appendEndMarker)) {
        usbBuf[outLen + 0] = 0x04;
        usbBuf[outLen + 1] = data[pos];
        usbBuf[outLen + 2] = data[pos + 1];
        usbBuf[outLen + 3] = data[pos + 2];
        pos += 3;
      } else if (rem == 3) { // data[pos + 2] == 0xF7
        usbBuf[outLen + 0] = 0x07;
        usbBuf[outLen + 1] = data[pos];
        usbBuf[outLen + 2] = data[pos + 1];
        usbBuf[outLen + 3] = data[pos + 2];
        pos += 3;
      } else if (rem == 2) {
        if (appendEndMarker) {
          usbBuf[outLen + 0] = 0x07;
          usbBuf[outLen + 1] = data[pos];
          usbBuf[outLen + 2] = data[pos + 1];
          usbBuf[outLen + 3] = 0xF7;
          appendEndMarker = false;
        } else {
          usbBuf[outLen + 0] = 0x06;
          usbBuf[outLen + 1] = data[pos];
          usbBuf[outLen + 2] = data[pos + 1];
          usbBuf[outLen + 3] = 0x00;
        }
        pos += 2;
      } else if (rem == 1) {
        if (appendEndMarker) {
          usbBuf[outLen + 0] = 0x06;
          usbBuf[outLen + 1] = data[pos];
          usbBuf[outLen + 2] = 0xF7;
          usbBuf[outLen + 3] = 0x00;
          appendEndMarker = false;
        } else {
          usbBuf[outLen + 0] = 0x05;
          usbBuf[outLen + 1] = data[pos];
          usbBuf[outLen + 2] = 0x00;
          usbBuf[outLen + 3] = 0x00;
        }
        pos += 1;
      } else { // rem == 0 && appendEndMarker
        usbBuf[outLen + 0] = 0x05;
        usbBuf[outLen + 1] = 0xF7;
        usbBuf[outLen + 2] = 0x00;
        usbBuf[outLen + 3] = 0x00;
        appendEndMarker = false;
      }
      outLen += 4;
    }

    if (outLen > 0 && !_transmitRawUsbMidiBytes(usbBuf, outLen)) {
      return false;
    }
  }

  return true;
}

#else // Classic ESP32 (no USB OTG Host hardware)

bool initUsbHostMidi() { return false; }
bool isUsbHostMidiConnected() { return false; }
bool sendUsbHostMidiPacket(uint8_t, uint8_t, uint8_t, uint8_t) { return false; }
bool sendUsbHostMidiSysex(const uint8_t *, size_t) { return false; }
bool popUsbHostMidiRxPacket(uint8_t[4]) { return false; }
bool consumeUsbHostInitialSyncDue() { return false; }

#endif // CONFIG_IDF_TARGET_ESP32S3
