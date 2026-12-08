#include "arch/x86/lapic.h"
#include "arch/x86/cpu.h"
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
		COMMAND_LOW = 0x300,    // writing this register sends the IPI
		COMMAND_HIGH = 0x310,   // destination in bits 24-31
	};

	// Interrupt command register (low half)
	constexpr uint32_t ICR_DELIVERY_FIXED = 0b000 << 8;
	constexpr uint32_t ICR_DELIVERY_INIT = 0b101 << 8;
	constexpr uint32_t ICR_DELIVERY_STARTUP = 0b110 << 8;
	constexpr uint32_t ICR_PENDING = 1 << 12;
	constexpr uint32_t ICR_ASSERT = 1 << 14;
	constexpr uint32_t ICR_LEVEL_TRIGGERED = 1 << 15;
	constexpr uint32_t ICR_ALL_EXCLUDING_SELF = 0b11 << 18;

	constexpr uint32_t SPURIOUS_APIC_ENABLE = 1 << 8;
	constexpr uint32_t LVT_MASKED = 1 << 16;
	constexpr uint32_t DESTINATION_FORMAT_FLAT = 0xFFFFFFFF;
	constexpr uint64_t APIC_BASE_ENABLE = 1 << 11;

	uintptr_t base = 0xFEE00000;

	uint32_t read(Register reg) { return MMIO::read32(base + reg); }
	void write(Register reg, uint32_t value) { MMIO::write32(base + reg, value); }

	void waitUntilSent() {
		while (read(COMMAND_LOW) & ICR_PENDING) {
			CPU::relax();
		}
	}

	void sendCommand(uint8_t apic_id, uint32_t command) {
		waitUntilSent();
		write(COMMAND_HIGH, static_cast<uint32_t>(apic_id) << 24);
		write(COMMAND_LOW, command);
		waitUntilSent();
	}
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

void LApic::sendInit(uint8_t apic_id) {
	sendCommand(apic_id, ICR_DELIVERY_INIT | ICR_ASSERT | ICR_LEVEL_TRIGGERED);
	// "de-assert" message: required by old (82489DX) APICs, ignored by newer ones
	sendCommand(apic_id, ICR_DELIVERY_INIT | ICR_LEVEL_TRIGGERED);
}

void LApic::sendStartup(uint8_t apic_id, uint8_t page) {
	sendCommand(apic_id, ICR_DELIVERY_STARTUP | ICR_ASSERT | page);
}

void LApic::sendIpi(uint8_t apic_id, uint8_t vector) {
	sendCommand(apic_id, ICR_DELIVERY_FIXED | ICR_ASSERT | vector);
}

void LApic::sendIpiToOthers(uint8_t vector) {
	sendCommand(0, ICR_DELIVERY_FIXED | ICR_ASSERT | ICR_ALL_EXCLUDING_SELF | vector);
}
