#pragma once
// Local APIC: the interrupt controller inside every core
//
// All cores see their own LAPIC at the same physical address, so these functions
// always operate on the LAPIC of the executing core.

#include <stdint.h>

namespace LApic {
	// Remember the register base address (once, from the MADT)
	void setBase(uintptr_t address);

	// Enable and configure the LAPIC of the executing core.
	// `cpu` (< 8) selects the bit in the logical destination (flat model), so that
	// the IOAPIC can address groups of cores.
	void initCurrentCore(unsigned cpu);

	uint8_t id();
	uint8_t version();

	// Signal end of interrupt (for every interrupt delivered by the APIC system, except spurious)
	void endOfInterrupt();

	// Logical destination of the executing core (bit mask)
	uint8_t logicalId();

	// Inter-processor interrupts (all wait until the previous IPI has been accepted)
	void sendInit(uint8_t apic_id);
	// Let a core that received INIT start in real mode at physical address `page` * 4 KiB
	void sendStartup(uint8_t apic_id, uint8_t page);
	// Ordinary interrupt `vector` to one core
	void sendIpi(uint8_t apic_id, uint8_t vector);
	// Ordinary interrupt `vector` to all cores except the executing one
	void sendIpiToOthers(uint8_t vector);
	// Ordinary interrupt `vector` to all cores, the executing one included
	void sendIpiToAll(uint8_t vector);
	// Non-maskable interrupt (exception vector 2) to all other cores
	void sendNmiToOthers();

	// Timer of the executing core
	namespace Timer {
		// Measure the timer frequency with the PIT (once, on the BSP; it is the same for all cores)
		void calibrate();
		// Periodic interrupt with `vector` every `microseconds` on the executing core
		void startPeriodic(uint8_t vector, uint32_t microseconds);
		uint32_t ticksPerMillisecond();
	}  // namespace Timer
}  // namespace LApic
