#!/usr/bin/env python3
"""Generate macro_bytecode.h from payload.txt (Teensy 2.0++ / AVR build).

US keyboard layout only, same batch semantics as the classic MacroStep
generator (preamble A x5; per line: Esc, 800 ms, pad A, 1200 ms, type the
line, Enter x2; between batches 800 ms + pad A + 1200 ms).

The output is a compact BYTECODE byte stream instead of the 28-byte-per-step
MacroStep table - the full payload needs ~24k steps, which is ~650 KB as
MacroStep and does not fit in the AT90USB1286's 128 KB flash. The bytecode
stream is ~69 KB and does.

Stream format (PROGMEM byte array, read by MacroMain.c; duration is a
3-bit index into MACRO_DURATIONS, packed into the opcode byte):

  0x01|d<<2 k7  KEYS: hold HID key `key & 0x7f` with modifier
               (`key & 0x80` set = Left Shift) for MACRO_DURATIONS[d] ms,
               then release. Two bytes total.
  0x02|d<<2    WAIT: release everything for MACRO_DURATIONS[d] ms.
  0x03|d<<2    PAD_A: press gamepad A for MACRO_DURATIONS[d] ms, then
               release.
  0x00         END: stop; outputs stay neutral forever.

Usage: payload_to_bytecode.py <payload.txt> <output header>
"""

import argparse

# --- timings (hardware-tested values; do not lower without a timing test) ---
KEY_HOLD_MS = 40
KEY_GAP_MS = 40
ENTER_HOLD_MS = 40
ENTER_GAP_MS = 200
PRE_A_WAIT_MS = 800    # wait right before the A press between batches
POST_A_WAIT_MS = 1200  # wait after the batch-start and separator A presses
A_PRESS_MS = 50
PREAMBLE_A_COUNT = 5
PREAMBLE_GAP_MS = 800  # wait after each preamble A press
ESC_TO_A_WAIT_MS = 800  # wait between the Esc key and the A press at batch start

# US QWERTY printable ASCII -> (needs_shift, HID usage id).
HID_A = 0x04
KEY_NAMES = {
    " ": (0, 0x2C), "\t": (0, 0x2B), "\n": (0, 0x28),
    "-": (0, 0x2D), "=": (0, 0x2E), "[": (0, 0x2F), "]": (0, 0x30),
    "\\": (0, 0x31), ";": (0, 0x33), "'": (0, 0x34), "`": (0, 0x35),
    ",": (0, 0x36), ".": (0, 0x37), "/": (0, 0x38),
    "1": (0, 0x1E), "2": (0, 0x1F), "3": (0, 0x20), "4": (0, 0x21),
    "5": (0, 0x22), "6": (0, 0x23), "7": (0, 0x24), "8": (0, 0x25),
    "9": (0, 0x26), "0": (0, 0x27),
}
for _i, _c in enumerate("abcdefghijklmnopqrstuvwxyz"):
    KEY_NAMES[_c] = (0, HID_A + _i)
    KEY_NAMES[_c.upper()] = (1, HID_A + _i)
KEY_NAMES.update({
    "!": (1, 0x1E), "@": (1, 0x1F), "#": (1, 0x20), "$": (1, 0x21),
    "%": (1, 0x22), "^": (1, 0x23), "&": (1, 0x24), "*": (1, 0x25),
    "(": (1, 0x26), ")": (1, 0x27),
    "_": (1, 0x2D), "+": (1, 0x2E), "{": (1, 0x2F), "}": (1, 0x30),
    "|": (1, 0x31), ":": (1, 0x33), '"': (1, 0x34), "~": (1, 0x35),
    "<": (1, 0x36), ">": (1, 0x37), "?": (1, 0x38),
})

KEY_ESCAPE = 0x29
KEY_ENTER = 0x28

# Duration table shared with the firmware (MacroMain.c MACRO_DURATIONS).
DURATIONS = []


def dur(ms):
    """Return the 3-bit index of ms in DURATIONS, appending it if new."""
    if ms not in DURATIONS:
        if len(DURATIONS) >= 8:
            raise SystemExit("payload_to_bytecode: duration table overflow")
        DURATIONS.append(ms)
    return DURATIONS.index(ms)


def op_keys(d, mod, key):
    # mod in bit 7, 7-bit HID keycode in bits 0-6 (US layout max 0x38).
    if key > 0x7F:
        raise SystemExit(f"payload_to_bytecode: keycode {key:#x} > 0x7f")
    return bytes((0x01 | (d << 2), key | (0x80 if mod else 0)))


def op_wait(d):
    return bytes((0x02 | (d << 2),))


def op_pad_a(d):
    return bytes((0x03 | (d << 2),))


OP_END = b"\x00"


def build_stream(lines):
    stream = bytearray()
    d_key_hold = dur(KEY_HOLD_MS)
    d_enter_gap = dur(ENTER_GAP_MS)
    d_pre_a = dur(PRE_A_WAIT_MS)
    d_post_a = dur(POST_A_WAIT_MS)
    d_gap = dur(PREAMBLE_GAP_MS)
    d_a_press = dur(A_PRESS_MS)
    d_esc_to_a = dur(ESC_TO_A_WAIT_MS)

    # Preamble: press A 5 times
    for _ in range(PREAMBLE_A_COUNT):
        stream += op_pad_a(d_a_press)
        stream += op_wait(d_gap)

    for i, line in enumerate(lines):
        # Press Esc, then gamepad A
        stream += op_keys(d_key_hold, 0, KEY_ESCAPE)
        stream += op_wait(d_esc_to_a)
        stream += op_pad_a(d_a_press)
        stream += op_wait(d_post_a)

        # One new key per report, back-to-back holds - no gaps between
        # keystrokes (a character is generated on key press). A release is
        # only inserted between two consecutive presses of the same key.
        prev = None
        for c in line:
            shift, key = KEY_NAMES[c]
            if prev is not None and key == prev[1]:
                stream += op_wait(d_key_hold)  # KEY_GAP_MS release gap
            stream += op_keys(d_key_hold, shift, key)
            prev = (shift, key)

        # Press Enter twice
        stream += op_keys(d_key_hold, 0, KEY_ENTER)
        stream += op_wait(d_enter_gap)
        stream += op_keys(d_key_hold, 0, KEY_ENTER)
        if i < len(lines) - 1:
            stream += op_wait(d_pre_a)
            stream += op_pad_a(d_a_press)
            stream += op_wait(d_post_a)

    stream += OP_END
    return stream


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("payload_path")
    parser.add_argument("out_path")
    args = parser.parse_args()

    with open(args.payload_path, encoding="ascii") as f:
        raw_lines = f.read().splitlines()

    lines = []
    for n, line in enumerate(raw_lines, 1):
        if not line.strip():
            print(f"payload_to_bytecode: skipping empty line {n}")
            continue
        bad = [c for c in line if c not in KEY_NAMES]
        if bad:
            raise SystemExit(
                f"payload_to_bytecode: line {n} has characters not on the US "
                f"layout: {bad!r}")
        lines.append(line)

    stream = build_stream(lines)

    dur_c = ", ".join(str(d) for d in DURATIONS)

    # avr-gcc refuses single objects larger than 64 KB, so the stream is
    # emitted as several <=32 KB chunk arrays.
    CHUNK = 16384
    chunks = [stream[o:o + CHUNK] for o in range(0, len(stream), CHUNK)]
    chunk_defs = []
    for ci, ch in enumerate(chunks):
        rows = []
        for off in range(0, len(ch), 16):
            part = ch[off:off + 16]
            rows.append("    " + ", ".join(f"0x{b:02x}" for b in part) + ",")
        chunk_defs.append(
            f"static const uint8_t MACRO_BYTECODE_{ci}[{len(ch)}] PROGMEM = {{\n"
            + "\n".join(rows) + "\n};")
    chunk_table = ", ".join(f"MACRO_BYTECODE_{ci}" for ci in range(len(chunks)))

    out = "\n".join([
        "// GENERATED from payload.txt by tools/payload_to_bytecode.py.",
        "// Do not edit by hand - edit payload.txt and regenerate instead.",
        "#ifndef macro_bytecode_h",
        "#define macro_bytecode_h",
        "",
        "#include <stdint.h>",
        "#include <avr/pgmspace.h>",
        "",
        f"#define MACRO_DURATION_COUNT {len(DURATIONS)}",
        f"static const uint16_t MACRO_DURATIONS[{len(DURATIONS)}] PROGMEM = {{",
        f"    {dur_c},",
        "};",
        "",
        f"#define MACRO_BYTECODE_LEN {len(stream)}",
        f"#define MACRO_BYTECODE_CHUNKS {len(chunks)}",
        "\n\n".join(chunk_defs),
        "",
        "// Chunk lookup: byte `i` of the logical stream.",
        "static const uint8_t* const MACRO_BYTECODE_PARTS[MACRO_BYTECODE_CHUNKS] = {",
        f"    {chunk_table},",
        "};",
        "",
        "static uint8_t macroBytecodeRead(uint16_t i) {",
        "    return pgm_read_byte(&MACRO_BYTECODE_PARTS[i / 16384][i % 16384]);",
        "}",
        "",
        "#endif",
        "",
    ])
    with open(args.out_path, "w", encoding="utf-8", newline="\n") as f:
        f.write(out)
    print(f"payload_to_bytecode: {len(lines)} batch(es), "
          f"{len(stream)} bytes bytecode, {len(DURATIONS)} durations "
          f"-> {args.out_path}")


if __name__ == "__main__":
    main()
