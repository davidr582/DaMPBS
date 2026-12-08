#pragma once
// Dispatching interrupts to their handlers

#include <stdint.h>

#include "arch/x86/interrupt_frame.h"

// Base class for everything that reacts to an interrupt vector.
// handle() runs with interrupts disabled on the core that received the interrupt.
class InterruptHandler {
public:
	virtual void handle(InterruptFrame& frame) = 0;

protected:
	~InterruptHandler() = default;
};

namespace Interrupts {
	// Set up the IDT (BSP only) and load it on this core
	void init();
	// Load the already built IDT on an additional core
	void initCurrentCore();

	// Attach a handler to a vector (exceptions included); replaces any previous one
	void assign(uint8_t vector, InterruptHandler& handler);
}  // namespace Interrupts
