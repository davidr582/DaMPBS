#pragma once
// Global Descriptor Table with one Task State Segment per core
//
// In 64-bit mode the TSS no longer switches tasks; it only names the stacks the CPU
// switches to on interrupts. DaMPBS uses its Interrupt Stack Table for the double fault:
// it happens when an exception cannot be delivered, typically because the stack is full.
// Then only a fresh stack lets us report what went wrong.

namespace Gdt {
	constexpr unsigned DOUBLE_FAULT_IST = 1;   // IST index used by the double fault handler

	// Build the table (BSP, once)
	void init();
	// Activate the table and the TSS of core `cpu` on the executing core
	void loadCurrentCore(unsigned cpu);
}  // namespace Gdt
