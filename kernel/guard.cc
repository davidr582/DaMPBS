#include "kernel/guard.h"
#include "arch/x86/cpu.h"
#include "kernel/core.h"
#include "kernel/debug.h"
#include "kernel/interrupts.h"
#include "kernel/sync/ticketlock.h"

// Epilogue queue of one core. Only that core touches it, always with interrupts disabled,
// so it needs no lock. A gate is queued at most once per core (Gate::queued).
class GateQueue {
public:
	void enqueue(Gate& gate, unsigned cpu) {
		if (gate.queued[cpu]) {
			return;  // already pending: one epilogue run covers both interrupts
		}
		if (count == CAPACITY) {
			panic("epilogue queue overflow");
		}
		gate.queued[cpu] = true;
		slots[(first + count) % CAPACITY] = &gate;
		++count;
	}

	Gate* dequeue(unsigned cpu) {
		if (count == 0) {
			return nullptr;
		}
		Gate* gate = slots[first];
		first = (first + 1) % CAPACITY;
		--count;
		gate->queued[cpu] = false;
		return gate;
	}

private:
	static constexpr unsigned CAPACITY = 64;
	Gate* slots[CAPACITY];
	unsigned first = 0;
	unsigned count = 0;
};

namespace {
	// Fair lock, so that no core starves while others keep handling interrupts
	Ticketlock big_kernel_lock;

	struct CoreState {
		// read from interrupt context of the same core: volatile keeps the compiler honest
		volatile bool active = false;
		GateQueue queue;
	};
	CoreState states[Config::CPU_MAX];

	// Important for threads: an epilogue may switch to another thread, and the current
	// thread may continue later on a *different core*. So the core is looked up again
	// after every epilogue instead of being remembered across it.

	// Run all pending epilogues of the executing core. Returns with interrupts disabled
	// and the queue empty, so nothing can be left behind when the caller unlocks.
	void runPendingEpilogues() {
		for (;;) {
			CPU::disableInterrupts();
			unsigned cpu = Core::id();
			Gate* gate = states[cpu].queue.dequeue(cpu);
			if (gate == nullptr) {
				return;
			}
			CPU::enableInterrupts();
			gate->epilogue();
		}
	}

	// Leave the epilogue level; interrupts stay disabled
	void release() {
		runPendingEpilogues();
		big_kernel_lock.unlock();
		states[Core::id()].active = false;
	}
}  // namespace

void Guard::enter() {
	CPU::disableInterrupts();
	CoreState& state = states[Core::id()];
	kassert(!state.active);
	// From now on interrupts on this core queue their epilogues instead of taking the lock
	state.active = true;
	CPU::enableInterrupts();
	big_kernel_lock.lock();
}

// Level 0 always runs with interrupts enabled. (Remembering the state of enter() per core
// would be wrong as soon as threads move between cores.)
void Guard::leave() {
	CPU::disableInterrupts();
	kassert(states[Core::id()].active);
	release();
	CPU::enableInterrupts();
}

bool Guard::active() {
	bool enabled = CPU::saveAndDisableInterrupts();
	bool result = states[Core::id()].active;
	CPU::restoreInterrupts(enabled);
	return result;
}

void Guard::relay(Gate& gate) {
	unsigned cpu = Core::id();
	CoreState& state = states[cpu];

	if (state.active) {
		// this core is at epilogue level (or waiting for the lock): run it later
		state.queue.enqueue(gate, cpu);
		return;
	}

	state.active = true;
	// Wait for the lock with interrupts enabled (like enter()): the core holding the guard
	// may itself be waiting for this core to answer an IPI (TLB shootdown). Interrupts
	// arriving meanwhile find `active` set and only queue their epilogues.
	CPU::enableInterrupts();
	big_kernel_lock.lock();
	gate.epilogue();          // may switch threads: we might be on another core afterwards
	release();                 // returns with interrupts disabled, as the dispatcher expects
}
