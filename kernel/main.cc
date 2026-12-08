// DaMPBS kernel entry

#include "arch/x86/acpi.h"
#include "arch/x86/cpu.h"
#include "arch/x86/ioapic.h"
#include "arch/x86/lapic.h"
#include "arch/x86/pic.h"
#include "arch/x86/platform.h"
#include "drivers/keyboard.h"
#include "kernel/debug.h"
#include "kernel/interrupts.h"
#include "kernel/multiboot.h"
#include "kernel/runtime.h"
#include "kernel/vectors.h"

namespace {
	// Breakpoints (int3) are reported and execution continues
	class BreakpointHandler : public InterruptHandler {
	public:
		void handle(InterruptFrame& frame) override {
			kout << endl << "[breakpoint at " << reinterpret_cast<void*>(frame.rip) << " on APIC " << LApic::id()
			     << " - continuing]" << endl;
		}
	} breakpoint_handler;

	void printMemoryMap(const Multiboot::Info& info) {
		if (!info.has(Multiboot::Info::HAS_MEMORY_MAP)) {
			kout << "no memory map from boot loader" << endl;
			return;
		}
		uintptr_t entry = info.memory_map_address;
		uintptr_t end = entry + info.memory_map_length;
		uint64_t usable = 0;
		while (entry < end) {
			const auto* region = reinterpret_cast<const Multiboot::MemoryRegion*>(entry);
			if (region->type == Multiboot::MemoryRegion::AVAILABLE) {
				usable += region->length;
			}
			dout << "  memory " << hex << region->base << " - " << (region->base + region->length) << dec
			     << (region->type == Multiboot::MemoryRegion::AVAILABLE ? "  usable" : "  reserved") << endl;
			entry += region->size + sizeof(region->size);
		}
		kout << "memory: " << usable / (1024 * 1024) << " MiB usable" << endl;
	}

	void detectPlatform() {
		if (!Acpi::init()) {
			panic("no ACPI tables found");
		}
		if (!Platform::init()) {
			panic("no usable MADT (APIC table) / IOAPIC found");
		}
		kout << "ACPI revision " << Acpi::revision() << ", " << Platform::cpuCount() << " CPU(s), APIC IDs:";
		for (unsigned cpu = 0; cpu < Platform::cpuCount(); ++cpu) {
			kout << ' ' << Platform::apicId(cpu);
		}
		kout << endl;
		kout << "LAPIC at " << reinterpret_cast<void*>(Platform::localApicAddress()) << ", IOAPIC " << Platform::ioApicId()
		     << " at " << reinterpret_cast<void*>(Platform::ioApicAddress()) << endl;
		for (unsigned irq = 0; irq < 16; ++irq) {
			Platform::IsaIrq wiring = Platform::isaIrq(irq);
			if (wiring.gsi != irq || wiring.active_low || wiring.level_triggered) {
				dout << "  ISA IRQ " << irq << " -> GSI " << wiring.gsi << (wiring.active_low ? " active-low" : "")
				     << (wiring.level_triggered ? " level" : "") << endl;
			}
		}
	}
}  // namespace

// Called by boot/entry.asm on the bootstrap processor, already in 64-bit long mode
extern "C" [[noreturn]] void kernel_bsp_main(uint32_t multiboot_info_address) {
	Runtime::callGlobalConstructors();
	Debug::init();

	const auto& info = *reinterpret_cast<const Multiboot::Info*>(static_cast<uintptr_t>(multiboot_info_address));
	kout << "DaMPBS booting (64-bit long mode, loader: " << info.loaderName() << ')' << endl;
	printMemoryMap(info);

	Interrupts::init();
	Interrupts::assign(Vector::BREAKPOINT, breakpoint_handler);

	detectPlatform();
	Pic::disable();
	LApic::setBase(Platform::localApicAddress());
	LApic::initCurrentCore(0);
	IOApic::init();
	keyboard.init();

	CPU::enableInterrupts();
	kout << endl << "Interrupts on. Type something!" << endl;
	kout << "  F10: page fault (fatal)  F11: breakpoint  F12: handling CPU  Ctrl+Alt+Del: reboot" << endl << endl;

	for (;;) {
		CPU::idle();
	}
}
