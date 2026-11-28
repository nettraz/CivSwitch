

#ifndef SwitchConsts_h
#define SwitchConsts_h

#include <stdint.h>

typedef struct __attribute__((packed)) {
  uint16_t buttons;
  uint8_t hat, lx, ly, rx, ry, vendor;
} SwitchUsbReport;

typedef struct __attribute__((packed)) {
  uint8_t modifier;
  uint8_t reserved;
  uint8_t keycode[6];
} KeyboardReport;

#define SWITCH_USB_HAT_UP 0x00
#define SWITCH_USB_HAT_UPRIGHT 0x07
#define SWITCH_USB_HAT_RIGHT 0x06
#define SWITCH_USB_HAT_DOWNRIGHT 0x05
#define SWITCH_USB_HAT_DOWN 0x04
#define SWITCH_USB_HAT_DOWNLEFT 0x03
#define SWITCH_USB_HAT_LEFT 0x02
#define SWITCH_USB_HAT_UPLEFT 0x01
#define SWITCH_USB_HAT_NOTHING 0x08

#define SWITCH_USB_MASK_Y (1U << 0)
#define SWITCH_USB_MASK_B (1U << 1)
#define SWITCH_USB_MASK_A (1U << 2)
#define SWITCH_USB_MASK_X (1U << 3)
#define SWITCH_USB_MASK_L (1U << 4)
#define SWITCH_USB_MASK_R (1U << 5)
#define SWITCH_USB_MASK_ZL (1U << 6)
#define SWITCH_USB_MASK_ZR (1U << 7)
#define SWITCH_USB_MASK_MINUS (1U << 8)
#define SWITCH_USB_MASK_PLUS (1U << 9)
#define SWITCH_USB_MASK_L3 (1U << 10)
#define SWITCH_USB_MASK_R3 (1U << 11)
#define SWITCH_USB_MASK_HOME (1U << 12)
#define SWITCH_USB_MASK_CAPTURE (1U << 13)

#define SWITCH_USB_JOYSTICK_MIN 0x00
#define SWITCH_USB_JOYSTICK_MID 0x80
#define SWITCH_USB_JOYSTICK_MAX 0xFF

#endif
