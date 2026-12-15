#ifndef MCMACRO_KEYMAP_H
#define MCMACRO_KEYMAP_H

#include <stdint.h>

#define KEY_COUNT 4
#define KEYMAP_BYTES (2 * KEY_COUNT)
#define KEYMAP_MEDIA 0x80
#define KEYMAP_VERSION 1

enum {
  KEYMAP_READY,
  KEYMAP_SAVING,
  KEYMAP_INVALID,
  KEYMAP_FLASH_ERROR
};

// In keycap-view order, USB at the top. Each pair is {modifier mask, HID usage}.
// A first byte of KEYMAP_MEDIA selects the Consumer page instead.
extern volatile __xdata uint8_t keymap[KEYMAP_BYTES];
extern volatile __xdata uint8_t keymapStatus;
extern volatile __xdata uint8_t keymapRevision;

void keymapInit(void);
void keymapService(void);
uint8_t keymapQueue(const __xdata uint8_t *bytes); // called only by EP0

#endif
