#include "Descriptors.h"
#include "ReportDescriptors.inc"

_Static_assert(sizeof(switch_usb_configuration_descriptor) == 73, "configuration length");
_Static_assert(sizeof(switch_usb_report_descriptor) == 86, "pad descriptor length");
_Static_assert(sizeof(keyboard_usb_report_descriptor) == 64, "keyboard descriptor length");
static const USB_Descriptor_String_t PROGMEM lang = USB_STRING_DESCRIPTOR_ARRAY(LANGUAGE_ID_ENG);
static const USB_Descriptor_String_t PROGMEM maker = USB_STRING_DESCRIPTOR(L"CivSwitch");
static const USB_Descriptor_String_t PROGMEM product = USB_STRING_DESCRIPTOR(L"TeensyInputDevice");

uint16_t CALLBACK_USB_GetDescriptor(uint16_t value, uint16_t interface, const void** const address) {
  *address = NULL;
  switch (value) {
    case DTYPE_Device << 8:
      *address = switch_usb_device_descriptor; return sizeof(switch_usb_device_descriptor);
    case DTYPE_Configuration << 8:
      *address = switch_usb_configuration_descriptor; return sizeof(switch_usb_configuration_descriptor);
    case (DTYPE_String << 8): *address = &lang; break;
    case (DTYPE_String << 8) | STRING_ID_Manufacturer: *address = &maker; break;
    case (DTYPE_String << 8) | STRING_ID_Product: *address = &product; break;
    case HID_DTYPE_HID << 8:
      if (interface > 1) return NO_DESCRIPTOR;
      *address = switch_usb_configuration_descriptor + (interface == INTERFACE_ID_Keyboard ? 50 : 18);
      return sizeof(USB_HID_Descriptor_HID_t);
    case HID_DTYPE_Report << 8:
      if (interface == INTERFACE_ID_Keyboard) {
        *address = keyboard_usb_report_descriptor; return sizeof(keyboard_usb_report_descriptor);
      }
      if (interface != INTERFACE_ID_Gamepad) return NO_DESCRIPTOR;
      *address = switch_usb_report_descriptor; return sizeof(switch_usb_report_descriptor);
    default: return NO_DESCRIPTOR;
  }
  return pgm_read_byte(*address);
}
