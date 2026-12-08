#pragma once

namespace Runtime {
	// Construct all global objects (must run once, before any of them is used)
	void callGlobalConstructors();
}  // namespace Runtime
