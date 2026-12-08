#pragma once
// A decoded key press

#include <stdint.h>

struct Key {
	// Keys without a printable character
	enum Special : uint8_t {
		NONE,
		ESCAPE, BACKSPACE, TAB, ENTER,
		UP, DOWN, LEFT, RIGHT, HOME, END, PAGE_UP, PAGE_DOWN, INSERT, DELETE,
		F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
	};

	enum Modifier : uint8_t {
		SHIFT = 1 << 0,
		CTRL = 1 << 1,
		ALT = 1 << 2,
		ALT_GR = 1 << 3,
		CAPS_LOCK = 1 << 4,
		NUM_LOCK = 1 << 5,
	};

	// Character in code page 437 (the CGA font); 0 if the key has none
	char character = 0;
	Special special = NONE;
	uint8_t modifiers = 0;

	bool has(Modifier modifier) const { return (modifiers & modifier) != 0; }
	bool printable() const { return character != 0; }
};
