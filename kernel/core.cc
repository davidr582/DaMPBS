#include "kernel/core.h"
#include "arch/x86/msr.h"
#include "kernel/debug.h"

namespace {
	CoreLocal locals[Config::CPU_MAX];
	unsigned online_count = 0;
}  // namespace

void Core::initCurrent(unsigned index, uint8_t apic_id) {
	kassert(index < Config::CPU_MAX);
	CoreLocal& block = locals[index];
	block.self = &block;
	block.index = index;
	block.apic_id = apic_id;
	Msr::write(Msr::GS_BASE, reinterpret_cast<uintptr_t>(&block));
}

CoreLocal& Core::local(unsigned index) {
	kassert(index < Config::CPU_MAX);
	return locals[index];
}

unsigned Core::online() { return __atomic_load_n(&online_count, __ATOMIC_ACQUIRE); }

void Core::markOnline() { __atomic_fetch_add(&online_count, 1, __ATOMIC_RELEASE); }
