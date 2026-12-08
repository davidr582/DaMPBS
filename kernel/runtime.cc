// Support code the C++ compiler expects from a (here: non-existing) runtime library

#include "kernel/runtime.h"
#include "kernel/debug.h"

#include <stddef.h>

extern "C" {
	using Constructor = void (*)();
	extern Constructor init_array_begin[];  // provided by linker.ld
	extern Constructor init_array_end[];

	// Called if a pure virtual method is invoked (e.g. from a base class constructor)
	void __cxa_pure_virtual() { panic("pure virtual function called"); }

	// Registers destructors of global objects. The kernel never exits, so they never run.
	int atexit(void (*)()) { return 0; }
}

void Runtime::callGlobalConstructors() {
	for (Constructor* ctor = init_array_begin; ctor != init_array_end; ++ctor) {
		(*ctor)();
	}
}
