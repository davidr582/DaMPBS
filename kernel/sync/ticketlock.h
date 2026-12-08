#pragma once
// Ticket lock: cores are served in the order in which they asked for the lock (FIFO)

#include <stdint.h>

#include "arch/x86/cpu.h"

class Ticketlock {
public:
	constexpr Ticketlock() = default;
	Ticketlock(const Ticketlock&) = delete;
	Ticketlock& operator=(const Ticketlock&) = delete;

	void lock() {
		uint32_t ticket = __atomic_fetch_add(&next_ticket, 1, __ATOMIC_RELAXED);
		while (__atomic_load_n(&now_serving, __ATOMIC_ACQUIRE) != ticket) {
			CPU::relax();
		}
	}

	void unlock() {
		// only the holder writes now_serving, so a plain increment is enough
		uint32_t next = __atomic_load_n(&now_serving, __ATOMIC_RELAXED) + 1;
		__atomic_store_n(&now_serving, next, __ATOMIC_RELEASE);
	}

	bool isLocked() const {
		return __atomic_load_n(&now_serving, __ATOMIC_RELAXED) != __atomic_load_n(&next_ticket, __ATOMIC_RELAXED);
	}

private:
	uint32_t next_ticket = 0;
	uint32_t now_serving = 0;
};
