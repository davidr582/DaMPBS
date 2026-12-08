#pragma once
// Locks for data shared with interrupt handlers (prologues)
//
// While a core holds such a lock, its interrupts are disabled. Otherwise an interrupt
// handler on the same core could try to take the lock it already holds: deadlock.

#include "arch/x86/cpu.h"
#include "kernel/sync/spinlock.h"

class IrqSpinlock {
public:
	void lock() {
		bool enabled = CPU::saveAndDisableInterrupts();
		inner.lock();
		interrupts_were_enabled = enabled;   // written only while holding the lock
	}

	void unlock() {
		bool enabled = interrupts_were_enabled;
		inner.unlock();
		CPU::restoreInterrupts(enabled);
	}

private:
	Spinlock inner;
	bool interrupts_were_enabled = false;
};

// RAII: holds a lock for the lifetime of a scope
template <typename Lock>
class LockGuard {
public:
	explicit LockGuard(Lock& lock) : lock(lock) { lock.lock(); }
	~LockGuard() { lock.unlock(); }
	LockGuard(const LockGuard&) = delete;
	LockGuard& operator=(const LockGuard&) = delete;

private:
	Lock& lock;
};
