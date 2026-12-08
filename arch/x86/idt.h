#pragma once
// Interrupt Descriptor Table (shared by all cores)

namespace Idt {
	// Fill the table with the entry stubs (once, on the bootstrap processor)
	void init();
	// Activate the table on the executing core
	void load();
}  // namespace Idt
