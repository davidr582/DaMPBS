#pragma once
// Per-core data
//
// Every core has its own CoreLocal block. The GS segment base of each core points to
// its block, so the executing core finds its own data with a single %gs-relative load.

#include <stdint.h>

#include "kernel/config.h"
#include "kernel/console.h"
#include "kernel/debug.h"

class Thread;

struct CoreLocal {
	CoreLocal* self;   // must stay the first member: read through %gs:0
	unsigned index;    // 0 .. Core::count()-1, 0 = bootstrap processor
	uint8_t apic_id;
	WindowStream out;          // this core's screen window (use at epilogue level only)
	WindowStream status;       // one-line status display above it (epilogue level only)
	SerialLogStream debug;     // this core's buffer for dout()
	Thread* current = nullptr; // thread running on this core (set by the scheduler)
	Thread* finished = nullptr; // exited thread to delete right after the switch away from it
};

namespace Core {
	// Bind the executing core to block `index` (sets the GS base)
	void initCurrent(unsigned index, uint8_t apic_id);

	inline CoreLocal& local() {
		CoreLocal* self;
		asm volatile("mov %%gs:0, %0" : "=r"(self));
		return *self;
	}

	// Block of an arbitrary core
	CoreLocal& local(unsigned index);

	inline unsigned id() { return local().index; }
	inline OutStream& out() { return local().out; }

	// Number of cores that are running (incremented by markOnline())
	unsigned online();
	void markOnline();
}  // namespace Core
