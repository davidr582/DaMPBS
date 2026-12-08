#pragma once
// 8042 PS/2 controller (keyboard part)

#include <stdint.h>

namespace Ps2 {
	// Enable the keyboard port and its interrupt, drop stale data
	void init();

	// Fetch the next byte coming from the keyboard; false if none is waiting.
	// Bytes from the auxiliary (mouse) port are dropped.
	bool readKeyboard(uint8_t& byte);

	// Reset the machine through the controller's reset line
	[[noreturn]] void reboot();
}  // namespace Ps2
