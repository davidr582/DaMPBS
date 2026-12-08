// DaMPBS kernel entry points: kernel_bsp_main (bootstrap processor) and kernel_ap_main (all others)

#include "arch/x86/acpi.h"
#include "arch/x86/cpu.h"
#include "arch/x86/gdt.h"
#include "arch/x86/ioapic.h"
#include "arch/x86/lapic.h"
#include "arch/x86/pic.h"
#include "arch/x86/platform.h"
#include "apps/demo.h"
#include "apps/shell.h"
#include "drivers/keyboard.h"
#include "drivers/timer.h"
#include "kernel/guard.h"
#include "kernel/racetest.h"
#include "kernel/thread/scheduler.h"
#include "kernel/console.h"
#include "kernel/core.h"
#include "kernel/debug.h"
#include "kernel/interrupts.h"
#include "kernel/memory/frames.h"
#include "kernel/memory/paging.h"
#include "kernel/multiboot.h"
#include "kernel/runtime.h"
#include "kernel/smp.h"
#include "kernel/vectors.h"

extern unsigned ap_boot_index;  // kernel/smp.cc

namespace {
	// Breakpoints (int3) are reported and execution continues
	class BreakpointGate : public Gate {
	public:
		bool prologue(InterruptFrame& frame) override {
			dout() << "breakpoint at " << reinterpret_cast<void*>(frame.rip) << " on CPU " << Core::id() << endl;
			if (Guard::active()) {  // the core's window may only be used at epilogue level
				Core::out() << "int3 at" << endl << reinterpret_cast<void*>(frame.rip) << endl;
			}
			return false;
		}
	} breakpoint_gate;

	// Test IPI: every core reports in its own window
	class PingGate : public Gate {
	public:
		bool prologue(InterruptFrame&) override {
			++counts[Core::id()];
			return true;
		}

		void epilogue() override { Core::out() << "ping #" << counts[Core::id()] << endl; }

	private:
		unsigned counts[Config::CPU_MAX] = {};
	} ping_gate;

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
			dout() << "  memory " << hex << region->base << " - " << (region->base + region->length) << dec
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
		kout << "ACPI rev " << Acpi::revision() << ": " << Platform::cpuCount() << " CPU(s), LAPIC "
		     << reinterpret_cast<void*>(Platform::localApicAddress()) << ", IOAPIC "
		     << reinterpret_cast<void*>(Platform::ioApicAddress()) << endl;
		for (unsigned irq = 0; irq < 16; ++irq) {
			Platform::IsaIrq wiring = Platform::isaIrq(irq);
			if (wiring.gsi != irq || wiring.active_low || wiring.level_triggered) {
				dout() << "  ISA IRQ " << irq << " -> GSI " << wiring.gsi << (wiring.active_low ? " active-low" : "")
				     << (wiring.level_triggered ? " level" : "") << endl;
			}
		}
	}
}  // namespace

// Called by boot/entry.asm on the bootstrap processor, already in 64-bit long mode
extern "C" [[noreturn]] void kernel_bsp_main(uint32_t multiboot_info_address) {
	Runtime::callGlobalConstructors();
	Debug::init();
	Core::initCurrent(0, LApic::id());
	Gdt::init();
	Gdt::loadCurrentCore(0);

	const auto& info = *reinterpret_cast<const Multiboot::Info*>(static_cast<uintptr_t>(multiboot_info_address));
	kout << "DaMPBS booting (64-bit long mode, loader: " << info.loaderName() << ')' << endl;
	printMemoryMap(info);

	Interrupts::init();
	Frames::init(info);
	Paging::init();   // from here on: new/delete and thread stacks
	kout << "memory: " << Frames::freeCount() * Frames::SIZE / (1024 * 1024) << " MiB free for the kernel" << endl;

	Interrupts::assign(Vector::BREAKPOINT, breakpoint_gate);
	Interrupts::assign(Vector::PING, ping_gate);
	RaceTest::init();
	Scheduler::init();

	detectPlatform();          // reads the BIOS data area in page 0 ...
	Paging::protectNullPage(); // ... which is unmapped afterwards
	Pic::disable();
	LApic::setBase(Platform::localApicAddress());
	LApic::initCurrentCore(0);
	IOApic::init();
	timer.init();
	kout << "LAPIC timer: " << LApic::Timer::ticksPerMillisecond() << " ticks/ms" << endl;

	Console::createCoreWindows(Smp::usableCores());
	Core::out() << "BSP online" << endl << "APIC ID " << LApic::id() << endl;
	Core::markOnline();

	kout << "starting application processors..." << endl;
	unsigned online = Smp::startApplicationProcessors();

	keyboard.init();
	timer.startCurrentCore();
	CPU::enableInterrupts();
	{
		GuardedSection section;
		kout << online << " of " << Platform::cpuCount() << " CPU(s) running" << endl;
		kout << "F1: memory stress  F2: memory info  F3: stack overflow  F5/F6/F7: kill thread F/E/A" << endl;
		kout << "F8: race  F9: ping  F10: null pointer  F11: int3  F12: shell core  Ctrl+Alt+Del" << endl;
	}

	Demo::start();
	Shell::start();
	Scheduler::startCurrentCore();
}

// Called by boot/entry.asm on every application processor, already in 64-bit long mode
// on its own stack. The BSP waits until markOnline() before it starts the next core.
extern "C" [[noreturn]] void kernel_ap_main() {
	unsigned cpu = ap_boot_index;
	Core::initCurrent(cpu, LApic::id());
	Gdt::loadCurrentCore(cpu);
	Interrupts::initCurrentCore();
	LApic::initCurrentCore(cpu);

	Core::out() << "AP online" << endl << "APIC ID " << LApic::id() << endl;
	Core::markOnline();

	timer.startCurrentCore();
	Scheduler::startCurrentCore();
}
