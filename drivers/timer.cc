#include "drivers/timer.h"
#include "arch/x86/lapic.h"
#include "kernel/core.h"
#include "kernel/debug.h"
#include "kernel/vectors.h"

Timer timer;

void Timer::init() {
	LApic::Timer::calibrate();
	Interrupts::assign(Vector::TIMER, *this);
}

void Timer::startCurrentCore() { LApic::Timer::startPeriodic(Vector::TIMER, INTERVAL_US); }

bool Timer::prologue(InterruptFrame&) {
	// every core only writes its own counter; atomic because other cores may read it
	uint64_t now = __atomic_add_fetch(&tick_count[Core::id()], 1, __ATOMIC_RELAXED);
	return now % STATUS_EVERY == 0;
}

void Timer::epilogue() {
	unsigned cpu = Core::id();
	uint64_t tenths = ticks(cpu) * INTERVAL_US / 100000;
	WindowStream& status = Core::local().status;
	status.window.setCursor(0, 0);
	status << dec << "up " << tenths / 10 << '.' << tenths % 10 << 's' << flush;
}
