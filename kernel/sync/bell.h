#pragma once
// Sleeping for a while
//
// Bellringer::sleep() puts the calling thread into a Bell (a waiting room with a deadline)
// that lives on the thread's own stack. The bellringer keeps all bells sorted by deadline;
// the timer epilogue of core 0 lets it ring the expired ones, which wakes their threads.

#include <stdint.h>

#include "kernel/thread/threadqueue.h"

class Bell final : public WaitingRoom {
public:
	// killed while sleeping: also take the bell off the bellringer's list
	void abandon(Thread& thread) override;

private:
	friend struct BellringerAccess;
	uint64_t deadline = 0;    // in timer ticks
	Bell* next_bell = nullptr;
};

namespace Bellringer {
	// Block the calling thread for at least `milliseconds` (level 0 or holding the guard)
	void sleep(unsigned milliseconds);

	// Ring all bells due at tick `now` (epilogue level, called by the timer)
	void check(uint64_t now);
}  // namespace Bellringer
