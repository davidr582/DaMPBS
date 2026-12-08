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

	// The ready list (protected by the guard)
	Thread* ready_head = nullptr;
	Thread* ready_tail = nullptr;
	unsigned ready_count = 0;

	// Cores currently running their idle thread (bit = core index, protected by the guard)
	uint32_t idle_cores = 0;

	bool isIdle(const Thread& thread) {
		return &thread >= &idle_threads[0] && &thread < &idle_threads[Config::CPU_MAX];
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
	kassert(thread.thread_state == Thread::State::NEW || thread.thread_state == Thread::State::RUNNING);
	thread.thread_state = Thread::State::READY;
	thread.next = nullptr;
	if (ready_tail == nullptr) {
		ready_head = &thread;
	} else {
		ready_tail->next = &thread;
	}
	ready_tail = &thread;
	__atomic_store_n(&ready_count, ready_count + 1, __ATOMIC_RELAXED);

	// Wake one sleeping core (if any) so the thread does not wait for the next timer tick
	if (idle_cores != 0) {
		unsigned cpu = __builtin_ctz(idle_cores);
		if (cpu != Core::id()) {
			LApic::sendIpi(Core::local(cpu).apic_id, Vector::WAKEUP);
		}
	}
}

Thread* Scheduler::takeReady() {
	Thread* thread = ready_head;
	if (thread != nullptr) {
		ready_head = thread->next;
		if (ready_head == nullptr) {
			ready_tail = nullptr;
		}
		thread->next = nullptr;
		__atomic_store_n(&ready_count, ready_count - 1, __ATOMIC_RELAXED);
	}
	return thread;
}

void Scheduler::removeReady(Thread& thread) {
	Thread** link = &ready_head;
	Thread* previous = nullptr;
	while (*link != nullptr && *link != &thread) {
		previous = *link;
		link = &(*link)->next;
	}
	if (*link == nullptr) {
		return;
	}
	*link = thread.next;
	if (ready_tail == &thread) {
		ready_tail = previous;
	}
	thread.next = nullptr;
	__atomic_store_n(&ready_count, ready_count - 1, __ATOMIC_RELAXED);
}

// Switch the executing core from the current thread to `next`.
// The caller has already decided what happens to the current thread (ready list, exited).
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

	context_switch(&current.saved_rsp, next.saved_rsp);
	// back again (the guard is still held) – possibly on another core
}

void Scheduler::onKillRequest() {
	kassert(Guard::active());
	if (active().kill_requested) {
		exit();
	}
}

void Scheduler::resume() {
	kassert(Guard::active());
	if (Core::local().current == nullptr) {
		return;  // scheduling has not started on this core yet
	}
	Thread& current = active();
	Thread* next = takeReady();
	if (next == nullptr) {
		return;  // nothing else to run: keep going
	}

	if (current.kill_requested) {
		current.thread_state = Thread::State::EXITED;
	} else if (!isIdle(current)) {
		ready(current);
	}
	switchTo(*next);
}

void Scheduler::exit() {
	kassert(Guard::active());
	Thread& current = active();
	kassert(!isIdle(current));
	current.thread_state = Thread::State::EXITED;
	Thread* next = takeReady();
	switchTo(next != nullptr ? *next : idle_threads[Core::id()]);
	panic("exited thread was resumed");
}

void Scheduler::kill(Thread& thread) {
	kassert(Guard::active());
	switch (thread.thread_state) {
		case Thread::State::READY:
			removeReady(thread);
			thread.thread_state = Thread::State::EXITED;
			thread.running_on = Thread::NO_CORE;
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
}

void Scheduler::startCurrentCore() {
	unsigned cpu = Core::id();
	Thread& idle = idle_threads[cpu];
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
