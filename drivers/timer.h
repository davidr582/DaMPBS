#pragma once
// Periodic timer interrupt on every core (LAPIC timer)

#include <stdint.h>

#include "kernel/interrupts.h"

class Timer : public Gate {
public:
	static constexpr uint32_t INTERVAL_US = 10000;   // 100 Hz

	// Calibrate and register (BSP, once)
	void init();
	// Start ticking on the executing core
	void startCurrentCore();

	// Ticks counted on a core since it started its timer
	uint64_t ticks(unsigned cpu) const { return __atomic_load_n(&tick_count[cpu], __ATOMIC_RELAXED); }
	// System time in ticks (the BSP's counter)
	uint64_t now() const { return ticks(0); }

	bool prologue(InterruptFrame& frame) override;
	void epilogue() override;

private:
	static constexpr unsigned STATUS_EVERY = 10;  // ticks between status updates

	uint64_t tick_count[Config::CPU_MAX] = {};

	void showStatus(unsigned cpu);
};

extern Timer timer;
