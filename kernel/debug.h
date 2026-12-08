#pragma once
// Kernel output streams, panic and assertions

#include "lib/ostream.h"

class CgaWindow;
class SerialPort;

// Kernel console: screen window + serial log
extern OutStream& kout;
// Debug log: serial only
extern OutStream& dout;

namespace Debug {
	// Set up the serial port and the console window
	void init();
}  // namespace Debug

[[noreturn]] void panic(const char* message, const char* file = nullptr, unsigned line = 0);

#define kassert(condition)                                       \
	do {                                                         \
		if (!(condition)) [[unlikely]] {                         \
			panic("assertion failed: " #condition, __FILE__, __LINE__); \
		}                                                        \
	} while (false)
