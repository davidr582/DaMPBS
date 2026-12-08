#pragma once
// Model specific registers

#include <stdint.h>

namespace Msr {
	enum Register : uint32_t {
		APIC_BASE = 0x1B,
		EFER = 0xC0000080,
		FS_BASE = 0xC0000100,
		GS_BASE = 0xC0000101,
		KERNEL_GS_BASE = 0xC0000102,
	};

	inline uint64_t read(Register reg) {
		uint32_t low, high;
		asm volatile("rdmsr" : "=a"(low), "=d"(high) : "c"(reg));
		return (static_cast<uint64_t>(high) << 32) | low;
	}

	inline void write(Register reg, uint64_t value) {
		asm volatile("wrmsr" ::"c"(reg), "a"(static_cast<uint32_t>(value)), "d"(static_cast<uint32_t>(value >> 32)));
	}
}  // namespace Msr
