#pragma once
// Screen layout: the main console on top, below one small window per core
//
//   rows 0 .. KOUT_ROWS-1   kernel console (kout)
//   rows KOUT_ROWS .. MAIN_ROWS-1  demo threads
//   row  MAIN_ROWS          separator with core labels
//   row  MAIN_ROWS + 1      one status line per core (CoreLocal::status)
//   rows below              one column per core (Core::out())

#include "arch/x86/cga.h"
#include "lib/ostream.h"

class WindowStream : public OutStream {
public:
	CgaWindow window;

protected:
	void emit(const char* str, size_t length) override { window.write(str, length); }
};

namespace Console {
	constexpr unsigned MAIN_ROWS = 14;
	constexpr unsigned KOUT_ROWS = 7;                     // rows 0..6: kout
	constexpr unsigned APP_ROW = KOUT_ROWS;               // rows 7..13: one line per demo thread
	constexpr unsigned APP_ROWS = MAIN_ROWS - KOUT_ROWS;

	// Color assigned to a core (used for its window and to tag things running on it)
	uint8_t coreColor(unsigned cpu);

	// Draw the separator and give each core its window (call once the core count is known)
	void createCoreWindows(unsigned cpu_count);
}  // namespace Console
