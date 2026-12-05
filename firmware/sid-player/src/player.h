/*
 * Player thread: owns the C64 emulation and the SID bus. Loading a file
 * happens in the caller's thread (it owns the file system): the tune goes
 * straight from the file into the emulated C64's RAM, with no copy kept, so
 * changing the subtune means loading the file again. The player thread then
 * runs init and calls play at the tune's rate.
 */
#pragma once

int player_init(void);

/*
 * Read a .sid file and start song (1-based; 0 = the tune's start song).
 * On success *songs and *song (may be NULL) say how many there are and which
 * one plays. Returns 0 or a negative error.
 */
int player_load(const char *path, int song, int *songs, int *playing);

/* Stop and silence. */
void player_stop(void);
