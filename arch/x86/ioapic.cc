#include "arch/x86/ioapic.h"
#include "arch/x86/mmio.h"
#include "arch/x86/platform.h"
#include "kernel/debug.h"
#include "kernel/sync/irqlock.h"

namespace {
	// Indirect register access: write the register number to SELECT, then use WINDOW
	constexpr uintptr_t SELECT = 0x00;
	constexpr uintptr_t WINDOW = 0x10;

	constexpr uint32_t REG_VERSION = 0x01;
	constexpr uint32_t REG_REDIRECTION_BASE = 0x10;  // two 32-bit registers per input

	// Redirection entry, low half
	constexpr uint32_t DELIVERY_LOWEST_PRIORITY = 0b001 << 8;
	constexpr uint32_t DESTINATION_LOGICAL = 1 << 11;
	constexpr uint32_t POLARITY_ACTIVE_LOW = 1 << 13;
	constexpr uint32_t TRIGGER_LEVEL = 1 << 15;
	constexpr uint32_t MASKED = 1 << 16;
	// high half
	constexpr unsigned DESTINATION_SHIFT = 24;

	// SELECT/WINDOW access takes two steps: cores must not interleave them
	IrqSpinlock lock;
	uintptr_t base = 0;
	unsigned input_count = 0;

	uint32_t read(uint32_t reg) {
		MMIO::write32(base + SELECT, reg);
		return MMIO::read32(base + WINDOW);
	}

	void write(uint32_t reg, uint32_t value) {
		MMIO::write32(base + SELECT, reg);
		MMIO::write32(base + WINDOW, value);
	}

	uint32_t lowRegister(unsigned input) { return REG_REDIRECTION_BASE + 2 * input; }
	uint32_t highRegister(unsigned input) { return REG_REDIRECTION_BASE + 2 * input + 1; }

	unsigned inputOf(unsigned isa_irq) {
		unsigned input = Platform::isaIrq(isa_irq).gsi - Platform::ioApicGsiBase();
		kassert(input < input_count);
		return input;
	}
}  // namespace

void IOApic::init() {
	base = Platform::ioApicAddress();
	kassert(base != 0);
	input_count = ((read(REG_VERSION) >> 16) & 0xFF) + 1;

	for (unsigned input = 0; input < input_count; ++input) {
		write(lowRegister(input), MASKED);
		write(highRegister(input), 0);
	}
}

void IOApic::routeIsa(unsigned isa_irq, uint8_t vector, uint8_t destination) {
	LockGuard<IrqSpinlock> hold(lock);
	Platform::IsaIrq wiring = Platform::isaIrq(isa_irq);
	unsigned input = inputOf(isa_irq);

	uint32_t low = vector | DELIVERY_LOWEST_PRIORITY | DESTINATION_LOGICAL | MASKED;
	if (wiring.active_low) {
		low |= POLARITY_ACTIVE_LOW;
	}
	if (wiring.level_triggered) {
		low |= TRIGGER_LEVEL;
	}
	// write the high half first, the entry is still masked
	write(highRegister(input), static_cast<uint32_t>(destination) << DESTINATION_SHIFT);
	write(lowRegister(input), low);
}

void IOApic::allowIsa(unsigned isa_irq) {
	LockGuard<IrqSpinlock> hold(lock);
	unsigned input = inputOf(isa_irq);
	write(lowRegister(input), read(lowRegister(input)) & ~MASKED);
}

void IOApic::forbidIsa(unsigned isa_irq) {
	LockGuard<IrqSpinlock> hold(lock);
	unsigned input = inputOf(isa_irq);
	write(lowRegister(input), read(lowRegister(input)) | MASKED);
}

void IOApic::setIsaDestination(unsigned isa_irq, uint8_t destination) {
	LockGuard<IrqSpinlock> hold(lock);
	write(highRegister(inputOf(isa_irq)), static_cast<uint32_t>(destination) << DESTINATION_SHIFT);
}
