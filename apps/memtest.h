#pragma once
// Tests for the memory management (started from the shell, guard held)

namespace MemTest {
	// Threads on all cores allocate, fill, check and free memory at random, then exit
	// (and are deleted). Prints a summary when the last one is done.
	void startStress();

	// Print page frame, stack and heap statistics to kout
	void showStats();

	// Start a thread that recurses until its stack overflows: a fatal error on purpose,
	// to show that the guard pages catch it
	void startStackOverflow();
}  // namespace MemTest
