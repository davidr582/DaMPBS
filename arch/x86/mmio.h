#pragma once
// Access to memory-mapped device registers

#include <stdint.h>

namespace MMIO {
	inline uint32_t read32(uintptr_t address) { return *reinterpret_cast<volatile uint32_t*>(address); }
	inline void write32(uintptr_t address, uint32_t value) { *reinterpret_cast<volatile uint32_t*>(address) = value; }
}  // namespace MMIO
