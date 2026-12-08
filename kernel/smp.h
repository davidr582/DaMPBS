#pragma once
// Starting the application processors (all cores except the bootstrap processor)

namespace Smp {
	// Highest number of cores we drive (limit of the flat logical APIC destination model)
	constexpr unsigned CPU_LIMIT = 8;

	// Number of cores that will be used: min(cores found, CPU_LIMIT)
	unsigned usableCores();

	// Wake all other cores one after another; each runs kernel_ap_main().
	// Returns the number of cores online afterwards (including the BSP).
	unsigned startApplicationProcessors();
}  // namespace Smp
