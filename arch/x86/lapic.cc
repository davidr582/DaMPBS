#include "arch/x86/lapic.h"
#include "arch/x86/mmio.h"
#include "arch/x86/msr.h"
#include "kernel/debug.h"
#include "kernel/vectors.h"

namespace {
	enum Register : uint32_t {
		ID = 0x020,
		VERSION = 0x030,
		TASK_PRIORITY = 0x080,
		EOI = 0x0B0,
		LOGICAL_DESTINATION = 0x0D0,
		DESTINATION_FORMAT = 0x0E0,
		SPURIOUS_VECTOR = 0x0F0,
		LVT_LINT0 = 0x350,
		LVT_LINT1 = 0x360,
		LVT_ERROR = 0x370,
		ERROR_STATUS = 0x280,
	};

	constexpr uint32_t SPURIOUS_APIC_ENABLE = 1 << 8;
	constexpr uint32_t LVT_MASKED = 1 << 16;
	constexpr uint32_t DESTINATION_FORMAT_FLAT = 0xFFFFFFFF;
	constexpr uint64_t APIC_BASE_ENABLE = 1 << 11;

	uintptr_t base = 0xFEE00000;

	uint32_t read(Register reg) { return MMIO::read32(base + reg); }
	void write(Register reg, uint32_t value) { MMIO::write32(base + reg, value); }
}  // namespace

void LApic::setBase(uintptr_t address) { base = address; }

void LApic::initCurrentCore(unsigned cpu) {
	kassert(cpu < 8);  // limit of the flat logical destination model

	// Global enable (normally already set by the firmware)
	Msr::write(Msr::APIC_BASE, Msr::read(Msr::APIC_BASE) | APIC_BASE_ENABLE);

	// Flat logical mode: each core gets one bit of the 8-bit logical ID
	write(DESTINATION_FORMAT, DESTINATION_FORMAT_FLAT);
	write(LOGICAL_DESTINATION, (1u << cpu) << 24);

	// LINT0/1 carry PIC (ExtINT) and NMI on some machines – not used by us
	write(LVT_LINT0, LVT_MASKED);
	write(LVT_LINT1, LVT_MASKED);
	write(LVT_ERROR, LVT_MASKED);
	write(ERROR_STATUS, 0);

	// Accept every priority
	write(TASK_PRIORITY, 0);

	// Software enable
	write(SPURIOUS_VECTOR, SPURIOUS_APIC_ENABLE | Vector::SPURIOUS);

	// Drop anything that might still be pending
	endOfInterrupt();
}

uint8_t LApic::id() { return static_cast<uint8_t>(read(ID) >> 24); }

uint8_t LApic::version() { return static_cast<uint8_t>(read(VERSION) & 0xFF); }

uint8_t LApic::logicalId() { return static_cast<uint8_t>(read(LOGICAL_DESTINATION) >> 24); }

void LApic::endOfInterrupt() { write(EOI, 0); }
