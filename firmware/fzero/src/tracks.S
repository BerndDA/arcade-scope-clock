/* The courses, traced on the Mac (tools/tracks.c): build-host/tracks.bin */
	.section .fz_tracks, "a"
	.balign 4
	.global fz_tracks
fz_tracks:
	.incbin "tracks.bin"
