/* DaMPBS linker script: kernel is identity mapped and loaded at 1 MiB */
ENTRY(boot_entry)

SECTIONS
{
	. = 1M;
	kernel_begin = .;

	.text : ALIGN(4K)
	{
		KEEP(*(.multiboot))   /* must lie within the first 8 KiB of the image */
		*(.boot.text)
		*(.text .text.*)
	}

	.rodata : ALIGN(4K)
	{
		*(.rodata .rodata.*)
	}

	.init_array : ALIGN(8)
	{
		init_array_begin = .;
		KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
		KEEP(*(.init_array .ctors))
		init_array_end = .;
	}

	.data : ALIGN(4K)
	{
		*(.data .data.*)
	}

	.bss : ALIGN(4K)
	{
		bss_begin = .;
		*(.bss .bss.*)
		*(COMMON)
		bss_end = .;
	}

	kernel_end = .;

	/DISCARD/ : { *(.note*) *(.comment) *(.eh_frame*) }
}
