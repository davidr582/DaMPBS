#pragma once
// Demo threads: counters that show on which core they currently run

namespace Demo {
	// Hand all demo threads to the scheduler (BSP, before scheduling starts)
	void start();
	// Kill a demo thread (0 = A ... 5 = F), or restart it if it is dead (holding the guard).
	// A runs most of the time, E sleeps in a bell, F waits for a semaphore.
	void toggle(unsigned index);
}  // namespace Demo
