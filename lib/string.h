#pragma once
// Minimal C string/memory functions (the compiler may emit calls to mem* on its own)

#include <stddef.h>

extern "C" {
	void* memset(void* dest, int value, size_t count);
	void* memcpy(void* __restrict__ dest, const void* __restrict__ src, size_t count);
	void* memmove(void* dest, const void* src, size_t count);
	int memcmp(const void* a, const void* b, size_t count);
	size_t strlen(const char* str);
	int strcmp(const char* a, const char* b);
	int strncmp(const char* a, const char* b, size_t count);
}
