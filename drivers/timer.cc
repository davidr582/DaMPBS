#include "drivers/timer.h"
#include "arch/x86/lapic.h"
#include "kernel/core.h"
#include "kernel/debug.h"
#include "kernel/sync/bell.h"
#include "kernel/thread/scheduler.h"
#include "kernel/vectors.h"

Timer timer;

void Timer::init() {
	LApic::Timer::calibrate();
	Interrupts::assign(Vector::TIMER, *this);
}

void Timer::startCurrentCore() { LApic::Timer::startPeriodic(Vector::TIMER, INTERVAL_US); }

bool Timer::prologue(InterruptFrame&) {
	// every core only writes its own counter; atomic because other cores may read it
	__atomic_add_fetch(&tick_count[Core::id()], 1, __ATOMIC_RELAXED);
	return true;  // the epilogue preempts the running thread
}

void Timer::epilogue() {
	unsigned cpu = Core::id();
	if (ticks(cpu) % STATUS_EVERY == 0) {
		showStatus(cpu);
	}
	if (cpu == 0) {
		Bellringer::check(now());   // one core is enough to keep the time
	}
	Scheduler::resume();   // time slice over: next thread
}

void Timer::showStatus(unsigned cpu) {
	uint64_t tenths = ticks(cpu) * INTERVAL_US / 100000;
	WindowStream& status = Core::local().status;
	status.window.setCursor(0, 0);
	status << dec << "up " << tenths / 10 << '.' << tenths % 10 << 's' << flush;
}
