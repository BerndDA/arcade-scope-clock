/* The loader, in the flash's last 64 KB: what image.py fills in, then its start */
ENTRY(loader)
SECTIONS
{
	. = 0x101F0000;
	.text : { KEEP(*(.where)) KEEP(*(.entry)) *(.text*) *(.rodata*) . = ALIGN(256); }
	.none : { *(.data*) *(.bss*) *(COMMON) }
	ASSERT(SIZEOF(.none) == 0, "the loader has no variables")
	ASSERT(SIZEOF(.text) <= 4096, "one sector")
	/DISCARD/ : { *(.ARM*) *(.comment) *(.note*) }
}
