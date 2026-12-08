; Startup code for the application processors (APs)
;
; After INIT + STARTUP IPI an AP begins in 16-bit real mode at address (SIPI vector * 4 KiB).
; The kernel lies above 1 MiB, out of reach, so the BSP first copies this block
; to AP_TRAMPOLINE_ADDRESS (below 1 MiB). It is never executed where it is linked.
;
; The code therefore must not use its link-time addresses: every address is computed
; relative to the block start (AT(label)).
;
; Flow: real mode -> load own GDT with flat 32-bit segments -> protected mode
;       -> jump to ap_entry32 in boot/entry.asm (which continues into long mode)

%include "boot/config.inc"

[global ap_trampoline_begin]
[global ap_trampoline_end]
[extern ap_entry32]

%define AT(label) (AP_TRAMPOLINE_ADDRESS + ((label) - ap_trampoline_begin))

TRAMPOLINE_CODE equ 0x08
TRAMPOLINE_DATA equ 0x10

section .rodata
align 16

[bits 16]
ap_trampoline_begin:
	cli
	cld
	xor ax, ax
	mov ds, ax
	lgdt [AT(trampoline_gdt_pointer)]

	mov eax, cr0
	or eax, 1                       ; protection enable
	mov cr0, eax
	jmp dword TRAMPOLINE_CODE:AT(protected_mode)

[bits 32]
protected_mode:
	mov ax, TRAMPOLINE_DATA
	mov ds, ax
	mov es, ax
	mov ss, ax
	mov fs, ax
	mov gs, ax
	mov eax, ap_entry32             ; absolute address in the kernel
	jmp eax

align 8
trampoline_gdt:
	dq 0                            ; null descriptor
	dq 0x00CF9A000000FFFF           ; 0x08: code, 32-bit, flat 4 GiB
	dq 0x00CF92000000FFFF           ; 0x10: data, flat 4 GiB
trampoline_gdt_end:

trampoline_gdt_pointer:
	dw trampoline_gdt_end - trampoline_gdt - 1
	dd AT(trampoline_gdt)

ap_trampoline_end:
