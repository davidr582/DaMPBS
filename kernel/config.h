#pragma once
// Global kernel configuration – keep in sync with boot/config.inc

#include <stddef.h>

namespace Config {
	constexpr unsigned CPU_MAX = 16;
	constexpr size_t STACK_SIZE = 16 * 1024;
}  // namespace Config
