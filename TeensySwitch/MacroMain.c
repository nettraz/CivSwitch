// TeensySwitch MacroMain.c - replays the Civ7 chat/XSS payload bytecode as a
// composite USB HID device (HORI Pokken gamepad interface 0 + boot keyboard
// interface 1). The macro script lives in macro_bytecode.h (PROGMEM), see
// tools/payload_to_bytecode.py for the stream format.

#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/power.h>
#include <avr/wdt.h>
#include <string.h>

#include "Descriptors.h"
#include "SwitchConsts.h"
#include "macro_bytecode.h"

// Teensy 2.0++ on-board LED is PORTD bit 6.
#define LED_PIN_DDR DDRD
#define LED_PIN_PORT PORTD
#define LED_PIN_MASK (1 << 6)

// Bytecode opcodes (must match tools/payload_to_bytecode.py); the 3-bit
// duration index lives in bits 2-4 of the opcode byte.
#define OP_END 0x00
#define OP_KEYS 0x01
#define OP_WAIT 0x02
#define OP_PAD_A 0x03

// Playback starts this many milliseconds after boot.
#define MACRO_START_DELAY_MS 1000

// Gamepad reports are repeated (ECHOES) so each press lands inside the
// Switch's input-polling tolerances; keyboard reports go straight out.
#define PAD_ECHOES 3

static volatile uint32_t _millis;

// millis() from a Timer0 overflow ISR (Timer0 is not used by LUFA here).
ISR(TIMER0_OVF_vect) { _millis++; }

static uint32_t millis(void) {
  uint8_t sreg = SREG;
  cli();
  uint32_t m = _millis;
  SREG = sreg;
  return m;
}

static void millis_init(void) {
  // 16 MHz / 64 = 250 kHz; overflow every 256 ticks -> 1.024 ms per tick.
  // The ISR simply counts overflows; the ~2.4 % drift is acceptable for
  // these (hardware-tested) macro timings.
  TCCR0A = 0;
  TCCR0B = (1 << CS01) | (1 << CS00);  // prescale 64
  TIMSK0 = (1 << TOIE0);
}

static USB_ClassInfo_HID_Device_t pad = { .Config = {
  .InterfaceNumber = INTERFACE_ID_Gamepad,
  .ReportINEndpoint = { .Address = GAMEPAD_IN_EPADDR, .Size = GAMEPAD_EPSIZE, .Banks = 1 },
  .PrevReportINBufferSize = sizeof(SwitchUsbReport)
} };
static USB_ClassInfo_HID_Device_t keyboard = { .Config = {
  .InterfaceNumber = INTERFACE_ID_Keyboard,
  .ReportINEndpoint = { .Address = KEYBOARD_IN_EPADDR, .Size = KEYBOARD_EPSIZE, .Banks = 1 },
  .PrevReportINBufferSize = sizeof(KeyboardReport)
} };

// --- macro interpreter state ---
static bool _running;
static bool _finished;
static uint16_t _pc;         // byte offset into MACRO_BYTECODE
static uint32_t _stepEnd;    // millis() time when the current op completes
static SwitchUsbReport _padReport;
static KeyboardReport _kbdReport;
static uint8_t _padEcho;     // remaining sends of the current pad report

static void neutralPad(void) {
  _padReport.buttons = 0;
  _padReport.hat = SWITCH_USB_HAT_NOTHING;
  _padReport.lx = SWITCH_USB_JOYSTICK_MID;
  _padReport.ly = SWITCH_USB_JOYSTICK_MID;
  _padReport.rx = SWITCH_USB_JOYSTICK_MID;
  _padReport.ry = SWITCH_USB_JOYSTICK_MID;
  _padReport.vendor = 0;
  _padEcho = PAD_ECHOES;
}

static void neutralOutputs(void) {
  memset(&_kbdReport, 0, sizeof(_kbdReport));
  neutralPad();
  _padEcho = 0;  // no active press to echo
}

// Fetch the 16-bit duration for table index `d` from PROGMEM.
static uint16_t stepDuration(uint8_t d) {
  return pgm_read_word(&MACRO_DURATIONS[d]);
}

// Execute ops until one is in effect (its hold time started). Returns false
// once OP_END (or the end of the stream) is reached.
static bool loadNextOp(uint32_t now) {
  for (;;) {
    if (_pc >= MACRO_BYTECODE_LEN) return false;
    uint8_t op = macroBytecodeRead(_pc++);
    if (op == OP_END) return false;
    uint8_t d = op >> 2;
    switch (op & 0x03) {
      case 1: {  // KEYS: hold key with optional Shift
        uint8_t k = macroBytecodeRead(_pc++);
        memset(&_kbdReport, 0, sizeof(_kbdReport));
        _kbdReport.modifier = (k & 0x80) ? 0x02 : 0;  // HID Left Shift
        _kbdReport.keycode[0] = k & 0x7F;
        _padReport.buttons = 0;  // pad back to neutral during typing
        _stepEnd = now + stepDuration(d);
        return true;
      }
      case 2:  // WAIT: release everything
        neutralOutputs();
        _stepEnd = now + stepDuration(d);
        return true;
      case 3:  // PAD_A: press gamepad A
        memset(&_kbdReport, 0, sizeof(_kbdReport));
        neutralPad();
        _padReport.buttons = SWITCH_USB_MASK_A;
        _stepEnd = now + stepDuration(d);
        return true;
      default:  // reserved; treat as end
        return false;
    }
  }
}

static void macroStop(void) {
  _finished = true;
  neutralOutputs();
  LED_PIN_PORT &= ~LED_PIN_MASK;
}

static void macroTick(void) {
  if (_finished) return;
  uint32_t now = millis();
  if (!_running) {
    if (now < MACRO_START_DELAY_MS) return;  // armed, outputs stay neutral
    _running = true;
    LED_PIN_PORT |= LED_PIN_MASK;
    _pc = 0;
    if (!loadNextOp(now)) macroStop();
    return;
  }
  if (now >= _stepEnd && !loadNextOp(now)) macroStop();
}

// --- LUFA HID callbacks ---

void EVENT_USB_Device_ConfigurationChanged(void) {
  HID_Device_ConfigureEndpoints(&pad);
  Endpoint_ConfigureEndpoint(GAMEPAD_OUT_EPADDR, EP_TYPE_INTERRUPT, GAMEPAD_EPSIZE, 1);
  HID_Device_ConfigureEndpoints(&keyboard);
  Endpoint_ConfigureEndpoint(KEYBOARD_OUT_EPADDR, EP_TYPE_INTERRUPT, KEYBOARD_EPSIZE, 1);
  USB_Device_EnableSOFEvents();
}

void EVENT_USB_Device_StartOfFrame(void) {
  HID_Device_MillisecondElapsed(&pad);
  HID_Device_MillisecondElapsed(&keyboard);
}

void EVENT_USB_Device_ControlRequest(void) {
  HID_Device_ProcessControlRequest(&pad);
  HID_Device_ProcessControlRequest(&keyboard);
}

bool CALLBACK_HID_Device_CreateHIDReport(USB_ClassInfo_HID_Device_t* iface, uint8_t* id,
  const uint8_t type, void* data, uint16_t* size) {
  (void)id; (void)type;
  macroTick();
  if (iface == &pad) {
    memcpy(data, &_padReport, sizeof(_padReport));
    *size = sizeof(_padReport);
    // ECHOES: send the press 3 times, then drop back to neutral so the
    // next tick's report releases A.
    if (_padEcho > 0 && --_padEcho == 0 && _padReport.buttons != 0) {
      _padReport.buttons = 0;
    }
  } else {
    memcpy(data, &_kbdReport, sizeof(_kbdReport));
    *size = sizeof(_kbdReport);
  }
  return true;
}

void CALLBACK_HID_Device_ProcessHIDReport(USB_ClassInfo_HID_Device_t* iface, const uint8_t id,
  const uint8_t type, const void* data, const uint16_t size) {
  (void)iface; (void)id; (void)type; (void)data; (void)size;
}

int main(void) {
  MCUSR &= ~_BV(WDRF);
  wdt_disable();
  clock_prescale_set(clock_div_1);
  millis_init();
  LED_PIN_DDR |= LED_PIN_MASK;
  LED_PIN_PORT &= ~LED_PIN_MASK;
  neutralOutputs();
  USB_Init();
  GlobalInterruptEnable();
  for (;;) {
    USB_USBTask();
    if (USB_DeviceState != DEVICE_STATE_Configured) continue;
    HID_Device_USBTask(&pad);
    HID_Device_USBTask(&keyboard);
    Endpoint_SelectEndpoint(GAMEPAD_OUT_EPADDR);
    if (Endpoint_IsOUTReceived()) Endpoint_ClearOUT();
    Endpoint_SelectEndpoint(KEYBOARD_OUT_EPADDR);
    if (Endpoint_IsOUTReceived()) Endpoint_ClearOUT();
  }
}
