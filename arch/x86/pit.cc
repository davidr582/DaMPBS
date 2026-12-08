#include "arch/x86/pit.h"
#include "arch/x86/cpu.h"
#include "arch/x86/io.h"

namespace {
	constexpr uint16_t CHANNEL2_DATA = 0x42;
	constexpr uint16_t MODE_COMMAND = 0x43;
	constexpr uint16_t CONTROL_PORT_B = 0x61;  // gate of channel 2, speaker, output status

	constexpr uint8_t GATE2 = 1 << 0;
	constexpr uint8_t SPEAKER = 1 << 1;
	constexpr uint8_t OUT2 = 1 << 5;

	// channel 2, access low+high byte, mode 0 (interrupt on terminal count), binary
	constexpr uint8_t CHANNEL2_ONESHOT = 0b10'11'000'0;

	// Count down `ticks` once; channel 2's output goes high when it reaches zero
	void waitTicks(uint16_t ticks) {
		uint8_t control = IO::in8(CONTROL_PORT_B);
		IO::out8(CONTROL_PORT_B, (control & ~SPEAKER) | GATE2);

		IO::out8(MODE_COMMAND, CHANNEL2_ONESHOT);
		IO::out8(CHANNEL2_DATA, ticks & 0xFF);
		IO::out8(CHANNEL2_DATA, ticks >> 8);   // counting starts now

		while (!(IO::in8(CONTROL_PORT_B) & OUT2)) {
			CPU::relax();
		}
	}
}  // namespace

void Pit::delayMicroseconds(uint32_t microseconds) {
	uint64_t ticks = static_cast<uint64_t>(microseconds) * FREQUENCY_HZ / 1000000;
	while (ticks > 0) {
		uint16_t chunk = ticks > 0xFFFF ? 0xFFFF : static_cast<uint16_t>(ticks);
		waitTicks(chunk < 2 ? 2 : chunk);
		ticks -= chunk;
	}
}
