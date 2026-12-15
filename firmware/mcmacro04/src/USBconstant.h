/*
 * MCmacro USB HID Keyboard Firmware
 * 
 * Based on: CH55xduino (https://github.com/DeqingSun/ch55xduino)
 * Original files: Generic_Examples/05.USB/HidKeyboard
 * 
 * Modified by: QuadState
 * Project URL: https://github.com/QuadState/MCmacro
 * License: MIT (firmware)
 *
 * Description:
 * - USB HID implementation for CH552 microcontroller
 * - Supports basic 6KRO keyboard and consumer key operations
 *
 * MIT License applies unless otherwise noted.
 */
#ifndef __USB_CONST_DATA_H__
#define __USB_CONST_DATA_H__

// clang-format off
#include <stdint.h>
#include "keymap.h"
#include "include/ch5xx.h"
#include "include/ch5xx_usb.h"
#include "usbCommonDescriptors/StdDescriptors.h"
#include "usbCommonDescriptors/HIDClassCommon.h"
// clang-format on

#define EP0_ADDR 0
#define EP1_ADDR 10

#define KEYBOARD_EPADDR 0x81
// Report protocol adds a report ID to the eight-byte keyboard packet.
#define KEYBOARD_EPSIZE 16
#define CONFIG_INTERFACE 1
#define CONFIG_EPADDR 0x82
#define USB_DMA_BANK_SIZE 64
#define EP2_ADDR (EP1_ADDR + USB_DMA_BANK_SIZE)
#define CONFIG_EPSIZE 8
#define CONFIG_REPORT_ID 3
#define CONFIG_SIGNATURE 0x4D
// ID, signature, version, status, revision and four {modifier, usage} pairs.
#define CONFIG_REPORT_SIZE (5 + KEYMAP_BYTES)

/** Type define for the device configuration descriptor structure. This must be
 * defined in the application code, as the configuration descriptor contains
 * several sub-descriptors which vary between devices, and which describe the
 * device's usage to the host.
 */
typedef struct {
  USB_Descriptor_Configuration_Header_t Config;

  // Keyboard HID Interface
  USB_Descriptor_Interface_t HID_Interface;
  USB_HID_Descriptor_HID_t HID_KeyboardHID;
  USB_Descriptor_Endpoint_t HID_ReportINEndpoint;
  USB_Descriptor_Interface_t Config_Interface;
  USB_HID_Descriptor_HID_t Config_HID;
  USB_Descriptor_Endpoint_t Config_INEndpoint;
} USB_Descriptor_Configuration_t;

extern __code USB_Descriptor_Device_t DeviceDescriptor;
extern __code USB_Descriptor_Configuration_t ConfigurationDescriptor;
extern __code uint8_t ReportDescriptor[];
extern __code uint8_t ConfigReportDescriptor[];
extern __code uint8_t LanguageDescriptor[];
extern __code uint16_t ProductDescriptor[];
extern __code uint16_t ManufacturerDescriptor[];

#endif
