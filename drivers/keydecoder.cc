#include "drivers/keydecoder.h"

namespace {
	constexpr uint8_t PREFIX_EXTENDED = 0xE0;
	constexpr uint8_t PREFIX_PAUSE = 0xE1;
	constexpr uint8_t RELEASED = 0x80;

	enum Code : uint8_t {
		ESC = 0x01, BACKSPACE = 0x0E, LEFT_CTRL = 0x1D, LEFT_SHIFT = 0x2A, RIGHT_SHIFT = 0x36,
		ALT = 0x38, CAPS_LOCK = 0x3A, F1 = 0x3B, F10 = 0x44, NUM_LOCK = 0x45,
		KEYPAD_FIRST = 0x47, KEYPAD_LAST = 0x53, F11 = 0x57, F12 = 0x58,
	};

	// Characters per scan code 0x00 - 0x58 (code page 437, 0 = no character).
	// Literals are split where a hex escape would otherwise swallow the next character.
	constexpr char PLAIN[] =
	    "\0\0" "1234567890" "\xE1" "'" "\0\t"          // 0x00 - 0x0F
	    "qwertzuiop" "\x81" "+\n\0"                    // 0x10 - 0x1D
	    "asdfghjkl" "\x94" "\x84" "^\0#"               // 0x1E - 0x2B
	    "yxcvbnm" ",.-\0*\0 "                          // 0x2C - 0x39
	    "\0\0\0\0\0\0\0\0\0\0\0\0\0"                   // 0x3A - 0x46
	    "789-456+1230,"                                // 0x47 - 0x53 keypad
	    "\0\0<\0\0";                                   // 0x54 - 0x58

	constexpr char SHIFTED[] =
	    "\0\0" "!\"" "\x15" "$%&/()=" "?`\0\t"
	    "QWERTZUIOP" "\x9A" "*\n\0"
	    "ASDFGHJKL" "\x99" "\x8E" "\xF8" "\0'"
	    "YXCVBNM" ";:_\0*\0 "
	    "\0\0\0\0\0\0\0\0\0\0\0\0\0"
	    "789-456+1230,"
	    "\0\0>\0\0";

	constexpr unsigned TABLE_SIZE = 0x59;
	static_assert(sizeof(PLAIN) == TABLE_SIZE + 1 && sizeof(SHIFTED) == TABLE_SIZE + 1);

	char altGr(uint8_t code) {
		switch (code) {
			case 0x03: return '\xFD';  // ²
			case 0x08: return '{';
			case 0x09: return '[';
			case 0x0A: return ']';
			case 0x0B: return '}';
			case 0x0C: return '\\';
			case 0x10: return '@';
			case 0x1B: return '~';
			case 0x32: return '\xE6';  // µ
			case 0x56: return '|';
			default: return 0;
		}
	}

	bool isLetter(char c) {
		return (c >= 'a' && c <= 'z') || c == '\x81' || c == '\x84' || c == '\x94';
	}

	Key::Special keypadNavigation(uint8_t code) {
		switch (code) {
			case 0x47: return Key::HOME;
			case 0x48: return Key::UP;
			case 0x49: return Key::PAGE_UP;
			case 0x4B: return Key::LEFT;
			case 0x4D: return Key::RIGHT;
			case 0x4F: return Key::END;
			case 0x50: return Key::DOWN;
			case 0x51: return Key::PAGE_DOWN;
			case 0x52: return Key::INSERT;
			case 0x53: return Key::DELETE;
			default: return Key::NONE;
		}
	}
}  // namespace

bool KeyDecoder::updateModifier(uint8_t code, bool released) {
	auto set = [this, released](Key::Modifier modifier) {
		state = released ? (state & ~modifier) : (state | modifier);
	};

	if (extended) {
		switch (code) {
			case LEFT_CTRL: set(Key::CTRL); return true;    // right ctrl
			case ALT: set(Key::ALT_GR); return true;
			case LEFT_SHIFT:
			case RIGHT_SHIFT: return true;                  // fake shifts around some extended keys
			default: return false;
		}
	}

	switch (code) {
		case LEFT_CTRL: set(Key::CTRL); return true;
		case LEFT_SHIFT:
		case RIGHT_SHIFT: set(Key::SHIFT); return true;
		case ALT: set(Key::ALT); return true;
		case CAPS_LOCK:
			// holding the key sends repeated make codes – toggle only once
			if (!released && !caps_lock_held) {
				state ^= Key::CAPS_LOCK;
			}
			caps_lock_held = !released;
			return true;
		case NUM_LOCK:
			if (!released && !num_lock_held) {
				state ^= Key::NUM_LOCK;
			}
			num_lock_held = !released;
			return true;
		default: return false;
	}
}

bool KeyDecoder::feed(uint8_t byte, Key& key) {
	if (pause_bytes_left > 0) {
		--pause_bytes_left;
		return false;
	}
	if (byte == PREFIX_PAUSE) {
		pause_bytes_left = 5;
		return false;
	}
	if (byte == PREFIX_EXTENDED) {
		extended = true;
		return false;
	}

	bool released = (byte & RELEASED) != 0;
	auto code = static_cast<uint8_t>(byte & ~RELEASED);

	bool was_modifier = updateModifier(code, released);
	bool was_extended = extended;
	extended = false;
	if (was_modifier || released) {
		return false;
	}

	key = was_extended ? decodeExtended(code) : decodeNormal(code);
	key.modifiers = state;
	return key.printable() || key.special != Key::NONE;
}

Key KeyDecoder::decodeNormal(uint8_t code) const {
	Key key;
	if (code >= TABLE_SIZE) {
		return key;
	}

	switch (code) {
		case ESC: key.special = Key::ESCAPE; return key;
		case BACKSPACE: key.special = Key::BACKSPACE; return key;
		case 0x0F: key.special = Key::TAB; break;
		case 0x1C: key.special = Key::ENTER; break;
		case F11: key.special = Key::F11; return key;
		case F12: key.special = Key::F12; return key;
		default: break;
	}
	if (code >= F1 && code <= F10) {
		key.special = static_cast<Key::Special>(Key::F1 + (code - F1));
		return key;
	}

	bool keypad = code >= KEYPAD_FIRST && code <= KEYPAD_LAST;
	if (keypad && !(state & Key::NUM_LOCK)) {
		key.special = keypadNavigation(code);
		if (key.special != Key::NONE) {
			return key;
		}
	}

	if (state & Key::ALT_GR) {
		key.character = altGr(code);
		return key;
	}

	bool shift = (state & Key::SHIFT) != 0;
	if ((state & Key::CAPS_LOCK) && isLetter(PLAIN[code])) {
		shift = !shift;
	}
	key.character = shift ? SHIFTED[code] : PLAIN[code];
	return key;
}

Key KeyDecoder::decodeExtended(uint8_t code) const {
	Key key;
	switch (code) {
		case 0x1C: key.special = Key::ENTER; key.character = '\n'; break;  // keypad enter
		case 0x35: key.character = '/'; break;                             // keypad divide
		default: key.special = keypadNavigation(code); break;              // arrow block
	}
	return key;
}
