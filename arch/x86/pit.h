#pragma once
// Programmable Interval Timer – used only as a precise busy-wait clock (channel 2)

#include <stdint.h>

namespace Pit {
	constexpr uint32_t FREQUENCY_HZ = 1193182;

	// Busy-wait for the given time (interrupts are not needed)
	void delayMicroseconds(uint32_t microseconds);
}  // namespace Pit
