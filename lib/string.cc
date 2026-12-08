#include "lib/string.h"

#include <stdint.h>

// Keep GCC from turning these loops back into calls to themselves
#pragma GCC optimize("no-tree-loop-distribute-patterns")

extern "C" void* memset(void* dest, int value, size_t count) {
	auto* d = static_cast<uint8_t*>(dest);
	for (size_t i = 0; i < count; ++i) {
		d[i] = static_cast<uint8_t>(value);
	}
	return dest;
}

extern "C" void* memcpy(void* __restrict__ dest, const void* __restrict__ src, size_t count) {
	auto* d = static_cast<uint8_t*>(dest);
	const auto* s = static_cast<const uint8_t*>(src);
	for (size_t i = 0; i < count; ++i) {
		d[i] = s[i];
	}
	return dest;
}

extern "C" void* memmove(void* dest, const void* src, size_t count) {
	auto* d = static_cast<uint8_t*>(dest);
	const auto* s = static_cast<const uint8_t*>(src);
	if (d < s) {
		for (size_t i = 0; i < count; ++i) {
			d[i] = s[i];
		}
	} else {
		for (size_t i = count; i > 0; --i) {
			d[i - 1] = s[i - 1];
		}
	}
	return dest;
}

extern "C" int memcmp(const void* a, const void* b, size_t count) {
	const auto* x = static_cast<const uint8_t*>(a);
	const auto* y = static_cast<const uint8_t*>(b);
	for (size_t i = 0; i < count; ++i) {
		if (x[i] != y[i]) {
			return x[i] < y[i] ? -1 : 1;
		}
	}
	return 0;
}

extern "C" size_t strlen(const char* str) {
	size_t length = 0;
	while (str[length] != '\0') {
		++length;
	}
	return length;
}

extern "C" int strncmp(const char* a, const char* b, size_t count) {
	for (size_t i = 0; i < count; ++i) {
		auto x = static_cast<unsigned char>(a[i]);
		auto y = static_cast<unsigned char>(b[i]);
		if (x != y || x == '\0') {
			return x - y;
		}
	}
	return 0;
}

extern "C" int strcmp(const char* a, const char* b) { return strncmp(a, b, SIZE_MAX); }
