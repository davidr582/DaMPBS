#include "arch/x86/platform.h"
#include "arch/x86/acpi.h"
#include "kernel/debug.h"

namespace {
	struct Madt {
		Acpi::TableHeader header;
		uint32_t local_apic_address;
		uint32_t flags;
		// followed by variable-sized entries
	} __attribute__((packed));

	struct EntryHeader {
		uint8_t type;
		uint8_t length;
	} __attribute__((packed));

	enum EntryType : uint8_t {
		LOCAL_APIC = 0,
		IO_APIC = 1,
		INTERRUPT_SOURCE_OVERRIDE = 2,
		LOCAL_APIC_ADDRESS_OVERRIDE = 5,
	};

	struct LocalApicEntry {
		EntryHeader header;
		uint8_t acpi_processor_id;
		uint8_t apic_id;
		uint32_t flags;
	} __attribute__((packed));

	struct IoApicEntry {
		EntryHeader header;
		uint8_t io_apic_id;
		uint8_t reserved;
		uint32_t address;
		uint32_t gsi_base;
	} __attribute__((packed));

	struct SourceOverrideEntry {
		EntryHeader header;
		uint8_t bus;          // always 0 = ISA
		uint8_t source_irq;
		uint32_t gsi;
		uint16_t flags;
	} __attribute__((packed));

	struct AddressOverrideEntry {
		EntryHeader header;
		uint16_t reserved;
		uint64_t address;
	} __attribute__((packed));

	constexpr uint32_t PROCESSOR_ENABLED = 1 << 0;
	constexpr uint32_t PROCESSOR_ONLINE_CAPABLE = 1 << 1;

	// MPS INTI flags (polarity bits 0-1, trigger mode bits 2-3)
	constexpr uint16_t POLARITY_MASK = 0x3, POLARITY_ACTIVE_LOW = 0x3;
	constexpr uint16_t TRIGGER_MASK = 0xC, TRIGGER_LEVEL = 0xC;

	unsigned cpu_count = 0;
	uint8_t apic_ids[Config::CPU_MAX];
	uintptr_t local_apic_address = 0xFEE00000;
	uintptr_t io_apic_address = 0;
	uint8_t io_apic_id = 0;
	uint32_t io_apic_gsi_base = 0;
	Platform::IsaIrq isa_irqs[16];

	uint8_t bootstrapApicId() {
		uint32_t eax, ebx, ecx, edx;
		asm volatile("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(1));
		return static_cast<uint8_t>(ebx >> 24);
	}

	void addCpu(uint8_t apic_id) {
		if (cpu_count == Config::CPU_MAX) {
			dout() << "platform: ignoring CPU with APIC ID " << dec << static_cast<unsigned>(apic_id) << " (CPU_MAX reached)" << endl;
			return;
		}
		apic_ids[cpu_count++] = apic_id;
	}
}  // namespace

bool Platform::init() {
	// ISA default: interrupt n arrives at IOAPIC input n, active high, edge triggered
	for (unsigned irq = 0; irq < 16; ++irq) {
		isa_irqs[irq] = IsaIrq{irq, false, false};
	}

	const auto* madt = reinterpret_cast<const Madt*>(Acpi::find("APIC"));
	if (madt == nullptr) {
		return false;
	}
	local_apic_address = madt->local_apic_address;

	// We are running on the bootstrap processor: make it CPU 0
	uint8_t bsp = bootstrapApicId();
	addCpu(bsp);

	auto* entry = reinterpret_cast<const uint8_t*>(madt + 1);
	auto* end = reinterpret_cast<const uint8_t*>(madt) + madt->header.length;
	bool found_io_apic = false;

	while (entry + sizeof(EntryHeader) <= end) {
		const auto* header = reinterpret_cast<const EntryHeader*>(entry);
		if (header->length < sizeof(EntryHeader)) {
			break;  // corrupt table
		}
		switch (header->type) {
			case LOCAL_APIC: {
				const auto* cpu = reinterpret_cast<const LocalApicEntry*>(entry);
				if ((cpu->flags & (PROCESSOR_ENABLED | PROCESSOR_ONLINE_CAPABLE)) != 0 && cpu->apic_id != bsp) {
					addCpu(cpu->apic_id);
				}
				break;
			}
			case IO_APIC: {
				const auto* io_apic = reinterpret_cast<const IoApicEntry*>(entry);
				if (!found_io_apic) {  // we only drive the first IOAPIC (the one with the ISA interrupts)
					io_apic_address = io_apic->address;
					io_apic_id = io_apic->io_apic_id;
					io_apic_gsi_base = io_apic->gsi_base;
					found_io_apic = true;
				}
				break;
			}
			case INTERRUPT_SOURCE_OVERRIDE: {
				const auto* source = reinterpret_cast<const SourceOverrideEntry*>(entry);
				if (source->bus == 0 && source->source_irq < 16) {
					IsaIrq& irq = isa_irqs[source->source_irq];
					irq.gsi = source->gsi;
					// "conforms to bus" (0) means the ISA default: active high, edge
					irq.active_low = (source->flags & POLARITY_MASK) == POLARITY_ACTIVE_LOW;
					irq.level_triggered = (source->flags & TRIGGER_MASK) == TRIGGER_LEVEL;
				}
				break;
			}
			case LOCAL_APIC_ADDRESS_OVERRIDE: {
				const auto* moved = reinterpret_cast<const AddressOverrideEntry*>(entry);
				local_apic_address = static_cast<uintptr_t>(moved->address);
				break;
			}
			default:
				break;
		}
		entry += header->length;
	}
	return found_io_apic;
}

unsigned Platform::cpuCount() { return cpu_count; }

uint8_t Platform::apicId(unsigned cpu) {
	kassert(cpu < cpu_count);
	return apic_ids[cpu];
}

unsigned Platform::cpuIndex(uint8_t apic_id) {
	for (unsigned cpu = 0; cpu < cpu_count; ++cpu) {
		if (apic_ids[cpu] == apic_id) {
			return cpu;
		}
	}
	return Config::CPU_MAX;
}

uintptr_t Platform::localApicAddress() { return local_apic_address; }
uintptr_t Platform::ioApicAddress() { return io_apic_address; }
uint8_t Platform::ioApicId() { return io_apic_id; }
uint32_t Platform::ioApicGsiBase() { return io_apic_gsi_base; }

Platform::IsaIrq Platform::isaIrq(unsigned irq) {
	kassert(irq < 16);
	return isa_irqs[irq];
}
