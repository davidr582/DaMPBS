#include "arch/x86/idt.h"
#include "arch/x86/gdt.h"
#include "arch/x86/gdt_selectors.h"

#include <stdint.h>

extern "C" const uint64_t interrupt_stub_table[256];  // arch/x86/interrupt_entry.asm

namespace {
	struct Gate {
		uint16_t offset_low;
		uint16_t selector;
		uint8_t ist;          // interrupt stack table index, 0 = none
		uint8_t attributes;
		uint16_t offset_mid;
		uint32_t offset_high;
		uint32_t reserved;
	} __attribute__((packed));
	static_assert(sizeof(Gate) == 16);

	constexpr uint8_t GATE_PRESENT = 1 << 7;
	constexpr uint8_t GATE_TYPE_INTERRUPT = 0xE;  // clears IF on entry
	constexpr unsigned DOUBLE_FAULT = 8;

	struct Pointer {
		uint16_t limit;
		const Gate* base;
	} __attribute__((packed));

	alignas(16) Gate table[256];
}  // namespace

void Idt::init() {
	for (unsigned vector = 0; vector < 256; ++vector) {
		uint64_t target = interrupt_stub_table[vector];
		table[vector] = Gate{
		    .offset_low = static_cast<uint16_t>(target),
		    .selector = Selector::KERNEL_CODE,
		    // a double fault often means "stack full": it gets a stack of its own (see Gdt)
		    .ist = static_cast<uint8_t>(vector == DOUBLE_FAULT ? Gdt::DOUBLE_FAULT_IST : 0),
		    .attributes = GATE_PRESENT | GATE_TYPE_INTERRUPT,
		    .offset_mid = static_cast<uint16_t>(target >> 16),
		    .offset_high = static_cast<uint32_t>(target >> 32),
		    .reserved = 0,
		};
	}
}

void Idt::load() {
	Pointer pointer{sizeof(table) - 1, table};
	asm volatile("lidt %0" ::"m"(pointer));
}
