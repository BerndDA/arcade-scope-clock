/* The game (the owner's, build/snes) and the sound side's boot ROM: made by the Makefile, in build-host */
	.section .smw_rom, "a"
	.balign 4096
	.global smw_rom, smw_ipl
smw_rom:
	.incbin "smw.sfc"
	.word 0
smw_ipl:
	.incbin "ipl.bin"
