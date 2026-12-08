#pragma once
// Segment selectors of the GDT set up in boot/entry.asm

#include <stdint.h>

namespace Selector {
	constexpr uint16_t KERNEL_CODE = 0x08;
	constexpr uint16_t KERNEL_DATA = 0x10;
}  // namespace Selector
