; Switching between thread stacks
;
; A suspended thread is fully described by its stack pointer: on top of its stack lie
; the callee-saved registers (System V ABI: rbx, rbp, r12-r15) and the return address
; into the code that called context_switch. All other registers are saved by the
; compiler around the call anyway.

[bits 64]
[global context_switch]
[global context_launch]
[global thread_kickoff]
[extern thread_entry]

section .text

; void context_switch(uint64_t* save_rsp, uint64_t next_rsp)
context_switch:
	push rbx
	push rbp
	push r12
	push r13
	push r14
	push r15
	mov [rdi], rsp
	mov rsp, rsi
	; fall through

; void context_launch(uint64_t next_rsp) – for the first thread of a core: nothing to save
restore_and_return:
	pop r15
	pop r14
	pop r13
	pop r12
	pop rbp
	pop rbx
	ret

context_launch:
	mov rsp, rdi
	jmp restore_and_return

; First "return address" of every new thread (see Thread::prepareStack):
; r12 holds the Thread*, the stack is 16-byte aligned here
thread_kickoff:
	mov rdi, r12
	xor rbp, rbp                    ; end of the frame pointer chain for debuggers
	call thread_entry
	ud2                             ; thread_entry never returns
