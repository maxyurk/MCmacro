#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "Arduino.h"
#include "keymap.h"

static uint8_t flash[128];
static int writesLeft = -1;
static unsigned writes;

uint8_t eeprom_read_byte(uint8_t address) {
  assert(address < sizeof(flash));
  return flash[address];
}

void eeprom_write_byte(uint8_t address, uint8_t value) {
  assert(address < sizeof(flash));
  if (writesLeft == 0) return;
  if (writesLeft > 0) --writesLeft;
  flash[address] = value;
  ++writes;
}

static void save(const uint8_t *map) {
  assert(keymapQueue(map));
  assert(!keymapQueue(map)); // one writer at a time
  keymapService();
}

static void expectMap(const uint8_t *expected) {
  for (unsigned i = 0; i < KEYMAP_BYTES; ++i) assert(keymap[i] == expected[i]);
}

int main(void) {
  const uint8_t defaults[] = {1, 0x19, 1, 6, 1, 0x1d, 1, 0x1c};
  uint8_t first[] = {8, 6, 10, 0x1d, KEYMAP_MEDIA, 0xe9, 0, 0};
  uint8_t second[] = {1, 0x3a, 2, 0x16, 4, 0x1c, 8, 0x73};
  memset(flash, 0xff, sizeof(flash));
  keymapInit();
  expectMap(defaults);
  save(first);
  assert(keymapStatus == KEYMAP_READY);
  keymapInit();
  expectMap(first);
  unsigned before = writes;
  save(first);
  assert(writes == before);

  uint8_t backup[sizeof(flash)];
  memcpy(backup, flash, sizeof(flash));
  // Interrupt a replacement at every write, including invalidating and
  // committing the record. The previous or the entire new map must survive.
  for (int cut = 0; cut <= 12; ++cut) {
    memcpy(flash, backup, sizeof(flash));
    keymapInit();
    writesLeft = cut;
    save(second);
    uint8_t committed = keymapStatus == KEYMAP_READY;
    writesLeft = -1;
    keymapInit();
    expectMap(committed ? second : first);
    assert(keymapRevision == (committed ? 2 : 1));
  }

  // Reject malformed bindings even when the USB framing is valid.
  second[0] = 0x40;
  save(second);
  assert(keymapStatus == KEYMAP_INVALID);
  keymapInit();
  assert(keymap[0] == 1);
  second[0] = 1;
  for (unsigned i = 0; i < 260; ++i) {
    uint8_t revision = keymapRevision;
    second[1] = (uint8_t)(4 + (i % 2));
    save(second);
    keymapInit();
    expectMap(second);
    assert(keymapRevision == (uint8_t)(revision + 1));
  }
  puts("DataFlash reboot, validation, duplicate writes, interruption and generation rollover passed.");
}
