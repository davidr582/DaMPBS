#pragma once
// CGA text mode (80x25) and rectangular text windows on it

#include <stdint.h>

namespace Cga {
	constexpr unsigned COLUMNS = 80;
	constexpr unsigned ROWS = 25;

	enum Color : uint8_t {
		BLACK, BLUE, GREEN, CYAN, RED, MAGENTA, BROWN, LIGHT_GREY,
		DARK_GREY, LIGHT_BLUE, LIGHT_GREEN, LIGHT_CYAN, LIGHT_RED, LIGHT_MAGENTA, YELLOW, WHITE
	};

	constexpr uint8_t attribute(Color fg, Color bg = BLACK) {
		return static_cast<uint8_t>((bg & 0x7) << 4 | (fg & 0xF));
	}

	void put(unsigned x, unsigned y, char c, uint8_t attr);
	void setHardwareCursor(unsigned x, unsigned y);
	void hideHardwareCursor();
}  // namespace Cga

// A rectangular area of the screen with its own cursor and scrolling
class CgaWindow {
public:
	CgaWindow() : CgaWindow(0, 0, 1, 1) {}
	CgaWindow(unsigned x, unsigned y, unsigned width, unsigned height,
	          uint8_t attr = Cga::attribute(Cga::LIGHT_GREY), bool hardware_cursor = false);

	void write(const char* str, unsigned long length);
	void write(char c);
	void clear();
	// Blank the rest of the current line (overwrite instead of clear+write avoids flicker)
	void clearToEndOfLine();
	void setAttribute(uint8_t attr) { this->attr = attr; }
	void setCursor(unsigned column, unsigned row);

private:
	unsigned left, top, width, height;
	unsigned column = 0, row = 0;
	uint8_t attr;
	bool hardware_cursor;

	void newline();
	void scroll();
	void updateCursor();
};
