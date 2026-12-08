#pragma once
// Kernel stacks of the threads, each protected by unmapped guard pages
//
// The stack region (see Paging) is divided into slots. In every slot only the upper
// half is mapped: a thread running over the end of its stack touches the guard pages
// below and gets a page fault (reported as "stack overflow") instead of silently
// overwriting the memory next to it.
//
//   slot:  | guard (GUARD_SIZE, unmapped) | stack (SIZE, mapped) |
//                                                               ^ top

#include <stddef.h>
#include <stdint.h>

namespace KernelStacks {
	constexpr size_t SIZE = 16 * 1024;
	constexpr size_t GUARD_SIZE = 16 * 1024;

	// Map a fresh stack and return its top (16-byte aligned), or 0 if memory is short
	uintptr_t allocate();

	// Unmap a stack and give its frames back. It must not be in use on any core.
	void free(uintptr_t top);

	// Whether the address lies in the guard pages of some stack
	bool isGuardPage(uintptr_t address);

	size_t inUse();
}  // namespace KernelStacks
