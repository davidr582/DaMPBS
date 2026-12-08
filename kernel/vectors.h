#pragma once
// Assignment of interrupt vectors
//
// 0x00 - 0x1F  CPU exceptions
// 0x20 - 0x2F  device interrupts (via IOAPIC)
// 0xE0 - 0xEF  legacy PIC (masked, only spurious ones can arrive)
// 0xF0 - 0xFE  inter-processor interrupts and LAPIC sources
// 0xFF         LAPIC spurious interrupt

#include <stdint.h>

namespace Vector {
	enum : uint8_t {
		// exceptions (selection)
		DIVIDE_ERROR = 0x00,
		BREAKPOINT = 0x03,
		INVALID_OPCODE = 0x06,
		DOUBLE_FAULT = 0x08,
		GENERAL_PROTECTION = 0x0D,
		PAGE_FAULT = 0x0E,
		EXCEPTION_COUNT = 0x20,

		// devices
		TIMER = 0x20,
		KEYBOARD = 0x21,

		PIC_FIRST = 0xE0,
		PIC_LAST = 0xEF,

		// inter-processor interrupts
		PING = 0xF0,
		RACE_TEST = 0xF1,
		WAKEUP = 0xF2,
		KILL = 0xF3,
		TLB_SHOOTDOWN = 0xF4,

		SPURIOUS = 0xFF,
	};
}  // namespace Vector
