/* The game (the owner's, build/snes) and the sound side's boot ROM: made by the Makefile, in build-host */
	.section .fz_rom, "a"
	.balign 4096
	.global fz_rom, fz_ipl
fz_rom:
	.incbin "fzero.sfc"
	.word 0
fz_ipl:
	.incbin "ipl.bin"
