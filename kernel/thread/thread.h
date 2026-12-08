#pragma once
// A thread of control with its own stack
//
// Derive from Thread, implement action() and hand the object to Scheduler::ready().
// When action() returns, the thread exits.

#include <stddef.h>
#include <stdint.h>

class WaitingRoom;

class Thread {
public:
	enum class State : uint8_t { NEW, READY, RUNNING, BLOCKED, EXITED };

	static constexpr size_t STACK_SIZE = 16 * 1024;
	static constexpr unsigned NO_CORE = ~0u;

	explicit Thread(const char* name);
	Thread(const Thread&) = delete;
	Thread& operator=(const Thread&) = delete;

	virtual void action() = 0;

	const char* name() const { return thread_name; }
	State state() const { return thread_state; }
	// Core the thread runs on (NO_CORE if it is not running)
	unsigned core() const { return running_on; }

	// Prepare an exited thread to run action() from the start again (then call Scheduler::ready())
	void reset();

protected:
	~Thread() = default;

private:
	friend class Scheduler;
	friend class ThreadQueue;
	friend void threadEntry(Thread* thread);

	const char* thread_name;
	State thread_state = State::NEW;
	unsigned running_on = NO_CORE;
	bool kill_requested = false;
	Thread* next = nullptr;      // link in the ready list or a waiting room
	WaitingRoom* waiting_in = nullptr;  // while BLOCKED
	uint64_t saved_rsp = 0;      // valid while the thread is not running
	alignas(16) uint8_t stack[STACK_SIZE];

	void prepareStack();
};
