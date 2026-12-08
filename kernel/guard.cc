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
		bool interrupts_were_enabled = false;   // state before enter(), restored by leave()
		GateQueue queue;
	};
	CoreState states[Config::CPU_MAX];

	// Run all pending epilogues of this core. Returns with interrupts disabled
	// and the queue empty, so nothing can be left behind when the caller unlocks.
	void runPendingEpilogues(CoreState& state, unsigned cpu) {
		for (;;) {
			CPU::disableInterrupts();
			Gate* gate = state.queue.dequeue(cpu);
			if (gate == nullptr) {
				return;
			}
			CPU::enableInterrupts();
			gate->epilogue();
		}
	}

	// Leave the epilogue level; interrupts stay disabled
	void release(CoreState& state, unsigned cpu) {
		runPendingEpilogues(state, cpu);
		big_kernel_lock.unlock();
		state.active = false;
	}
}  // namespace

void Guard::enter() {
	bool enabled = CPU::saveAndDisableInterrupts();
	CoreState& state = states[Core::id()];
	kassert(!state.active);
	// From now on interrupts on this core queue their epilogues instead of taking the lock
	state.active = true;
	state.interrupts_were_enabled = enabled;
	CPU::restoreInterrupts(enabled);
	big_kernel_lock.lock();
}

void Guard::leave() {
	CPU::disableInterrupts();
	unsigned cpu = Core::id();
	CoreState& state = states[cpu];
	kassert(state.active);
	bool enabled = state.interrupts_were_enabled;
	release(state, cpu);
	CPU::restoreInterrupts(enabled);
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
	big_kernel_lock.lock();
	CPU::enableInterrupts();   // epilogues are interruptible
	gate.epilogue();
	release(state, cpu);       // returns with interrupts disabled, as the dispatcher expects
}
