#include "MacroEngine.h"

#include <avr/io.h>
#include <string.h>
#include <util/delay.h>

#include "macro_script.h"

// Teensy 2.0++ on-board LED is PORTD bit 6.
#define LED_PIN_DDR DDRD
#define LED_PIN_PORT PORTD
#define LED_PIN_MASK (1 << 6)

// millis() from a Timer0 overflow ISR (Timer0 also drives LUFA's tick on
// some configs; LUFA does not require it here, so we own Timer0).
volatile uint32_t _millis = 0;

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
  // Track fractional remainder for a true 1 ms period.
  TCCR0A = 0;
  TCCR0B = (1 << CS01) | (1 << CS00);  // prescale 64
  TIMSK0 = (1 << TOIE0);
}

void MacroEngine::init() {
  millis_init();
  LED_PIN_DDR |= LED_PIN_MASK;
  LED_PIN_PORT &= ~LED_PIN_MASK;
  neutralOutputs();
  _running = false;
  _finished = false;
  _stepLoaded = false;
  _keyDownPhase = false;
  _pressesLeft = 0;
  _step = 0;
  _stepEnd = 0;
}

void MacroEngine::getSwitchUsbReport(SwitchUsbReport *switchUsbReport) {
  tick();
  *switchUsbReport = _pad;
}

void MacroEngine::getKeyboardReport(KeyboardReport *keyboardReport) {
  tick();
  *keyboardReport = _kbd;
}

void MacroEngine::neutralOutputs() {
  _kbd = KeyboardReport{0, 0, {0, 0, 0, 0, 0, 0}};
  _pad = SwitchUsbReport{0,
                         SWITCH_USB_HAT_NOTHING,
                         SWITCH_USB_JOYSTICK_MID,
                         SWITCH_USB_JOYSTICK_MID,
                         SWITCH_USB_JOYSTICK_MID,
                         SWITCH_USB_JOYSTICK_MID,
                         0};
}

void MacroEngine::loadStep(uint16_t index) {
  MacroStep step;
  memcpy_P(&step, &MACRO_SCRIPT[index], sizeof(MacroStep));
  neutralOutputs();
  if (step.op == MACRO_OP_KEYS || step.op == MACRO_OP_BOTH) {
    _kbd = step.keyboard;
  }
  if (step.op == MACRO_OP_PAD || step.op == MACRO_OP_BOTH) {
    _pad = step.gamepad;
  }
  if (step.op == MACRO_OP_KEY_TIMES) {
    _kbd = step.keyboard;  // first press starts immediately
    _pressesLeft = step.count;
    _keyDownPhase = true;
  }
}

// Handles the release/re-press phases of a KEY_TIMES step.
// Returns true while the step still has work (tick should not advance).
bool MacroEngine::tickRepeat(const MacroStep &step) {
  if (step.op != MACRO_OP_KEY_TIMES) return false;
  if (_keyDownPhase) {
    // release between presses (mandatory: same key must leave the report)
    _kbd = KeyboardReport{0, 0, {0, 0, 0, 0, 0, 0}};
    _keyDownPhase = false;
    _stepEnd += step.durationMs;
    return true;
  }
  _pressesLeft--;
  if (_pressesLeft == 0) return false;  // step done, currently released
  _kbd = step.keyboard;
  _keyDownPhase = true;
  _stepEnd += step.durationMs;
  return true;
}

void MacroEngine::tick() {
  if (_finished) return;

  uint32_t now = millis();

  if (!_running) {
    if (now < MACRO_START_DELAY_MS) return;  // armed, outputs stay neutral
    _running = true;
    LED_PIN_PORT |= LED_PIN_MASK;
    _step = 0;
    _stepEnd = now;  // makes the loop below load step 0 immediately
    _stepLoaded = false;
  }

  while (now >= _stepEnd) {
    MacroStep step;
    memcpy_P(&step, &MACRO_SCRIPT[_step], sizeof(MacroStep));
    if (step.op == MACRO_OP_END) {
      _finished = true;
      neutralOutputs();
      LED_PIN_PORT &= ~LED_PIN_MASK;
      return;
    }
    if (!_stepLoaded) {
      loadStep(_step);
      _stepLoaded = true;
      _stepEnd += step.durationMs;
      continue;
    }
    if (tickRepeat(step)) continue;
    _stepLoaded = false;
    _step++;
  }
}
