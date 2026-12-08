; Shared constants for assembly code – keep in sync with kernel/config.h
CPU_MAX    equ 16          ; maximum number of supported cores
STACK_SIZE equ 16 * 1024   ; kernel boot stack per core

; Physical address the AP startup code is copied to (page aligned, below 1 MiB, unused memory)
AP_TRAMPOLINE_ADDRESS equ 0x7000
