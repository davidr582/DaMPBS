#include "arch/x86/acpi.h"
#include "lib/string.h"

#include <stddef.h>

namespace {
	struct RootPointer {
		char signature[8];   // "RSD PTR "
		uint8_t checksum;    // over the first 20 bytes
		char oem_id[6];
		uint8_t revision;
		uint32_t rsdt_address;
		// ACPI 2.0+
		uint32_t length;
		uint64_t xsdt_address;
		uint8_t extended_checksum;
		uint8_t reserved[3];
	} __attribute__((packed));

	const RootPointer* root_pointer = nullptr;
	const Acpi::TableHeader* root_table = nullptr;  // RSDT (32-bit entries) or XSDT (64-bit entries)
	bool root_is_extended = false;

	bool checksumValid(const void* data, size_t length) {
		const auto* bytes = static_cast<const uint8_t*>(data);
		uint8_t sum = 0;
		for (size_t i = 0; i < length; ++i) {
			sum = static_cast<uint8_t>(sum + bytes[i]);
		}
		return sum == 0;
	}

	// The root pointer lies on a 16-byte boundary in the given physical range
	const RootPointer* searchRootPointer(uintptr_t begin, uintptr_t end) {
		for (uintptr_t address = begin; address + sizeof(RootPointer) <= end; address += 16) {
			const auto* candidate = reinterpret_cast<const RootPointer*>(address);
			if (memcmp(candidate->signature, "RSD PTR ", 8) == 0 && checksumValid(candidate, 20)) {
				return candidate;
			}
		}
		return nullptr;
	}

	template <typename T>
	const T* physical(uint64_t address) {
		return reinterpret_cast<const T*>(static_cast<uintptr_t>(address));
	}

	bool tableValid(const Acpi::TableHeader* table) {
		return table != nullptr && checksumValid(table, table->length);
	}
}  // namespace

bool Acpi::init() {
	// 1. first KiB of the Extended BIOS Data Area (its segment is stored at 0x40E)
	uintptr_t ebda = static_cast<uintptr_t>(*reinterpret_cast<const volatile uint16_t*>(0x40E)) << 4;
	if (ebda != 0) {
		root_pointer = searchRootPointer(ebda, ebda + 1024);
	}
	// 2. BIOS read-only area
	if (root_pointer == nullptr) {
		root_pointer = searchRootPointer(0xE0000, 0x100000);
	}
	if (root_pointer == nullptr) {
		return false;
	}

	if (root_pointer->revision >= 2 && root_pointer->xsdt_address != 0) {
		root_table = physical<TableHeader>(root_pointer->xsdt_address);
		root_is_extended = true;
	} else {
		root_table = physical<TableHeader>(root_pointer->rsdt_address);
		root_is_extended = false;
	}
	if (!tableValid(root_table)) {
		root_table = nullptr;
		return false;
	}
	return true;
}

unsigned Acpi::revision() { return root_pointer != nullptr ? root_pointer->revision : 0; }

const Acpi::TableHeader* Acpi::find(const char* signature) {
	if (root_table == nullptr) {
		return nullptr;
	}
	const auto* entries = reinterpret_cast<const uint8_t*>(root_table + 1);
	size_t entry_size = root_is_extended ? 8 : 4;
	size_t count = (root_table->length - sizeof(TableHeader)) / entry_size;

	for (size_t i = 0; i < count; ++i) {
		uint64_t address;
		if (root_is_extended) {
			memcpy(&address, entries + i * 8, 8);   // entries are not 8-byte aligned
		} else {
			uint32_t address32;
			memcpy(&address32, entries + i * 4, 4);
			address = address32;
		}
		const auto* table = physical<TableHeader>(address);
		if (memcmp(table->signature, signature, 4) == 0 && tableValid(table)) {
			return table;
		}
	}
	return nullptr;
}
