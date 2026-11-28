
#ifndef DESCRIPTORS_H
#define DESCRIPTORS_H

#include <LUFA/Drivers/USB/USB.h>
#include <avr/pgmspace.h>

#define GAMEPAD_IN_EPADDR  (ENDPOINT_DIR_IN | 1)
#define GAMEPAD_OUT_EPADDR (ENDPOINT_DIR_OUT | 2)
#define KEYBOARD_IN_EPADDR (ENDPOINT_DIR_IN | 3)
#define KEYBOARD_OUT_EPADDR (ENDPOINT_DIR_OUT | 4)
#define GAMEPAD_EPSIZE 64
#define KEYBOARD_EPSIZE 8
#define DTYPE_HID 0x21
#define DTYPE_Report 0x22

enum InterfaceDescriptors_t {
  INTERFACE_ID_Gamepad = 0,
  INTERFACE_ID_Keyboard = 1,
};

enum StringDescriptors_t {
  STRING_ID_Language = 0,
  STRING_ID_Manufacturer = 1,
  STRING_ID_Product = 2,
};

uint16_t CALLBACK_USB_GetDescriptor(const uint16_t wValue,
                                    const uint16_t wIndex,
                                    const void** const DescriptorAddress)
  ATTR_WARN_UNUSED_RESULT ATTR_NON_NULL_PTR_ARG(3);

#endif
