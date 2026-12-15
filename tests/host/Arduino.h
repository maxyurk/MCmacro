// Host-only substitute for the CH55xDuino EEPROM functions used by keymap.c.
#ifndef MCMACRO_TEST_ARDUINO_H
#define MCMACRO_TEST_ARDUINO_H
#include <stdint.h>
#define __code
#define __xdata
#define __critical
uint8_t eeprom_read_byte(uint8_t address);
void eeprom_write_byte(uint8_t address, uint8_t value);
#endif
