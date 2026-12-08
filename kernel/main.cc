// DaMPBS kernel entry

#include "arch/x86/cpu.h"
#include "kernel/debug.h"
#include "kernel/multiboot.h"
#include "kernel/runtime.h"

namespace {
	void printMemoryMap(const Multiboot::Info& info) {
		if (!info.has(Multiboot::Info::HAS_MEMORY_MAP)) {
			kout << "no memory map from boot loader" << endl;
			return;
		}
		kout << "memory map:" << endl;
		uintptr_t entry = info.memory_map_address;
		uintptr_t end = entry + info.memory_map_length;
		while (entry < end) {
			const auto* region = reinterpret_cast<const Multiboot::MemoryRegion*>(entry);
			kout << "  " << hex << region->base << " - " << (region->base + region->length) << dec
			     << (region->type == Multiboot::MemoryRegion::AVAILABLE ? "  usable" : "  reserved") << endl;
			entry += region->size + sizeof(region->size);
		}
	}
}  // namespace

// Called by boot/entry.asm on the bootstrap processor, already in 64-bit long mode
extern "C" [[noreturn]] void kernel_bsp_main(uint32_t multiboot_info_address) {
	Runtime::callGlobalConstructors();
	Debug::init();

	const auto& info = *reinterpret_cast<const Multiboot::Info*>(static_cast<uintptr_t>(multiboot_info_address));

	kout << "DaMPBS booting (64-bit long mode)" << endl;
	kout << "boot loader: " << info.loaderName() << endl;
	if (info.has(Multiboot::Info::HAS_MEMORY)) {
		kout << "memory: " << info.mem_lower_kib << " KiB low, " << info.mem_upper_kib / 1024 << " MiB high" << endl;
	}
	printMemoryMap(info);

	kout << endl << "nothing more to do yet - halting." << endl;
	CPU::die();
}
