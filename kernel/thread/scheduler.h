#pragma once
// Multiprocessor scheduler: one ready list for all cores, round robin, preemptive
//
// All functions except readyCount() must be called while holding the Guard (epilogue
// level, or inside a GuardedSection). The guard protects the ready list and the waiting
// rooms and is held across every context switch, so no other core can pick a thread
// before its context has been saved completely.

#include "kernel/thread/thread.h"
#include "kernel/thread/threadqueue.h"

class Scheduler {
public:
	// Register the IPI gates (BSP, once)
	static void init();

	// Start scheduling on the executing core: create its idle thread, run the first thread.
	// Call at level 0 (not holding the guard); never returns.
	[[noreturn]] static void startCurrentCore();

	// Append a thread to the ready list (wakes an idle core if there is one).
	// A NEW thread gets its stack here.
	static void ready(Thread& thread);

	// Like ready(), for a thread created with new: the scheduler owns it from now on and
	// deletes it (with its stack) as soon as it has exited or was killed
	static void spawn(Thread* thread);

	// Give up the core: the current thread goes to the end of the ready list
	static void resume();

	// Put the current thread to sleep in `room` until wakeup() (not from an epilogue)
	static void block(WaitingRoom& room);

	// Take a blocked thread out of its waiting room and make it ready
	static void wakeup(Thread& thread);

	// End the current thread
	[[noreturn]] static void exit();

	// End any thread: ready or blocked ones are removed, running ones on other cores get an IPI
	static void kill(Thread& thread);

	// Thread running on the executing core
	static Thread& active();

	// Kill IPI arrived: end the current thread if kill() asked for it
	static void onKillRequest();

	// Number of threads waiting in the ready list (may be read without the guard)
	static unsigned readyCount();

	// Internal: first thing a thread does after a context switch to it. Deletes the
	// thread it replaced if that one was spawned and has exited (it could not delete
	// itself: it was still running on its own stack).
	static void finishSwitch();

private:
	static void switchTo(Thread& next);
	static void switchToNext();
};
