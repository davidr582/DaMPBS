#pragma once
// Turns scan codes (set 1, as delivered by the translating PS/2 controller) into keys.
// Layout: German QWERTZ.

#include <stdint.h>

#include "drivers/key.h"

class KeyDecoder {
public:
	// Feed one byte from the keyboard; returns true if it completed a key press
	bool feed(uint8_t byte, Key& key);

	uint8_t modifiers() const { return state; }

private:
	uint8_t state = Key::NUM_LOCK;
	bool extended = false;           // last byte was 0xE0
	uint8_t pause_bytes_left = 0;    // rest of the 0xE1 "pause" sequence to ignore
	bool caps_lock_held = false;
	bool num_lock_held = false;

	bool updateModifier(uint8_t code, bool released);
	Key decodeNormal(uint8_t code) const;
	Key decodeExtended(uint8_t code) const;
};
