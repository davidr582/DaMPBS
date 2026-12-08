#pragma once
// FIFO queues of threads (no allocation: the link lives in the Thread itself)
//
// A thread is in at most one queue at a time: the ready list or one waiting room.
// All operations require the Guard.

#include "kernel/thread/thread.h"

class ThreadQueue {
public:
	ThreadQueue() = default;
	ThreadQueue(const ThreadQueue&) = delete;
	ThreadQueue& operator=(const ThreadQueue&) = delete;

	void enqueue(Thread& thread);
	Thread* dequeue();
	// Remove a thread from anywhere in the queue; false if it was not in it
	bool remove(Thread& thread);

	Thread* front() const { return head; }
	bool empty() const { return head == nullptr; }
	unsigned size() const { return count; }

private:
	Thread* head = nullptr;
	Thread* tail = nullptr;
	unsigned count = 0;
};

// A place where blocked threads wait for an event (see Scheduler::block()/wakeup())
class WaitingRoom : public ThreadQueue {
public:
	// A waiting thread was killed: take it out. Subclasses may clean up more.
	virtual void abandon(Thread& thread) { remove(thread); }

protected:
	~WaitingRoom() = default;
};
