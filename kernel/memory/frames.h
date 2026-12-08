#pragma once
// Physical memory: allocation of 4 KiB page frames
//
// One bit per frame (1 = in use), built from the memory map of the boot loader.
// All physical memory is identity mapped (see Paging), so a frame address can be used
// as a pointer directly. Usable everywhere, also with interrupts disabled.

#include <stddef.h>
#include <stdint.h>

namespace Multiboot {
	struct Info;
}

namespace Frames {
	constexpr size_t SIZE = 4096;

	// Build the bitmap (BSP, once). Panics if there is no usable memory information.
	void init(const Multiboot::Info& info);

	// `count` physically contiguous frames; returns 0 if there is no such run.
	// (Frame 0 lies below 1 MiB and is never handed out, so 0 is free to mean "none".)
	uintptr_t allocate(size_t count = 1);
	void free(uintptr_t address, size_t count = 1);

	size_t freeCount();
	size_t usableCount();   // frames available to the kernel after boot

	// End of the highest usable memory region (everything below must be mapped)
	uintptr_t physicalEnd();
}  // namespace Frames
