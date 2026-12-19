/* The test clip for @digi (digi_play.c): digi/clip.raw, made by tools/make_clip.py.
 * DIGI_CLIP is its path (CMakeLists.txt). */
	.section .rodata.digi_clip, "a"
	.balign 4
	.global digi_clip
digi_clip:
	.incbin DIGI_CLIP
	.global digi_clip_end
digi_clip_end:
