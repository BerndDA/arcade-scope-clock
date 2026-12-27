/* The game's data (tools/pack.cpp): build-host/data.bin, made by the Makefile. Its first word tells the boot loader's
   friends which game this is (../common/boot/boot.h) */
	.section .wolf_data, "a"
	.balign 4096
	.global wolf_data
wolf_data:
	.incbin "data.bin"
