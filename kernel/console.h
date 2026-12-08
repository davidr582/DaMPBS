#pragma once
// Screen layout: the main console on top, below one small window per core
//
//   rows 0 .. MAIN_ROWS-1   kernel console (kout)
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

	// Draw the separator and give each core its window (call once the core count is known)
	void createCoreWindows(unsigned cpu_count);
}  // namespace Console
