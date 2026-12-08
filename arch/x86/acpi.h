#pragma once
// Locating ACPI tables (the firmware's description of the hardware)

#include <stdint.h>

namespace Acpi {
	// Common header of every "system description table"
	struct TableHeader {
		char signature[4];
		uint32_t length;      // including this header
		uint8_t revision;
		uint8_t checksum;
		char oem_id[6];
		char oem_table_id[8];
		uint32_t oem_revision;
		uint32_t creator_id;
		uint32_t creator_revision;
	} __attribute__((packed));

	// Find the root table; false if the firmware provides no (valid) ACPI
	bool init();

	// Table with the given 4-letter signature, nullptr if not present or corrupt
	const TableHeader* find(const char* signature);

	// Revision reported by the root pointer (0 = ACPI 1.0)
	unsigned revision();
}  // namespace Acpi
