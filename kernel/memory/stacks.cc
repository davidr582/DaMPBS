#include "kernel/memory/stacks.h"
#include "kernel/debug.h"
#include "kernel/memory/frames.h"
#include "kernel/memory/paging.h"
#include "kernel/sync/irqlock.h"

namespace {
	constexpr size_t SLOT_SIZE = KernelStacks::GUARD_SIZE + KernelStacks::SIZE;
	constexpr size_t STACK_PAGES = KernelStacks::SIZE / Paging::PAGE_SIZE;
	constexpr size_t SLOTS = Paging::STACK_REGION_SIZE / SLOT_SIZE;
	constexpr size_t WORDS = SLOTS / 64;
	static_assert(SLOTS % 64 == 0);

	IrqSpinlock lock;
	uint64_t slot_used[WORDS];   // bit set = slot taken
	size_t slots_in_use = 0;

	uintptr_t slotBase(size_t slot) { return Paging::STACK_REGION + slot * SLOT_SIZE; }
	uintptr_t stackBottom(size_t slot) { return slotBase(slot) + KernelStacks::GUARD_SIZE; }

	size_t takeSlot() {
		LockGuard<IrqSpinlock> hold(lock);
		for (size_t word = 0; word < WORDS; ++word) {
			if (slot_used[word] != ~0ull) {
				unsigned bit = __builtin_ctzll(~slot_used[word]);
				slot_used[word] |= 1ull << bit;
				++slots_in_use;
				return word * 64 + bit;
			}
		}
		return SLOTS;
	}

	void releaseSlot(size_t slot) {
		LockGuard<IrqSpinlock> hold(lock);
		kassert(slot_used[slot / 64] & (1ull << (slot % 64)));
		slot_used[slot / 64] &= ~(1ull << (slot % 64));
		--slots_in_use;
	}

	// Unmap the first `pages` pages of a stack and free their frames
	void unmapPages(size_t slot, size_t pages) {
		uintptr_t frames[STACK_PAGES];
		for (size_t i = 0; i < pages; ++i) {
			frames[i] = Paging::unmap(stackBottom(slot) + i * Paging::PAGE_SIZE);
		}
		// other cores may still have the old translations cached: frames are reused only after this
		Paging::flush(stackBottom(slot), pages);
		for (size_t i = 0; i < pages; ++i) {
			Frames::free(frames[i]);
		}
	}
}  // namespace

uintptr_t KernelStacks::allocate() {
	size_t slot = takeSlot();
	if (slot == SLOTS) {
		return 0;
	}
	for (size_t i = 0; i < STACK_PAGES; ++i) {
		uintptr_t frame = Frames::allocate();
		if (frame == 0 || !Paging::map(stackBottom(slot) + i * Paging::PAGE_SIZE, frame)) {
			if (frame != 0) {
				Frames::free(frame);
			}
			unmapPages(slot, i);
			releaseSlot(slot);
			return 0;
		}
	}
	return stackBottom(slot) + SIZE;
}

void KernelStacks::free(uintptr_t top) {
	kassert(top > Paging::STACK_REGION && (top - Paging::STACK_REGION) % SLOT_SIZE == 0);
	size_t slot = (top - Paging::STACK_REGION) / SLOT_SIZE - 1;
	unmapPages(slot, STACK_PAGES);
	releaseSlot(slot);
}

bool KernelStacks::isGuardPage(uintptr_t address) {
	if (address < Paging::STACK_REGION || address >= Paging::STACK_REGION + Paging::STACK_REGION_SIZE) {
		return false;
	}
	return (address - Paging::STACK_REGION) % SLOT_SIZE < GUARD_SIZE;
}

size_t KernelStacks::inUse() { return __atomic_load_n(&slots_in_use, __ATOMIC_RELAXED); }
