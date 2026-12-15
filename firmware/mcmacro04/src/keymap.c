#include <Arduino.h>
#include "keymap.h"

// Each slot holds a commit marker, generation, eight assignment bytes and CRC-8.
// Write the inactive slot, check every byte, then set its commit marker last.
#define SLOT_STRIDE 16
#define SLOT_MARKER 0xB1

static const __code uint8_t defaults[KEYMAP_BYTES] = {
    1, 0x19, 1, 0x06, 1, 0x1D, 1, 0x1C // Ctrl+V, Ctrl+C, Ctrl+Z, Ctrl+Y
};
volatile __xdata uint8_t keymap[KEYMAP_BYTES];
volatile __xdata uint8_t keymapStatus;
static volatile __xdata uint8_t pending[KEYMAP_BYTES];
static uint8_t activeSlot;
volatile __xdata uint8_t keymapRevision;

static uint8_t crcByte(uint8_t crc, uint8_t value) {
  crc ^= value;
  for (uint8_t i = 0; i < 8; ++i) {
    crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
  }
  return crc;
}

static uint8_t validMap(const volatile __xdata uint8_t *map) {
  for (uint8_t i = 0; i < KEYMAP_BYTES; i += 2) {
    uint8_t mods = map[i];
    uint8_t key = map[i + 1];
    if (mods == KEYMAP_MEDIA) {
      switch (key) {
        case 0xB5: case 0xB6: case 0xB7: case 0xCD: // next, previous, stop, play/pause
        case 0xE2: case 0xE9: case 0xEA:            // mute, volume up/down
          break;
        default: return 0;
      }
    } else if (mods > 0x0F ||
               (key == 0 ? mods != 0 : (key < 0x04 || key > 0x73))) {
      return 0;
    }
  }
  return 1;
}

static uint8_t readSlot(uint8_t base, __xdata uint8_t *bytes) {
  if (eeprom_read_byte(base) != SLOT_MARKER) return 0;
  uint8_t crc = crcByte(0, eeprom_read_byte(base + 1));
  for (uint8_t i = 0; i < KEYMAP_BYTES; ++i) {
    bytes[i] = eeprom_read_byte(base + 2 + i);
    crc = crcByte(crc, bytes[i]);
  }
  return crc == eeprom_read_byte(base + 2 + KEYMAP_BYTES) && validMap(bytes);
}

void keymapInit(void) {
  __xdata uint8_t candidate[KEYMAP_BYTES];
  activeSlot = SLOT_STRIDE; // first save writes slot zero
  keymapRevision = 0;
  keymapStatus = KEYMAP_READY;
  for (uint8_t i = 0; i < KEYMAP_BYTES; ++i) keymap[i] = defaults[i];

  uint8_t found = 0;
  for (uint8_t base = 0; base <= SLOT_STRIDE; base += SLOT_STRIDE) {
    if (!readSlot(base, candidate)) continue;
    uint8_t seq = eeprom_read_byte(base + 1);
    if (!found || (uint8_t)(seq - keymapRevision) == 1) {
      for (uint8_t i = 0; i < KEYMAP_BYTES; ++i) keymap[i] = candidate[i];
      keymapRevision = seq;
      activeSlot = base;
      found = 1;
    }
  }
}

// Publish the request only after the complete control transfer has arrived.
// The foreground owns pending until it publishes the final status.
uint8_t keymapQueue(const __xdata uint8_t *bytes) {
  if (keymapStatus == KEYMAP_SAVING) return 0;
  for (uint8_t i = 0; i < KEYMAP_BYTES; ++i) pending[i] = bytes[i];
  keymapStatus = KEYMAP_SAVING;
  return 1;
}

static uint8_t writeChecked(uint8_t address, uint8_t value) {
  if (eeprom_read_byte(address) != value) {
    // The CH552 safe-mode unlock sequence must not be interrupted.
    __critical { eeprom_write_byte(address, value); }
  }
  return eeprom_read_byte(address) == value;
}

static uint8_t commitSlot(uint8_t base, uint8_t seq) {
  if (!writeChecked(base, 0) || !writeChecked(base + 1, seq)) return 0;
  uint8_t crc = crcByte(0, seq);
  for (uint8_t i = 0; i < KEYMAP_BYTES; ++i) {
    if (!writeChecked(base + 2 + i, pending[i])) return 0;
    crc = crcByte(crc, pending[i]);
  }
  return writeChecked(base + 2 + KEYMAP_BYTES, crc) && writeChecked(base, SLOT_MARKER);
}

void keymapService(void) {
  if (keymapStatus != KEYMAP_SAVING) return;
  if (!validMap(pending)) {
    keymapStatus = KEYMAP_INVALID;
    return;
  }

  for (uint8_t i = 0; i < KEYMAP_BYTES; ++i) {
    if (keymap[i] != pending[i]) {
      uint8_t target = activeSlot ^ SLOT_STRIDE;
      if (!commitSlot(target, keymapRevision + 1)) {
        keymapStatus = KEYMAP_FLASH_ERROR;
        return;
      }
      activeSlot = target;
      // EP0 must see either the old mapping or the entire new mapping.
      __critical {
        ++keymapRevision;
        for (uint8_t j = 0; j < KEYMAP_BYTES; ++j) keymap[j] = pending[j];
      }
      break;
    }
  }
  keymapStatus = KEYMAP_READY;
}
