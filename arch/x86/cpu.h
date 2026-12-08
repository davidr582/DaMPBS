#pragma once
// Basic control of the executing CPU core

namespace CPU {
	inline void enableInterrupts() { asm volatile("sti" ::: "memory"); }
	inline void disableInterrupts() { asm volatile("cli" ::: "memory"); }

	// Sleep until the next interrupt
	inline void idle() { asm volatile("sti; hlt" ::: "memory"); }

	// Hint for busy-wait loops (saves power, helps hyperthreading siblings)
	inline void relax() { asm volatile("pause" ::: "memory"); }

	// Stop this core for good
	[[noreturn]] inline void die() {
		for (;;) asm volatile("cli; hlt" ::: "memory");
	}
}  // namespace CPU
