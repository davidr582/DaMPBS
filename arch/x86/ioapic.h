#pragma once
// I/O APIC: distributes device interrupts to the cores

#include <stdint.h>

namespace IOApic {
	// Mask every input (uses the addresses found by Platform::init())
	void init();

	// Route a legacy ISA interrupt (0-15) to `vector`, deliverable to all cores in
	// `destination` (logical bit mask, see LApic::initCurrentCore). Stays masked until allow().
	void routeIsa(unsigned isa_irq, uint8_t vector, uint8_t destination = 0xFF);

	void allowIsa(unsigned isa_irq);
	void forbidIsa(unsigned isa_irq);

	// Change the set of cores an already routed interrupt may be delivered to
	void setIsaDestination(unsigned isa_irq, uint8_t destination);
}  // namespace IOApic
