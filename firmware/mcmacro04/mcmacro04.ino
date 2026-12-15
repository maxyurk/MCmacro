/*
 * MCmacro04 Firmware
 * 
 * Description:
 * This firmware is for MCmacro04
 * 
 * Author: QuadState
 * License: MIT License
 * Project URL: https://github.com/QuadState/MCmacro
 * 
 * USB descriptor handling is based on CH55xduino's HID keyboard example by Deqing Sun:
 * https://github.com/DeqingSun/ch55xduino/tree/ch55xduino/ch55xduino/ch55x/libraries/Generic_Examples/examples/05.USB/HidKeyboard
 * 
 * Media key (Consumer Control) functionality was independently implemented,
 * although a similar approach exists in CH55xduino examples.
 * 
 * Application logic and key assignments are original.
 * 
 * Created: 2025
 */

#include "src/USBHIDKeyboard.h"

#include "src/keymap.h"

#define STABLE_THRESHOLD 5

// Keycap side, USB at the top: SW2, SW1, SW4, SW3.
const uint8_t keyPins[KEY_COUNT] = { 15, 14, 16, 17 };

typedef enum { RELEASED,
               PRESSED } ButtonState;

typedef struct {
  ButtonState state;
  uint8_t stableCount;
} SwitchState;

SwitchState switchStates[KEY_COUNT];

void handleKeyPress(uint8_t index) {
  uint8_t mods = keymap[2 * index];
  uint8_t usage = keymap[2 * index + 1];
  if (!usage) return;
  if (mods == KEYMAP_MEDIA) {
    MediaKey_press(usage);
    delay(10);
    MediaKey_release();
  } else {
    Keyboard_shortcut(mods, usage);
    delay(10);
    Keyboard_releaseAll();
  }
}

// Initialize pins and USB
void setup(void) {
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    pinMode(keyPins[i], INPUT); // R5–R8 pull down; the switch connects to VBUS.
    switchStates[i].state = RELEASED;
    switchStates[i].stableCount = 0;
  }
  keymapInit();
  USBInit();
}

// Main loop
void loop(void) {
  keymapService();
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    bool pressed = (digitalRead(keyPins[i]) == HIGH);
    SwitchState *sw = &switchStates[i];

    if (sw->state == RELEASED) {
      if (pressed) {
        if (++sw->stableCount >= STABLE_THRESHOLD) {
          sw->state = PRESSED;
          sw->stableCount = 0;
          handleKeyPress(i);
        }
      } else {
        sw->stableCount = 0;
      }
    } else  {
      if (!pressed) {
        if (++sw->stableCount >= STABLE_THRESHOLD) {
          sw->state = RELEASED;
          sw->stableCount = 0;
        }
      } else {
        sw->stableCount = 0;
      }
    }
  }
  delay(1);
}


