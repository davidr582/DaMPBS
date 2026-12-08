#pragma once
// Kernel output streams, panic and assertions
//
//  kout    main console (screen + serial). Shared by all cores, so it may only be used
//          while holding the Guard as soon as more than one core runs (this is checked).
//  dout()  serial debug log. Every core has its own buffer; a flushed buffer reaches the
//          serial port in one piece, so lines of different cores do not get mixed up.
//          Usable everywhere, also in prologues.
//  kerr    main console without any locking – only for reports right before a panic.

#include "lib/ostream.h"

extern OutStream& kout;
extern OutStream& kerr;
OutStream& dout();

// dout() of each core (see CoreLocal)
class SerialLogStream : public OutStream {
protected:
	void emit(const char* str, size_t length) override;
};

namespace Debug {
	// Set up the serial port and the console window
	void init();
	// Stop all other cores (via NMI), e.g. before reporting a fatal error
	void haltOtherCores();
}  // namespace Debug

[[noreturn]] void panic(const char* message, const char* file = nullptr, unsigned line = 0);

#define kassert(condition)                                                \
	do {                                                                  \
		if (!(condition)) [[unlikely]] {                                  \
			panic("assertion failed: " #condition, __FILE__, __LINE__);   \
		}                                                                 \
	} while (false)
