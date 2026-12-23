/* The tracks, traced on the Mac (tools/tracks.c): build-host/tracks.bin */
	.section .kart_tracks, "a"
	.balign 4
	.global kart_tracks
kart_tracks:
	.incbin "tracks.bin"
