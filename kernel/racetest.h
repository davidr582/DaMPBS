#pragma once
// Demonstration: why shared data needs synchronization
//
// All cores increment shared counters at the same time (in a prologue, so truly in
// parallel): without protection, with atomic instructions, with a spin lock and with a
// ticket lock. The core that finishes last reports the totals and the cost per increment.

namespace RaceTest {
	// Register the IPI gate (BSP, once)
	void init();
	// Start a run on all online cores (at epilogue level)
	void start();
}  // namespace RaceTest
