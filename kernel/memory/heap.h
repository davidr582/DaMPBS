#pragma once
// Kernel heap: memory for new and delete
//
// Small objects (up to 1 KiB) come from size classes 16, 32, ... 1024 bytes. Each class
// cuts whole pages ("slabs") into equal pieces. Every core keeps a few free pieces per
// class in its own cache, so most allocations need no lock and do not touch memory
// shared with other cores. Larger objects get page frames of their own.
//
// Pages of a slab stay with their class once they were cut; large objects return their
// frames when freed. Usable at every level (interrupts are disabled briefly inside).

#include <stddef.h>
#include <stdint.h>

namespace Heap {
	constexpr size_t SMALL_LIMIT = 1024;
	constexpr unsigned CLASS_COUNT = 7;   // 16 ... 1024

	// nullptr if there is not enough memory; the result is 16-byte aligned
	void* allocate(size_t size);
	void free(void* pointer);

	struct Stats {
		size_t small_objects;     // allocated small objects
		size_t small_bytes;       // their size (rounded up to the class)
		size_t slab_pages;        // pages cut into small objects
		size_t large_objects;
		size_t large_pages;
	};
	Stats stats();
}  // namespace Heap
