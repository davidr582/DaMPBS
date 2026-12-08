#pragma once
// A thread of control with its own stack
//
// Derive from Thread, implement action() and hand the object to the scheduler:
//  - Scheduler::ready(thread)  for an object you own (e.g. a global one)
//  - Scheduler::spawn(new ...) for a heap object the scheduler deletes when it has exited
// When action() returns, the thread exits.
//
// The stack (see KernelStacks) is allocated when the thread is made ready for the first
// time, so global Thread objects can be constructed before memory management runs.

#include <stddef.h>
#include <stdint.h>

class WaitingRoom;

class Thread {
public:
	enum class State : uint8_t { NEW, READY, RUNNING, BLOCKED, EXITED };

	static constexpr unsigned NO_CORE = ~0u;

	explicit Thread(const char* name);
	Thread(const Thread&) = delete;
	Thread& operator=(const Thread&) = delete;
	// Only for threads that are NEW or EXITED (and not running any more)
	virtual ~Thread();

	virtual void action() = 0;

	const char* name() const { return thread_name; }
	State state() const { return thread_state; }
	// Core the thread runs on (NO_CORE if it is not running)
	unsigned core() const { return running_on; }

	// Prepare an exited thread to run action() from the start again (then call Scheduler::ready())
	void reset();

private:
	friend class Scheduler;
	friend class ThreadQueue;
	friend void threadEntry(Thread* thread);

	const char* thread_name;
	State thread_state = State::NEW;
	unsigned running_on = NO_CORE;
	bool kill_requested = false;
	bool detached = false;       // owned by the scheduler (spawn): deleted after exiting
	Thread* next = nullptr;      // link in the ready list or a waiting room
	WaitingRoom* waiting_in = nullptr;  // while BLOCKED
	uint64_t saved_rsp = 0;      // valid while the thread is not running
	uintptr_t stack_top = 0;     // 0 = no stack yet

	// Get a stack (if there is none yet) and build the start frame on it
	void prepareStack();
};
