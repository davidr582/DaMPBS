#include "arch/x86/gdt.h"
#include "arch/x86/gdt_selectors.h"
#include "kernel/config.h"

#include <stddef.h>
#include <stdint.h>

namespace {
	struct TaskStateSegment {
		uint32_t reserved0;
		uint64_t rsp[3];        // stacks for privilege changes (no user mode yet)
		uint64_t reserved1;
		uint64_t ist[7];        // interrupt stack table, entries 1..7
		uint64_t reserved2;
		uint16_t reserved3;
		uint16_t io_map_base;   // = size: no I/O permission bitmap
	} __attribute__((packed));
	static_assert(sizeof(TaskStateSegment) == 104);

	constexpr size_t FAULT_STACK_SIZE = 16 * 1024;

	// null, kernel code, kernel data, then a 16-byte TSS descriptor per core
	constexpr unsigned FIRST_TSS_SLOT = Selector::FIRST_TSS / 8;
	uint64_t table[FIRST_TSS_SLOT + 2 * Config::CPU_MAX];

	TaskStateSegment tss[Config::CPU_MAX];
	alignas(16) uint8_t fault_stacks[Config::CPU_MAX][FAULT_STACK_SIZE];

	struct Pointer {
		uint16_t limit;
		const uint64_t* base;
	} __attribute__((packed));

	constexpr uint64_t TYPE_AVAILABLE_TSS = 0x9;
	constexpr uint64_t PRESENT = 1ull << 47;
}  // namespace

void Gdt::init() {
	table[0] = 0;
	table[Selector::KERNEL_CODE / 8] = 0x00AF9A000000FFFF;   // 64-bit code, ring 0
	table[Selector::KERNEL_DATA / 8] = 0x00CF92000000FFFF;   // data, ring 0

	for (unsigned cpu = 0; cpu < Config::CPU_MAX; ++cpu) {
		TaskStateSegment& segment = tss[cpu];
		segment.ist[DOUBLE_FAULT_IST - 1] = reinterpret_cast<uintptr_t>(fault_stacks[cpu] + FAULT_STACK_SIZE);
		segment.io_map_base = sizeof(TaskStateSegment);

		auto base = reinterpret_cast<uint64_t>(&segment);
		uint64_t limit = sizeof(TaskStateSegment) - 1;
		table[FIRST_TSS_SLOT + 2 * cpu] = (limit & 0xFFFF) | ((base & 0xFFFFFF) << 16) | (TYPE_AVAILABLE_TSS << 40) |
		                                  PRESENT | ((limit >> 16 & 0xF) << 48) | ((base >> 24 & 0xFF) << 56);
		table[FIRST_TSS_SLOT + 2 * cpu + 1] = base >> 32;
	}
}

void Gdt::loadCurrentCore(unsigned cpu) {
	// Code and data descriptors are the same as in the boot GDT, so the segment
	// registers stay valid and need not be reloaded.
	Pointer pointer{sizeof(table) - 1, table};
	asm volatile("lgdt %0" ::"m"(pointer));
	uint16_t selector = Selector::FIRST_TSS + 16 * cpu;
	asm volatile("ltr %0" ::"r"(selector));
}
