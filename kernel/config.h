#pragma once
// Global kernel configuration – keep in sync with boot/config.inc

#include <stddef.h>
#include <stdint.h>

namespace Config {
	constexpr unsigned CPU_MAX = 16;
	constexpr size_t STACK_SIZE = 16 * 1024;
	constexpr uintptr_t AP_TRAMPOLINE_ADDRESS = 0x7000;
}  // namespace Config
