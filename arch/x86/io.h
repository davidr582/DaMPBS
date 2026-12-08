#pragma once
// Access to the x86 I/O port address space

#include <stdint.h>

namespace IO {
	inline void out8(uint16_t port, uint8_t value) { asm volatile("outb %0, %1" ::"a"(value), "Nd"(port)); }
	inline void out16(uint16_t port, uint16_t value) { asm volatile("outw %0, %1" ::"a"(value), "Nd"(port)); }
	inline void out32(uint16_t port, uint32_t value) { asm volatile("outl %0, %1" ::"a"(value), "Nd"(port)); }

	inline uint8_t in8(uint16_t port) {
		uint8_t value;
		asm volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
		return value;
	}
	inline uint16_t in16(uint16_t port) {
		uint16_t value;
		asm volatile("inw %1, %0" : "=a"(value) : "Nd"(port));
		return value;
	}
	inline uint32_t in32(uint16_t port) {
		uint32_t value;
		asm volatile("inl %1, %0" : "=a"(value) : "Nd"(port));
		return value;
	}
}  // namespace IO
