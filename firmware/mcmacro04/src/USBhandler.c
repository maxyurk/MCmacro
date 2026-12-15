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
/*
 created by Deqing Sun for use with CH55xduino
 */

#include "USBhandler.h"
#include "keymap.h"

__xdata __at (EP0_ADDR) uint8_t Ep0Buffer[DEFAULT_ENDP0_SIZE];
__xdata __at (EP1_ADDR) uint8_t Ep1Buffer[USB_DMA_BANK_SIZE];
__xdata __at (EP2_ADDR) uint8_t Ep2Buffer[USB_DMA_BANK_SIZE];
#if (EP2_ADDR + USB_DMA_BANK_SIZE) > USER_USB_RAM
#error "Select USER CODE w/ 148B USB ram or larger."
#endif

volatile __xdata uint8_t UsbConfig;
volatile __xdata uint8_t keyboardProtocol = 1;
__xdata uint8_t keyboardLedStatus;
extern volatile __xdata uint8_t UpPoint1_Busy;
extern __xdata uint8_t HIDKey[8];
extern __xdata uint8_t MediaReport[2];

enum { IDLE, READ_DESCRIPTOR, READ_REPORT, WRITE_MAP, WRITE_LEDS, SET_ADDRESS };
static uint8_t controlState;
static uint16_t remaining;
static uint8_t offset;
static uint8_t newAddress;
static uint8_t idleRate[2];
static const __code uint8_t *descriptor;
static __xdata uint8_t report[CONFIG_REPORT_SIZE];

static inline void NOP_Process(void) {}

static void stallControl(void) {
  controlState = IDLE;
  UEP0_CTRL = bUEP_R_TOG | bUEP_T_TOG | UEP_R_RES_STALL | UEP_T_RES_STALL;
}

static uint8_t loadChunk(void) {
  uint8_t length = remaining > DEFAULT_ENDP0_SIZE ? DEFAULT_ENDP0_SIZE : remaining;
  for (uint8_t i = 0; i < length; ++i) {
    Ep0Buffer[i] = controlState == READ_DESCRIPTOR ? descriptor[offset] : report[offset];
    ++offset;
  }
  remaining -= length;
  return length;
}

static uint8_t beginRead(uint8_t state, uint8_t size) {
  if (remaining > size) remaining = size;
  controlState = state;
  return loadChunk();
}

static uint8_t getDescriptor(void) {
  uint8_t size;
  uint8_t type = UsbSetupBuf->wValueH;
  uint8_t index = UsbSetupBuf->wValueL;
  if (UsbSetupBuf->bRequestType == 0x80) {
    switch (type) {
      case DTYPE_Device:
        if (index) return 0xFF;
        descriptor = (const __code uint8_t *)&DeviceDescriptor;
        size = sizeof(DeviceDescriptor);
        break;
      case DTYPE_Configuration:
        if (index) return 0xFF;
        descriptor = (const __code uint8_t *)&ConfigurationDescriptor;
        size = sizeof(ConfigurationDescriptor);
        break;
      case DTYPE_String:
        switch (index) {
          case 0: descriptor = LanguageDescriptor; break;
          case 1: descriptor = (const __code uint8_t *)ManufacturerDescriptor; break;
          case 2: descriptor = (const __code uint8_t *)ProductDescriptor; break;
          default: return 0xFF;
        }
        size = descriptor[0];
        break;
      default: return 0xFF;
    }
  } else {
    uint8_t interface = UsbSetupBuf->wIndexL;
    if (UsbSetupBuf->bRequestType != 0x81 || index || UsbSetupBuf->wIndexH ||
        interface > CONFIG_INTERFACE) return 0xFF;
    const __code USB_HID_Descriptor_HID_t *hid = interface == CONFIG_INTERFACE
        ? &ConfigurationDescriptor.Config_HID : &ConfigurationDescriptor.HID_KeyboardHID;
    if (type == HID_DTYPE_HID) {
      descriptor = (const __code uint8_t *)hid;
      size = sizeof(USB_HID_Descriptor_HID_t);
    } else if (type == HID_DTYPE_Report) {
      descriptor = interface == CONFIG_INTERFACE ? ConfigReportDescriptor : ReportDescriptor;
      size = hid->HIDReportLength;
    } else {
      return 0xFF;
    }
  }
  return beginRead(READ_DESCRIPTOR, size);
}

static void resetEndpoints(void) {
  UEP1_CTRL = bUEP_AUTO_TOG | UEP_T_RES_NAK | UEP_R_RES_NAK;
  UEP2_CTRL = bUEP_AUTO_TOG | UEP_T_RES_NAK;
  UEP1_T_LEN = UEP2_T_LEN = 0;
  UpPoint1_Busy = 0;
}

static uint8_t standardRequest(void) {
  uint8_t type = UsbSetupBuf->bRequestType;
  uint8_t value = UsbSetupBuf->wValueL;
  uint8_t index = UsbSetupBuf->wIndexL;
  switch (UsbSetupBuf->bRequest) {
    case USB_GET_DESCRIPTOR: return getDescriptor();
    case USB_SET_ADDRESS:
      if (type != 0 || value > 127 || remaining) return 0xFF;
      newAddress = value;
      controlState = SET_ADDRESS;
      return 0;
    case USB_SET_CONFIGURATION:
      if (type != 0 || value > 1 || remaining) return 0xFF;
      resetEndpoints();
      UsbConfig = value;
      return 0;
    case USB_GET_CONFIGURATION:
      if (type != 0x80 || remaining != 1) return 0xFF;
      Ep0Buffer[0] = UsbConfig;
      return 1;
    case USB_GET_INTERFACE:
      if (type != 0x81 || index > CONFIG_INTERFACE || remaining != 1) return 0xFF;
      Ep0Buffer[0] = 0;
      return 1;
    case USB_SET_INTERFACE:
      return type == 1 && index <= CONFIG_INTERFACE && value == 0 && !remaining ? 0 : 0xFF;
    case USB_GET_STATUS: {
      if (remaining != 2) return 0xFF;
      uint8_t status = 0;
      if (type == 0x82) {
        if (index == KEYBOARD_EPADDR) status = (UEP1_CTRL & MASK_UEP_T_RES) == UEP_T_RES_STALL;
        else if (index == CONFIG_EPADDR) status = (UEP2_CTRL & MASK_UEP_T_RES) == UEP_T_RES_STALL;
        else if (index != 0 && index != 0x80) return 0xFF;
      } else if (type != 0x80 && type != 0x81) return 0xFF;
      Ep0Buffer[0] = status;
      Ep0Buffer[1] = 0;
      return 2;
    }
    case USB_CLEAR_FEATURE:
    case USB_SET_FEATURE: {
      if (type != 2 || value || UsbSetupBuf->wValueH || remaining) return 0xFF;
      uint8_t response = UsbSetupBuf->bRequest == USB_SET_FEATURE ? UEP_T_RES_STALL : UEP_T_RES_NAK;
      if (index == KEYBOARD_EPADDR) {
        UEP1_CTRL = (UEP1_CTRL & ~(MASK_UEP_T_RES | bUEP_T_TOG)) | response;
        UpPoint1_Busy = 0;
      } else if (index == CONFIG_EPADDR) {
        UEP2_CTRL = (UEP2_CTRL & ~(MASK_UEP_T_RES | bUEP_T_TOG)) | response;
      } else return 0xFF;
      return 0;
    }
    default: return 0xFF;
  }
}

static uint8_t hidRequest(void) {
  uint8_t interface = UsbSetupBuf->wIndexL;
  uint8_t type = UsbSetupBuf->wValueH;
  uint8_t id = UsbSetupBuf->wValueL;
  uint8_t direction = UsbSetupBuf->bRequestType;
  uint8_t request = UsbSetupBuf->bRequest;
  if (UsbSetupBuf->wIndexH || interface > CONFIG_INTERFACE || !UsbConfig) return 0xFF;
  if (request == HID_SET_IDLE && direction == 0x21 && !remaining) {
    idleRate[interface] = type;
    return 0;
  }
  if (request == HID_GET_IDLE && direction == 0xA1 && remaining == 1) {
    Ep0Buffer[0] = idleRate[interface];
    return 1;
  }

  if (interface == CONFIG_INTERFACE) {
    if (type != 3 || id != CONFIG_REPORT_ID) return 0xFF;
    if (request == HID_GET_REPORT && direction == 0xA1) {
      // Snapshot once so both EP0 packets come from the same committed map.
      report[0] = CONFIG_REPORT_ID;
      report[1] = CONFIG_SIGNATURE;
      report[2] = KEYMAP_VERSION;
      report[3] = keymapStatus;
      report[4] = keymapRevision;
      for (uint8_t i = 0; i < KEYMAP_BYTES; ++i) report[5 + i] = keymap[i];
      return beginRead(READ_REPORT, sizeof(report));
    }
    if (request == HID_SET_REPORT && direction == 0x21 &&
        remaining == sizeof(report) && keymapStatus != KEYMAP_SAVING) {
      controlState = WRITE_MAP;
      return 0;
    }
    return 0xFF;
  }

  switch (request) {
    case HID_GET_PROTOCOL:
      if (direction != 0xA1 || remaining != 1) return 0xFF;
      Ep0Buffer[0] = keyboardProtocol;
      return 1;
    case HID_SET_PROTOCOL:
      if (direction != 0x21 || remaining || type || id > 1) return 0xFF;
      keyboardProtocol = id;
      return 0;
    case HID_GET_REPORT:
      if (direction != 0xA1) return 0xFF;
      if (id == keyboardProtocol) {
        uint8_t prefix = keyboardProtocol; // boot protocol has no report IDs
        report[0] = id;
        if (type == 1) {
          for (uint8_t i = 0; i < 8; ++i) report[prefix + i] = HIDKey[i];
          return beginRead(READ_REPORT, prefix + 8);
        }
        if (type == 2) {
          report[prefix] = keyboardLedStatus;
          return beginRead(READ_REPORT, prefix + 1);
        }
      } else if (keyboardProtocol && id == 2 && type == 1) {
        report[0] = id;
        report[1] = MediaReport[0];
        report[2] = MediaReport[1];
        return beginRead(READ_REPORT, 3);
      }
      return 0xFF;
    case HID_SET_REPORT:
      if (direction != 0x21 || type != 2 || id != keyboardProtocol ||
          remaining != keyboardProtocol + 1) return 0xFF;
      controlState = WRITE_LEDS;
      return 0;
    default: return 0xFF;
  }
}

void USB_EP0_SETUP(void) {
  controlState = IDLE; // A new SETUP cancels the previous data stage.
  offset = 0;
  uint8_t length = 0xFF;
  if (USB_RX_LEN == sizeof(USB_SETUP_REQ)) {
    remaining = ((uint16_t)UsbSetupBuf->wLengthH << 8) | UsbSetupBuf->wLengthL;
    switch (UsbSetupBuf->bRequestType & USB_REQ_TYP_MASK) {
      case USB_REQ_TYP_STANDARD: length = standardRequest(); break;
      case USB_REQ_TYP_CLASS: length = hidRequest(); break;
    }
  }
  if (length == 0xFF) {
    stallControl();
    return;
  }
  UEP0_T_LEN = length;
  uint8_t tx = controlState == WRITE_MAP || controlState == WRITE_LEDS ? UEP_T_RES_NAK : UEP_T_RES_ACK;
  UEP0_CTRL = bUEP_R_TOG | bUEP_T_TOG | UEP_R_RES_ACK | tx;
}

void USB_EP0_IN(void) {
  if (controlState == READ_DESCRIPTOR || controlState == READ_REPORT) {
    UEP0_T_LEN = loadChunk();
    UEP0_CTRL ^= bUEP_T_TOG;
  } else {
    if (controlState == SET_ADDRESS) USB_DEV_AD = (USB_DEV_AD & bUDA_GP_BIT) | newAddress;
    controlState = IDLE;
    UEP0_T_LEN = 0;
    UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
  }
}

void USB_EP0_OUT(void) {
  if (!U_TOG_OK) return; // Duplicate packet from a retransmission.
  if (controlState == WRITE_MAP) {
    uint8_t expected = remaining > DEFAULT_ENDP0_SIZE ? DEFAULT_ENDP0_SIZE : remaining;
    if (!expected || USB_RX_LEN != expected) {
      stallControl();
      return;
    }
    for (uint8_t i = 0; i < expected; ++i) report[offset++] = Ep0Buffer[i];
    remaining -= expected;
    UEP0_CTRL ^= bUEP_R_TOG;
    if (remaining) return;
    if (report[0] != CONFIG_REPORT_ID || report[1] != CONFIG_SIGNATURE ||
        report[2] != KEYMAP_VERSION || report[3] != KEYMAP_READY ||
        report[4] != keymapRevision || !keymapQueue(&report[5])) {
      stallControl();
      return;
    }
  } else if (controlState == WRITE_LEDS) {
    if (USB_RX_LEN != remaining || (keyboardProtocol && Ep0Buffer[0] != 1)) {
      stallControl();
      return;
    }
    keyboardLedStatus = Ep0Buffer[keyboardProtocol];
    UEP0_CTRL ^= bUEP_R_TOG;
  } else {
    controlState = IDLE; // status OUT after a control read
    UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
    return;
  }
  controlState = IDLE;
  UEP0_T_LEN = 0;
  UEP0_CTRL = (UEP0_CTRL & bUEP_R_TOG) | bUEP_T_TOG | UEP_R_RES_ACK | UEP_T_RES_ACK; // DATA1 status IN
}

#pragma save
#pragma nooverlay
void USBInterrupt(void) { // inline not really working in multiple files in SDCC
  if (UIF_TRANSFER) {
    // Dispatch to service functions
    __data uint8_t callIndex = USB_INT_ST & MASK_UIS_ENDP;
    switch (USB_INT_ST & MASK_UIS_TOKEN) {
    case UIS_TOKEN_OUT: { // SDCC will take IRAM if array of function pointer is
                          // used.
      switch (callIndex) {
      case 0:
        EP0_OUT_Callback();
        break;
      case 1:
        EP1_OUT_Callback();
        break;
      case 2:
        EP2_OUT_Callback();
        break;
      case 3:
        EP3_OUT_Callback();
        break;
      case 4:
        EP4_OUT_Callback();
        break;
      default:
        break;
      }
    } break;
    case UIS_TOKEN_SOF: { // SDCC will take IRAM if array of function pointer is
                          // used.
      switch (callIndex) {
      case 0:
        EP0_SOF_Callback();
        break;
      case 1:
        EP1_SOF_Callback();
        break;
      case 2:
        EP2_SOF_Callback();
        break;
      case 3:
        EP3_SOF_Callback();
        break;
      case 4:
        EP4_SOF_Callback();
        break;
      default:
        break;
      }
    } break;
    case UIS_TOKEN_IN: { // SDCC will take IRAM if array of function pointer is
                         // used.
      switch (callIndex) {
      case 0:
        EP0_IN_Callback();
        break;
      case 1:
        EP1_IN_Callback();
        break;
      case 2:
        EP2_IN_Callback();
        break;
      case 3:
        EP3_IN_Callback();
        break;
      case 4:
        EP4_IN_Callback();
        break;
      default:
        break;
      }
    } break;
    case UIS_TOKEN_SETUP: { // SDCC will take IRAM if array of function pointer
                            // is used.
      switch (callIndex) {
      case 0:
        EP0_SETUP_Callback();
        break;
      case 1:
        EP1_SETUP_Callback();
        break;
      case 2:
        EP2_SETUP_Callback();
        break;
      case 3:
        EP3_SETUP_Callback();
        break;
      case 4:
        EP4_SETUP_Callback();
        break;
      default:
        break;
      }
    } break;
    }

    UIF_TRANSFER = 0; // Clear interrupt flag
  }

  // Device mode USB bus reset
  if (UIF_BUS_RST) {
    UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
    resetEndpoints();
    controlState = IDLE;
    keyboardProtocol = 1;
    idleRate[0] = idleRate[1] = 0;

    USB_DEV_AD = 0x00;
    UIF_SUSPEND = 0;
    UIF_TRANSFER = 0;
    UIF_BUS_RST = 0;

    UsbConfig = 0;

    // Clear interrupt flag
  }

  // USB bus suspend / wake up
  if (UIF_SUSPEND) {
    UIF_SUSPEND = 0;
    if (USB_MIS_ST & bUMS_SUSPEND) { // Suspend

      // while ( XBUS_AUX & bUART0_TX );                    // Wait for Tx
      // SAFE_MOD = 0x55;
      // SAFE_MOD = 0xAA;
      // WAKE_CTRL = bWAK_BY_USB | bWAK_RXD0_LO;    // Wake up by USB or RxD0
      // PCON |= PD; // Chip sleep SAFE_MOD = 0x55; SAFE_MOD = 0xAA; WAKE_CTRL =
      // 0x00;

    } else {             // Unexpected interrupt, not supposed to happen !
      USB_INT_FG = 0xFF; // Clear interrupt flag
    }
  }
}
#pragma restore

void USBDeviceCfg() {
  USB_CTRL = 0x00;            // Clear USB control register
  USB_CTRL &= ~bUC_HOST_MODE; // This bit is the device selection mode
  USB_CTRL |= bUC_DEV_PU_EN | bUC_INT_BUSY |
              bUC_DMA_EN; // USB device and internal pull-up enable,
                          // automatically return to NAK before interrupt flag
                          // is cleared during interrupt
  USB_DEV_AD = 0x00;      // Device address initialization
  //     USB_CTRL |= bUC_LOW_SPEED;
  //     UDEV_CTRL |= bUD_LOW_SPEED; //Run for 1.5M
  USB_CTRL &= ~bUC_LOW_SPEED;
  UDEV_CTRL &= ~bUD_LOW_SPEED; // Select full speed 12M mode, default mode
#if defined(CH551) || defined(CH552) || defined(CH549)
  UDEV_CTRL = bUD_PD_DIS; // Disable DP/DM pull-down resistor
#endif
#if defined(CH559)
  UDEV_CTRL = bUD_DP_PD_DIS; // Disable DP/DM pull-down resistor
#endif
  UDEV_CTRL |= bUD_PORT_EN; // Enable physical port
}

void USBDeviceIntCfg() {
  USB_INT_EN |= bUIE_SUSPEND;  // Enable device hang interrupt
  USB_INT_EN |= bUIE_TRANSFER; // Enable USB transfer completion interrupt
  USB_INT_EN |= bUIE_BUS_RST;  // Enable device mode USB bus reset interrupt
  USB_INT_FG |= 0x1F;          // Clear interrupt flag
  IE_USB = 1;                  // Enable USB interrupt
  EA = 1;                      // Enable global interrupts
}

void USBDeviceEndPointCfg() {
#if defined(CH559)
  // CH559 use differend endianness for these registers
  UEP0_DMA_H = ((uint16_t)Ep0Buffer >> 8); // Endpoint 0 data transfer address
  UEP0_DMA_L = ((uint16_t)Ep0Buffer >> 0); // Endpoint 0 data transfer address
  UEP1_DMA_H = ((uint16_t)Ep1Buffer >> 8); // Endpoint 1 data transfer address
  UEP1_DMA_L = ((uint16_t)Ep1Buffer >> 0); // Endpoint 1 data transfer address
#else
  UEP0_DMA = (uint16_t)Ep0Buffer; // Endpoint 0 data transfer address
  UEP1_DMA = (uint16_t)Ep1Buffer; // Endpoint 1 data transfer address
#endif

#if defined(CH559)
  UEP2_DMA_H = ((uint16_t)Ep2Buffer >> 8);
  UEP2_DMA_L = (uint16_t)Ep2Buffer;
#else
  UEP2_DMA = (uint16_t)Ep2Buffer;
#endif
  // Config transfers use EP0. The required interrupt IN endpoint stays NAK.
  UEP2_3_MOD = bUEP2_TX_EN;
  UEP4_1_MOD = bUEP1_TX_EN;
  resetEndpoints();
  UEP0_CTRL =
      UEP_R_RES_ACK | UEP_T_RES_NAK; // Manual flip, OUT transaction returns
                                     // ACK, IN transaction returns NAK
}
