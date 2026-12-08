#include "arch/x86/cga.h"
#include "arch/x86/io.h"

namespace {
	struct Cell {
		char character;
		uint8_t attr;
	} __attribute__((packed));

	volatile Cell* const VIDEO_MEMORY = reinterpret_cast<volatile Cell*>(0xB8000);

	constexpr uint16_t CRTC_INDEX = 0x3D4;
	constexpr uint16_t CRTC_DATA = 0x3D5;
	constexpr uint8_t CRTC_CURSOR_START = 0x0A;
	constexpr uint8_t CRTC_CURSOR_HIGH = 0x0E;
	constexpr uint8_t CRTC_CURSOR_LOW = 0x0F;

	volatile Cell& cell(unsigned x, unsigned y) { return VIDEO_MEMORY[y * Cga::COLUMNS + x]; }
}  // namespace

void Cga::put(unsigned x, unsigned y, char c, uint8_t attr) {
	if (x < COLUMNS && y < ROWS) {
		volatile Cell& target = cell(x, y);
		target.character = c;
		target.attr = attr;
	}
}

void Cga::setHardwareCursor(unsigned x, unsigned y) {
	uint16_t offset = static_cast<uint16_t>(y * COLUMNS + x);
	IO::out8(CRTC_INDEX, CRTC_CURSOR_LOW);
	IO::out8(CRTC_DATA, offset & 0xFF);
	IO::out8(CRTC_INDEX, CRTC_CURSOR_HIGH);
	IO::out8(CRTC_DATA, offset >> 8);
}

void Cga::hideHardwareCursor() {
	IO::out8(CRTC_INDEX, CRTC_CURSOR_START);
	IO::out8(CRTC_DATA, 0x20);
}

CgaWindow::CgaWindow(unsigned x, unsigned y, unsigned width, unsigned height, uint8_t attr, bool hardware_cursor)
    : left(x), top(y), width(width), height(height), attr(attr), hardware_cursor(hardware_cursor) {}

void CgaWindow::clear() {
	for (unsigned y = 0; y < height; ++y) {
		for (unsigned x = 0; x < width; ++x) {
			Cga::put(left + x, top + y, ' ', attr);
		}
	}
	setCursor(0, 0);
}

void CgaWindow::clearToEndOfLine() {
	for (unsigned x = column; x < width; ++x) {
		Cga::put(left + x, top + row, ' ', attr);
	}
}

void CgaWindow::setCursor(unsigned column, unsigned row) {
	this->column = column < width ? column : width - 1;
	this->row = row < height ? row : height - 1;
	updateCursor();
}

void CgaWindow::updateCursor() {
	if (hardware_cursor) {
		Cga::setHardwareCursor(left + (column < width ? column : width - 1), top + row);
	}
}

void CgaWindow::scroll() {
	for (unsigned y = 1; y < height; ++y) {
		for (unsigned x = 0; x < width; ++x) {
			const volatile Cell& from = cell(left + x, top + y);
			Cga::put(left + x, top + y - 1, from.character, from.attr);
		}
	}
	for (unsigned x = 0; x < width; ++x) {
		Cga::put(left + x, top + height - 1, ' ', attr);
	}
}

void CgaWindow::newline() {
	column = 0;
	if (row + 1 < height) {
		++row;
	} else {
		scroll();
	}
}

void CgaWindow::write(char c) {
	switch (c) {
		case '\n':
			newline();
			break;
		case '\r':
			column = 0;
			break;
		case '\t':
			do {
				write(' ');
			} while (column % 4 != 0);
			return;
		default:
			// wrap only when the next character arrives, so that a line filling the
			// whole width followed by '\n' does not produce an empty line
			if (column >= width) {
				newline();
			}
			Cga::put(left + column, top + row, c, attr);
			++column;
	}
	updateCursor();
}

void CgaWindow::write(const char* str, unsigned long length) {
	for (unsigned long i = 0; i < length; ++i) {
		write(str[i]);
	}
}
