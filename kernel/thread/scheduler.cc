#include "kernel/thread/scheduler.h"
#include "arch/x86/cpu.h"
#include "arch/x86/lapic.h"
#include "kernel/core.h"
#include "kernel/debug.h"
#include "kernel/guard.h"
#include "kernel/interrupts.h"
#include "kernel/vectors.h"

extern "C" {
	// arch/x86/context.asm
	void context_switch(uint64_t* save_rsp, uint64_t next_rsp);
	[[noreturn]] void context_launch(uint64_t next_rsp);
}

namespace {
	// One idle thread per core: runs when there is nothing else to do and sleeps with hlt
	class IdleThread : public Thread {
	public:
		IdleThread() : Thread("idle") {}

		void action() override {
			for (;;) {
				// Check and sleep without a gap: with interrupts off, a wakeup IPI sent after
				// the check stays pending, and `sti; hlt` lets it end the sleep at once.
				CPU::disableInterrupts();
				if (Scheduler::readyCount() == 0) {
					CPU::idle();
				} else {
					CPU::enableInterrupts();
				}
				GuardedSection section;
				Scheduler::resume();
			}
		}
	};

	IdleThread idle_threads[Config::CPU_MAX];

	ThreadQueue ready_list;          // protected by the guard
	unsigned ready_count = 0;        // copy of ready_list.size() for readers without the guard

	// Cores currently running their idle thread (bit = core index, protected by the guard)
	uint32_t idle_cores = 0;

	bool isIdle(const Thread& thread) {
		return &thread >= &idle_threads[0] && &thread < &idle_threads[Config::CPU_MAX];
	}

	void updateReadyCount() { __atomic_store_n(&ready_count, ready_list.size(), __ATOMIC_RELAXED); }

	Thread* takeReady() {
		Thread* thread = ready_list.dequeue();
		updateReadyCount();
		return thread;
	}

	// Wakeup IPI: the interrupt alone ends `hlt` in the idle thread, nothing else to do
	class WakeupGate : public Gate {
	public:
		bool prologue(InterruptFrame&) override { return false; }
	} wakeup_gate;

	// Kill IPI: the thread running on this core was killed by another core
	class KillGate : public Gate {
	public:
		bool prologue(InterruptFrame&) override { return true; }
		void epilogue() override { Scheduler::onKillRequest(); }
	} kill_gate;
}  // namespace

Thread& Scheduler::active() { return *Core::local().current; }

unsigned Scheduler::readyCount() { return __atomic_load_n(&ready_count, __ATOMIC_RELAXED); }

void Scheduler::init() {
	Interrupts::assign(Vector::WAKEUP, wakeup_gate);
	Interrupts::assign(Vector::KILL, kill_gate);
}

void Scheduler::ready(Thread& thread) {
	kassert(Guard::active());
	kassert(thread.thread_state != Thread::State::READY && thread.thread_state != Thread::State::EXITED);
	if (thread.thread_state == Thread::State::NEW) {
		thread.prepareStack();
	}
	thread.thread_state = Thread::State::READY;
	ready_list.enqueue(thread);
	updateReadyCount();

	// Wake one sleeping core (if any) so the thread does not wait for the next timer tick
	if (idle_cores != 0) {
		unsigned cpu = __builtin_ctz(idle_cores);
		if (cpu != Core::id()) {
			LApic::sendIpi(Core::local(cpu).apic_id, Vector::WAKEUP);
		}
	}
}

void Scheduler::spawn(Thread* thread) {
	kassert(thread != nullptr && thread->thread_state == Thread::State::NEW);
	thread->detached = true;
	ready(*thread);
}

void Scheduler::finishSwitch() {
	kassert(Guard::active());
	CoreLocal& core = Core::local();
	Thread* finished = core.finished;
	if (finished != nullptr) {
		core.finished = nullptr;
		delete finished;   // frees the stack we just left
	}
}

// Switch the executing core from the current thread to `next`.
// The caller has already decided what happens to the current thread (ready, blocked, exited).
void Scheduler::switchTo(Thread& next) {
	unsigned cpu = Core::id();
	Thread& current = active();
	if (&next == &current) {
		return;
	}

	if (isIdle(current)) {
		idle_cores &= ~(1u << cpu);
	}
	if (isIdle(next)) {
		idle_cores |= 1u << cpu;
	}
	current.running_on = Thread::NO_CORE;
	next.thread_state = Thread::State::RUNNING;
	next.running_on = cpu;
	Core::local().current = &next;
	if (current.thread_state == Thread::State::EXITED && current.detached) {
		Core::local().finished = &current;   // `next` deletes it once we are off its stack
	}

	context_switch(&current.saved_rsp, next.saved_rsp);
	// back again (the guard is still held) – possibly on another core
	finishSwitch();
}

// The current thread cannot continue: run the next ready thread or this core's idle thread
void Scheduler::switchToNext() {
	Thread* next = takeReady();
	switchTo(next != nullptr ? *next : idle_threads[Core::id()]);
}

void Scheduler::resume() {
	kassert(Guard::active());
	if (Core::local().current == nullptr) {
		return;  // scheduling has not started on this core yet
	}
	Thread& current = active();
	if (readyCount() == 0) {
		return;  // nothing else to run: keep going
	}

	if (current.kill_requested) {
		current.thread_state = Thread::State::EXITED;
	} else if (!isIdle(current)) {
		ready(current);
	}
	switchToNext();
}

void Scheduler::block(WaitingRoom& room) {
	kassert(Guard::active());
	Thread& current = active();
	kassert(!isIdle(current));
	current.thread_state = Thread::State::BLOCKED;
	current.waiting_in = &room;
	room.enqueue(current);
	switchToNext();
	// woken up (wakeup() has removed us from the room)
}

void Scheduler::wakeup(Thread& thread) {
	kassert(Guard::active());
	kassert(thread.thread_state == Thread::State::BLOCKED && thread.waiting_in != nullptr);
	thread.waiting_in->remove(thread);
	thread.waiting_in = nullptr;
	ready(thread);
}

void Scheduler::onKillRequest() {
	kassert(Guard::active());
	if (active().kill_requested) {
		exit();
	}
}

void Scheduler::exit() {
	kassert(Guard::active());
	Thread& current = active();
	kassert(!isIdle(current));
	current.thread_state = Thread::State::EXITED;
	switchToNext();
	panic("exited thread was resumed");
}

void Scheduler::kill(Thread& thread) {
	kassert(Guard::active());
	Thread::State before = thread.thread_state;
	switch (thread.thread_state) {
		case Thread::State::READY:
			ready_list.remove(thread);
			updateReadyCount();
			thread.thread_state = Thread::State::EXITED;
			break;
		case Thread::State::BLOCKED:
			thread.waiting_in->abandon(thread);
			thread.waiting_in = nullptr;
			thread.thread_state = Thread::State::EXITED;
			break;
		case Thread::State::RUNNING:
			if (&thread == &active()) {
				exit();
			}
			// running on another core: that core ends it in its kill epilogue
			thread.kill_requested = true;
			LApic::sendIpi(Core::local(thread.running_on).apic_id, Vector::KILL);
			break;
		case Thread::State::NEW:
			thread.thread_state = Thread::State::EXITED;
			break;
		case Thread::State::EXITED:
			break;
	}
	// not running: a spawned thread can go right away
	if (thread.detached && before != Thread::State::RUNNING && before != Thread::State::EXITED) {
		delete &thread;
	}
}

void Scheduler::startCurrentCore() {
	unsigned cpu = Core::id();
	Thread& idle = idle_threads[cpu];
	idle.prepareStack();
	idle.running_on = cpu;
	idle.thread_state = Thread::State::RUNNING;
	Core::local().current = &idle;

	Guard::enter();   // thread_entry() of the first thread leaves it
	Thread* first = takeReady();
	Thread& next = first != nullptr ? *first : idle;
	if (&next == &idle) {
		idle_cores |= 1u << cpu;
	}
	next.thread_state = Thread::State::RUNNING;
	next.running_on = cpu;
	Core::local().current = &next;
	context_launch(next.saved_rsp);
}
