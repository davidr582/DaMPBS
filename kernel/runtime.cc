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
}

void Runtime::callGlobalConstructors() {
	for (Constructor* ctor = init_array_begin; ctor != init_array_end; ++ctor) {
		(*ctor)();
	}
}

// There is no heap yet: virtual destructors still need operator delete to exist
void operator delete(void*) noexcept { panic("operator delete without heap"); }
void operator delete(void*, size_t) noexcept { panic("operator delete without heap"); }
