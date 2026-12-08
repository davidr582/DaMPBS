#pragma once
// Stack layout created by arch/x86/interrupt_entry.asm when an interrupt occurs

#include <stdint.h>

struct InterruptFrame {
	// saved by interrupt_common (reverse push order)
	uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
	uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
	// pushed by the stub
	uint64_t vector;
	uint64_t error_code;
	// pushed by the CPU
	uint64_t rip;
	uint64_t cs;
	uint64_t rflags;
	uint64_t rsp;
	uint64_t ss;
};
static_assert(sizeof(InterruptFrame) == 22 * 8, "must match interrupt_entry.asm");
