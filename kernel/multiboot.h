#pragma once
// Information passed by a Multiboot (v1) compliant boot loader

#include <stdint.h>

namespace Multiboot {
	struct Info {
		enum Flag : uint32_t {
			HAS_MEMORY = 1 << 0,
			HAS_BOOT_DEVICE = 1 << 1,
			HAS_CMDLINE = 1 << 2,
			HAS_MODULES = 1 << 3,
			HAS_MEMORY_MAP = 1 << 6,
			HAS_LOADER_NAME = 1 << 9,
		};

		uint32_t flags;
		uint32_t mem_lower_kib;   // memory below 1 MiB
		uint32_t mem_upper_kib;   // memory above 1 MiB (up to the first hole)
		uint32_t boot_device;
		uint32_t cmdline;
		uint32_t module_count;
		uint32_t module_address;
		uint32_t symbols[4];
		uint32_t memory_map_length;
		uint32_t memory_map_address;
		uint32_t drives_length;
		uint32_t drives_address;
		uint32_t config_table;
		uint32_t loader_name;

		bool has(Flag flag) const { return (flags & flag) != 0; }

		const char* commandLine() const {
			return has(HAS_CMDLINE) ? reinterpret_cast<const char*>(static_cast<uintptr_t>(cmdline)) : "";
		}
		const char* loaderName() const {
			return has(HAS_LOADER_NAME) ? reinterpret_cast<const char*>(static_cast<uintptr_t>(loader_name))
			                            : "unknown";
		}
	} __attribute__((packed));

	struct MemoryRegion {
		enum Type : uint32_t { AVAILABLE = 1, RESERVED = 2, ACPI_RECLAIMABLE = 3, ACPI_NVS = 4, BAD = 5 };

		uint32_t size;   // size of this entry without this field
		uint64_t base;
		uint64_t length;
		uint32_t type;
	} __attribute__((packed));
}  // namespace Multiboot
