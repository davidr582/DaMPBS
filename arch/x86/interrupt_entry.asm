; Low-level entry points for all 256 interrupt vectors
;
; Every stub brings the stack into the same layout (see InterruptFrame in arch/x86/interrupt_frame.h):
; it pushes a dummy error code if the CPU did not push one, then the vector number,
; and continues in interrupt_common, which saves all general purpose registers and
; calls interrupt_dispatch(InterruptFrame*).
;
; Stack alignment: the CPU aligns rsp to 16 bytes before pushing its 5 qwords;
; with error code, vector and 15 registers we have 22 qwords = 176 bytes,
; so rsp is 16-byte aligned again at the call (as required by the System V ABI).

[bits 64]
[extern interrupt_dispatch]
[global interrupt_stub_table]

section .text

%macro INTERRUPT_STUB 1
align 16
interrupt_stub_%1:
%if !(%1 == 8 || (%1 >= 10 && %1 <= 14) || %1 == 17 || %1 == 21 || %1 == 29 || %1 == 30)
	push 0                          ; no error code from the CPU for this vector
%endif
	push %1
	jmp interrupt_common
%endmacro

%assign vector 0
%rep 256
	INTERRUPT_STUB vector
%assign vector vector + 1
%endrep

interrupt_common:
	push rax
	push rbx
	push rcx
	push rdx
	push rsi
	push rdi
	push rbp
	push r8
	push r9
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15

	cld
	mov rdi, rsp
	call interrupt_dispatch

	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	pop r9
	pop r8
	pop rbp
	pop rdi
	pop rsi
	pop rdx
	pop rcx
	pop rbx
	pop rax
	add rsp, 16                     ; drop vector and error code
	iretq

section .rodata
align 8
interrupt_stub_table:
%assign vector 0
%rep 256
	dq interrupt_stub_%[vector]
%assign vector vector + 1
%endrep
