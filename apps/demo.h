#pragma once
// Demo threads: counters that show on which core they currently run

namespace Demo {
	// Hand all demo threads to the scheduler (BSP, before scheduling starts)
	void start();
	// Kill the first demo thread, or restart it if it is dead (epilogue level)
	void toggleFirst();
}  // namespace Demo
