/* The game (the owner's, build/snes) and the sound side's boot ROM: copied to build-host by the Makefile */
	.section .rodata.rom, "a"
	.balign 4096
	.global kart_rom, kart_ipl
kart_rom:
	.incbin "kart.sfc"
	.word 0
kart_ipl:
	.incbin "ipl.bin"
