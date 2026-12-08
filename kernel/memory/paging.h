#pragma once
// Page tables of the kernel (one address space, shared by all cores)
//
//  0 .. physical end    identity mapped with 2 MiB pages (at least 4 GiB, the topmost
//                       GiB below 4 GiB uncached for memory mapped devices). Only the
//                       very first page is left out, so null pointers fault.
//  STACK_REGION         kernel stacks, mapped page by page (see KernelStacks)
//
// The boot code in boot/entry.asm builds the first 4 GiB; init() extends these tables.

#include <stddef.h>
#include <stdint.h>

namespace Paging {
	constexpr size_t PAGE_SIZE = 4096;
	constexpr uintptr_t STACK_REGION = 0xFFFFFF0000000000;   // 510th entry of the top level
	constexpr size_t STACK_REGION_SIZE = 1ull << 30;

	// Map all physical memory, prepare the stack region, register the shootdown IPI (BSP, once)
	void init();

	// Unmap page 0, so that null pointer accesses fault (BSP, before other cores start)
	void protectNullPage();

	// Map one 4 KiB page of the stack region (no TLB flush needed: it was not mapped before).
	// Returns false if no page table could be allocated.
	bool map(uintptr_t virtual_address, uintptr_t physical_address);

	// Remove the mapping of one 4 KiB page of the stack region and return its frame.
	// The caller must flush() before the frame or the address range is used again.
	uintptr_t unmap(uintptr_t virtual_address);

	// Throw away stale TLB entries for these pages on *all* cores (TLB shootdown).
	// Waits until every core has done so; call with interrupts enabled and no spin locks held.
	void flush(uintptr_t virtual_address, size_t pages);

	// Whether the page of this address is mapped (for diagnostics)
	bool isMapped(uintptr_t virtual_address);
}  // namespace Paging
