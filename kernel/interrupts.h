#pragma once
// Dispatching interrupts to their handlers (gates)

#include <stdint.h>

#include "arch/x86/interrupt_frame.h"
#include "kernel/config.h"

// An interrupt handler, split in two halves (prologue/epilogue model):
//
//  prologue()  runs immediately on the interrupted core, with interrupts disabled.
//              Prologues of different cores may run at the same time. Keep it short:
//              talk to the device, store what is needed, return true if an epilogue
//              should follow.
//  epilogue()  runs afterwards on the same core, with interrupts enabled but holding
//              the global Guard: never two epilogues (or guarded sections) at once,
//              on all cores together. This is where shared kernel state is touched.
//
// Exceptions (vectors 0-31) only use the prologue.
class Gate {
public:
	virtual bool prologue(InterruptFrame& frame) = 0;
	virtual void epilogue() {}

protected:
	~Gate() = default;

private:
	friend class GateQueue;
	bool queued[Config::CPU_MAX] = {};   // pending in that core's epilogue queue
};

namespace Interrupts {
	// Set up the IDT (BSP only) and load it on this core
	void init();
	// Load the already built IDT on an additional core
	void initCurrentCore();

	// Attach a gate to a vector (exceptions included); replaces any previous one
	void assign(uint8_t vector, Gate& gate);
}  // namespace Interrupts
