#pragma once
// Counting semaphore for threads: wait() blocks while the counter is zero
//
// Both operations may be called at level 0 (they take the guard themselves) or while
// holding the guard. signal() also works in epilogues; wait() must not be used there,
// because it would block whatever thread the interrupt happened to hit.

#include "kernel/thread/threadqueue.h"

class Semaphore : public WaitingRoom {
public:
	explicit Semaphore(unsigned initial = 0) : counter(initial) {}

	// "P": take one unit, block until one is available
	void wait();
	// "V": return one unit, or hand it directly to the first waiting thread
	void signal();

	unsigned value() const { return counter; }

private:
	unsigned counter;

	void waitGuarded();
	void signalGuarded();
};
