#pragma once
// Legacy 8259A interrupt controllers – only needed to switch them off (we use the APICs)

namespace Pic {
	// Move the PIC vectors away from the exception range and mask every line
	void disable();
}  // namespace Pic
