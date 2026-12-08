#include "kernel/smp.h"
#include "arch/x86/lapic.h"
#include "arch/x86/pit.h"
#include "arch/x86/platform.h"
#include "kernel/config.h"
#include "kernel/core.h"
#include "kernel/debug.h"
#include "kernel/guard.h"
#include "lib/string.h"

extern "C" {
	// boot/ap_trampoline.asm
	extern const char ap_trampoline_begin[];
	extern const char ap_trampoline_end[];
	// boot/entry.asm
	extern uint8_t cpu_stacks[];
	extern uint64_t ap_boot_stack;
}

// Index of the core currently being started, read by kernel_ap_main()
unsigned ap_boot_index;

namespace {
	// Timing from the Intel MultiProcessor Specification (B.4) / SDM
	constexpr uint32_t INIT_DELAY_US = 10000;
	constexpr uint32_t STARTUP_DELAY_US = 200;
	constexpr uint32_t ONLINE_TIMEOUT_US = 100000;
	constexpr uint32_t POLL_INTERVAL_US = 100;

	bool waitForOnline(unsigned expected, uint32_t timeout_us) {
		for (uint32_t waited = 0; waited < timeout_us; waited += POLL_INTERVAL_US) {
			if (Core::online() >= expected) {
				return true;
			}
			Pit::delayMicroseconds(POLL_INTERVAL_US);
		}
		return Core::online() >= expected;
	}

	bool startCore(unsigned cpu) {
		uint8_t apic_id = Platform::apicId(cpu);
		unsigned expected = Core::online() + 1;

		// The AP takes its stack and index from these variables (one AP at a time)
		ap_boot_index = cpu;
		ap_boot_stack = reinterpret_cast<uintptr_t>(cpu_stacks + (cpu + 1) * Config::STACK_SIZE);
		__atomic_thread_fence(__ATOMIC_SEQ_CST);

		constexpr auto page = static_cast<uint8_t>(Config::AP_TRAMPOLINE_ADDRESS >> 12);
		LApic::sendInit(apic_id);
		Pit::delayMicroseconds(INIT_DELAY_US);
		LApic::sendStartup(apic_id, page);
		Pit::delayMicroseconds(STARTUP_DELAY_US);
		if (Core::online() < expected) {
			// a second STARTUP IPI is recommended in case the first one got lost
			LApic::sendStartup(apic_id, page);
		}
		return waitForOnline(expected, ONLINE_TIMEOUT_US);
	}
}  // namespace

unsigned Smp::usableCores() {
	unsigned count = Platform::cpuCount();
	return count < CPU_LIMIT ? count : CPU_LIMIT;
}

unsigned Smp::startApplicationProcessors() {
	static_assert(Config::AP_TRAMPOLINE_ADDRESS % 4096 == 0 && Config::AP_TRAMPOLINE_ADDRESS < 0x100000);
	size_t size = ap_trampoline_end - ap_trampoline_begin;
	kassert(size <= 4096);
	memcpy(reinterpret_cast<void*>(Config::AP_TRAMPOLINE_ADDRESS), ap_trampoline_begin, size);

	for (unsigned cpu = 1; cpu < usableCores(); ++cpu) {
		bool started = startCore(cpu);
		GuardedSection section;  // other cores run now: kout is shared
		kout << "  CPU " << cpu << " (APIC " << Platform::apicId(cpu) << ") "
		     << (started ? "online" : "did not respond") << endl;
	}
	GuardedSection section;
	if (Platform::cpuCount() > CPU_LIMIT) {
		kout << "  " << (Platform::cpuCount() - CPU_LIMIT) << " more CPU(s) ignored (limit " << CPU_LIMIT << ')' << endl;
	}
	return Core::online();
}
