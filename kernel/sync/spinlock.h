#pragma once
// Test-and-test-and-set spin lock
//
// Simple and fast without contention, but unfair: a core may lose the race for the
// lock over and over again. See Ticketlock for a fair variant.

#include "arch/x86/cpu.h"

class Spinlock {
public:
	constexpr Spinlock() = default;
	Spinlock(const Spinlock&) = delete;
	Spinlock& operator=(const Spinlock&) = delete;

	void lock() {
		while (__atomic_exchange_n(&locked, true, __ATOMIC_ACQUIRE)) {
			// wait with plain reads: they stay in the local cache instead of bouncing the line
			while (__atomic_load_n(&locked, __ATOMIC_RELAXED)) {
				CPU::relax();
			}
		}
	}

	bool tryLock() { return !__atomic_exchange_n(&locked, true, __ATOMIC_ACQUIRE); }

	void unlock() { __atomic_store_n(&locked, false, __ATOMIC_RELEASE); }

	bool isLocked() const { return __atomic_load_n(&locked, __ATOMIC_RELAXED); }

private:
	bool locked = false;
};
