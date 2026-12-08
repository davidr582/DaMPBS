; DaMPBS boot code for the bootstrap processor (BSP)
;
; Flow: multiboot loader (32-bit protected mode, paging off)
;       -> clear .bss -> check CPU -> build identity page tables (first 4 GiB, 2 MiB pages)
;       -> enable PAE + long mode + paging -> load 64-bit GDT -> jump to kernel_bsp_main()

%include "boot/config.inc"

MB_HEADER_MAGIC equ 0x1BADB002
MB_HEADER_FLAGS equ (1 << 0) | (1 << 1)       ; page-aligned modules, provide memory info
MB_LOADER_MAGIC equ 0x2BADB002                ; value of eax when started by a multiboot loader

PAGE_PRESENT    equ 1 << 0
PAGE_WRITABLE   equ 1 << 1
PAGE_WRITETHRU  equ 1 << 3
PAGE_NOCACHE    equ 1 << 4
PAGE_HUGE       equ 1 << 7

CR0_PE          equ 1 << 0
CR0_PG          equ 1 << 31
CR4_PAE         equ 1 << 5
MSR_EFER        equ 0xC0000080
EFER_LME        equ 1 << 8

GDT_KERNEL_CODE equ 0x08
GDT_KERNEL_DATA equ 0x10

[global boot_entry]
[global boot_page_pml4]
[global boot_gdt_pointer]
[global cpu_stacks]
[global ap_entry32]
[global ap_boot_stack]
[extern kernel_bsp_main]
[extern kernel_ap_main]
[extern bss_begin]
[extern bss_end]

; ---------------------------------------------------------------------------
section .multiboot
align 4
	dd MB_HEADER_MAGIC
	dd MB_HEADER_FLAGS
	dd -(MB_HEADER_MAGIC + MB_HEADER_FLAGS)

; ---------------------------------------------------------------------------
section .boot.text
[bits 32]

boot_entry:
	cli
	cld
	cmp eax, MB_LOADER_MAGIC
	jne fail_no_multiboot
	mov ebp, ebx                    ; keep physical address of multiboot info

	; zero .bss (stacks and page tables live there)
	mov edi, bss_begin
	mov ecx, bss_end
	sub ecx, edi
	xor eax, eax
	rep stosb

	mov [boot_multiboot_info], ebp
	mov esp, cpu_stacks + STACK_SIZE

	call require_long_mode
	call build_page_tables
	mov ebx, long_mode_bsp
	jmp enter_long_mode

; Application processors arrive here from the real mode trampoline (boot/ap_trampoline.asm),
; already in 32-bit protected mode with flat segments. Page tables exist already.
ap_entry32:
	mov esp, [ap_boot_stack]        ; enter_long_mode needs a stack (the stacks lie below 4 GiB)
	mov ebx, long_mode_ap
	jmp enter_long_mode

; Halt with a message if the CPU cannot run 64-bit code
require_long_mode:
	mov eax, 0x80000000
	cpuid
	cmp eax, 0x80000001
	jb fail_no_long_mode
	mov eax, 0x80000001
	cpuid
	test edx, 1 << 29
	jz fail_no_long_mode
	ret

; Identity map 0 - 4 GiB with 2 MiB pages.
; The topmost GiB (APIC, IOAPIC and other MMIO) is mapped uncacheable.
build_page_tables:
	mov eax, boot_page_pdpt
	or eax, PAGE_PRESENT | PAGE_WRITABLE
	mov [boot_page_pml4], eax

	xor ecx, ecx
.next_pdpt_entry:
	mov eax, ecx
	shl eax, 12
	add eax, boot_page_dirs
	or eax, PAGE_PRESENT | PAGE_WRITABLE
	mov [boot_page_pdpt + ecx * 8], eax
	inc ecx
	cmp ecx, 4
	jne .next_pdpt_entry

	xor ecx, ecx
.next_pd_entry:
	mov eax, ecx
	shl eax, 21
	or eax, PAGE_PRESENT | PAGE_WRITABLE | PAGE_HUGE
	cmp ecx, 3 * 512
	jb .cacheable
	or eax, PAGE_NOCACHE | PAGE_WRITETHRU
.cacheable:
	mov [boot_page_dirs + ecx * 8], eax
	inc ecx
	cmp ecx, 4 * 512
	jne .next_pd_entry
	ret

; Switch the executing core to long mode and continue at the 64-bit code address in ebx
enter_long_mode:
	mov eax, cr4
	or eax, CR4_PAE
	mov cr4, eax

	mov eax, boot_page_pml4
	mov cr3, eax

	mov ecx, MSR_EFER
	rdmsr
	or eax, EFER_LME
	wrmsr

	mov eax, cr0
	or eax, CR0_PG | CR0_PE
	mov cr0, eax

	lgdt [boot_gdt_pointer]
	; far return = far jump to the address in ebx with the 64-bit code segment
	push dword GDT_KERNEL_CODE
	push ebx
	retf

fail_no_multiboot:
	mov esi, msg_no_multiboot
	jmp fail
fail_no_long_mode:
	mov esi, msg_no_long_mode
fail:
	; print zero-terminated string at esi in red onto the CGA screen, then stop
	mov edi, 0xB8000
.next_char:
	lodsb
	test al, al
	jz .stop
	mov ah, 0x4F
	stosw
	jmp .next_char
.stop:
	cli
	hlt
	jmp .stop

[bits 64]
load_data_segments:
	mov ax, GDT_KERNEL_DATA
	mov ds, ax
	mov es, ax
	mov ss, ax
	xor ax, ax
	mov fs, ax
	mov gs, ax
	ret

long_mode_bsp:
	mov rsp, cpu_stacks + STACK_SIZE
	call load_data_segments
	xor rbp, rbp
	mov edi, [boot_multiboot_info]   ; first argument (zero extended)
	call kernel_bsp_main
	jmp halt_forever

long_mode_ap:
	mov rsp, [ap_boot_stack]         ; prepared by the BSP before sending the startup IPI
	call load_data_segments
	xor rbp, rbp
	call kernel_ap_main

halt_forever:
	cli
	hlt
	jmp halt_forever

; ---------------------------------------------------------------------------
section .rodata
align 8
boot_gdt:
	dq 0                            ; null descriptor
	dq 0x00AF9A000000FFFF           ; 0x08: kernel code, 64-bit
	dq 0x00CF92000000FFFF           ; 0x10: kernel data
boot_gdt_end:

boot_gdt_pointer:
	dw boot_gdt_end - boot_gdt - 1
	dq boot_gdt

msg_no_multiboot: db "DaMPBS: not started by a multiboot loader", 0
msg_no_long_mode: db "DaMPBS: CPU does not support 64-bit long mode", 0

; ---------------------------------------------------------------------------
section .data
boot_multiboot_info: dd 0
align 8
ap_boot_stack: dq 0                 ; initial stack pointer for the next AP to start

section .bss
align 4096
boot_page_pml4: resb 4096
boot_page_pdpt: resb 4096
boot_page_dirs: resb 4 * 4096

align 16
cpu_stacks: resb CPU_MAX * STACK_SIZE
