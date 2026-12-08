#include "kernel/sync/bell.h"
#include "drivers/timer.h"
#include "kernel/guard.h"
#include "kernel/thread/scheduler.h"

// The list is protected by the guard
struct BellringerAccess {
	static inline Bell* first = nullptr;

	static void insert(Bell& bell) {
		Bell** link = &first;
		while (*link != nullptr && (*link)->deadline <= bell.deadline) {
			link = &(*link)->next_bell;
		}
		bell.next_bell = *link;
		*link = &bell;
	}

	static void cancel(Bell& bell) {
		for (Bell** link = &first; *link != nullptr; link = &(*link)->next_bell) {
			if (*link == &bell) {
				*link = bell.next_bell;
				bell.next_bell = nullptr;
				return;
			}
		}
	}

	static void sleep(uint64_t ticks) {
		Bell bell;
		bell.deadline = timer.now() + ticks;
		insert(bell);
		Scheduler::block(bell);
	}

	static void check(uint64_t now) {
		while (first != nullptr && first->deadline <= now) {
			Bell* bell = first;
			first = bell->next_bell;
			bell->next_bell = nullptr;
			while (Thread* thread = bell->front()) {
				Scheduler::wakeup(*thread);
			}
		}
	}
};

void Bell::abandon(Thread& thread) {
	remove(thread);
	BellringerAccess::cancel(*this);
}

void Bellringer::sleep(unsigned milliseconds) {
	// round up to whole ticks, at least one
	uint64_t ticks = (static_cast<uint64_t>(milliseconds) * 1000 + Timer::INTERVAL_US - 1) / Timer::INTERVAL_US;
	if (ticks == 0) {
		ticks = 1;
	}
	if (Guard::active()) {
		BellringerAccess::sleep(ticks);
	} else {
		GuardedSection section;
		BellringerAccess::sleep(ticks);
	}
}

void Bellringer::check(uint64_t now) { BellringerAccess::check(now); }
