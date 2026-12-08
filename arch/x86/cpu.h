#pragma once
// Basic control of the executing CPU core

#include <stdint.h>

namespace CPU {
	inline void enableInterrupts() { asm volatile("sti" ::: "memory"); }
	inline void disableInterrupts() { asm volatile("cli" ::: "memory"); }

	inline bool interruptsEnabled() {
		uint64_t flags;
		asm volatile("pushfq; pop %0" : "=r"(flags));
		return (flags & (1 << 9)) != 0;
	}

	// Disable interrupts and report whether they were enabled before
	inline bool saveAndDisableInterrupts() {
		bool enabled = interruptsEnabled();
		disableInterrupts();
		return enabled;
	}

	inline void restoreInterrupts(bool enabled) {
		if (enabled) {
			enableInterrupts();
		}
	}

	// Sleep until the next interrupt. `sti` takes effect only after the next instruction,
	// so no interrupt can slip in between and leave us sleeping.
	inline void idle() { asm volatile("sti; hlt" ::: "memory"); }

	// Hint for busy-wait loops (saves power, helps hyperthreading siblings)
	inline void relax() { asm volatile("pause" ::: "memory"); }

	// Stop this core for good
	[[noreturn]] inline void die() {
		for (;;) asm volatile("cli; hlt" ::: "memory");
	}
}  // namespace CPU
