#include "kernel/sync/semaphore.h"
#include "kernel/guard.h"
#include "kernel/thread/scheduler.h"

void Semaphore::waitGuarded() {
	if (counter > 0) {
		--counter;
	} else {
		// the unit is handed over directly by signal(): no need to decrement afterwards
		Scheduler::block(*this);
	}
}

void Semaphore::signalGuarded() {
	if (empty()) {
		++counter;
	} else {
		Scheduler::wakeup(*front());
	}
}

void Semaphore::wait() {
	if (Guard::active()) {
		waitGuarded();
	} else {
		GuardedSection section;
		waitGuarded();
	}
}

void Semaphore::signal() {
	if (Guard::active()) {
		signalGuarded();
	} else {
		GuardedSection section;
		signalGuarded();
	}
}
