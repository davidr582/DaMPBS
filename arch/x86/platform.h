#pragma once
// Interrupt hardware and processors of this machine, taken from the ACPI MADT ("APIC" table)

#include <stdint.h>

#include "kernel/config.h"

namespace Platform {
	struct IsaIrq {
		uint32_t gsi;       // global system interrupt = IOAPIC input
		bool active_low;
		bool level_triggered;
	};

	// Read the MADT; false if it is missing (no SMP machine as far as we are concerned)
	bool init();

	// Processors usable by us, indexed 0 .. cpuCount()-1 (index 0 is the bootstrap processor)
	unsigned cpuCount();
	uint8_t apicId(unsigned cpu);
	// CPU index for an APIC ID, or Config::CPU_MAX if unknown
	unsigned cpuIndex(uint8_t apic_id);

	uintptr_t localApicAddress();
	uintptr_t ioApicAddress();
	uint8_t ioApicId();
	uint32_t ioApicGsiBase();

	// How a legacy ISA interrupt (0-15) is wired to the IOAPIC
	IsaIrq isaIrq(unsigned irq);
}  // namespace Platform
