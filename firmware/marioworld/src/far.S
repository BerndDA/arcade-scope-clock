/* The backgrounds, followed on the Mac (tools/far.c): build-host/far.bin */
	.section .smw_far, "a"
	.balign 4
	.global smw_far_there
smw_far_there:
	.incbin "far.bin"
