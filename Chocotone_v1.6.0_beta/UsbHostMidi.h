#ifndef USB_HOST_MIDI_H
#define USB_HOST_MIDI_H

#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// ESP32-S3 Native USB Host MIDI 1.0 Driver (Direct USB-C to Pedal/SPM/GP-5)
// Uses ESP-IDF's built-in <usb/usb_host.h> — zero external library required.
// ============================================================================

// Initialize ESP32-S3 USB OTG peripheral in Host Mode and start background task
bool initUsbHostMidi();

// True when a USB MIDI device (e.g. Sonicake Pocket Master, Valeton GP-5) is
// enumerated and its MIDI Streaming interface is claimed and ready
bool isUsbHostMidiConnected();

// Send a single 4-byte USB-MIDI 1.0 Event Packet (Cable 0) over Bulk/Intr OUT
bool sendUsbHostMidiPacket(uint8_t headerCin, uint8_t b1, uint8_t b2, uint8_t b3);

// Pack arbitrary-length raw SysEx (F0 ... F7) into USB-MIDI 1.0 4-byte Event
// Packets (CIN 0x04 / 0x05 / 0x06 / 0x07) and transmit over Bulk/Intr OUT
bool sendUsbHostMidiSysex(const uint8_t *data, size_t length);

// Pop one 4-byte USB-MIDI Event Packet from the lock-free RX ring buffer
bool popUsbHostMidiRxPacket(uint8_t outPkt[4]);

// Check and clear one-shot flag indicating a newly connected USB MIDI pedal
// has settled and is ready for an initial preset state sync request
bool consumeUsbHostInitialSyncDue();

#endif // USB_HOST_MIDI_H
