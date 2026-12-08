#pragma once
// Segment selectors (boot GDT in boot/entry.asm, final GDT in arch/x86/gdt.cc)

#include <stdint.h>

namespace Selector {
	constexpr uint16_t KERNEL_CODE = 0x08;
	constexpr uint16_t KERNEL_DATA = 0x10;
	constexpr uint16_t FIRST_TSS = 0x18;   // TSS of core n: FIRST_TSS + 16 * n
}  // namespace Selector
