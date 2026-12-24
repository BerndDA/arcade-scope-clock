/*
 * The games: what they share (input, sound effects) and each game's calls.
 * Every game has reset (attract: it plays itself until fire), update (once
 * per frame, dt in seconds, at most 0.05) and draw. One instance per game,
 * kept in its own file.
 */
#pragma once

#include "scope.h"

struct scope_input {
	bool left, right, fire;   /* fire: also jump */
};

/* Sound effects: the games queue them, the sound driver plays them */
enum scope_sfx {
	SCOPE_SFX_START, SCOPE_SFX_SHOT, SCOPE_SFX_EXPLODE, SCOPE_SFX_BIGBOOM, SCOPE_SFX_SHIELD,
	SCOPE_SFX_WAVE, SCOPE_SFX_JUMP, SCOPE_SFX_RING, SCOPE_SFX_STOMP, SCOPE_SFX_SPRING,
	SCOPE_SFX_DIE, SCOPE_SFX_CHECK, SCOPE_SFX_CLEAR, SCOPE_SFX_SQUISH, SCOPE_SFX_TRAILER,
	SCOPE_SFX_LIFE, SCOPE_SFX_CRUMBLE, SCOPE_SFX_BOSS,
	SCOPE_SFX_COUNT
};

void scope_sfx(enum scope_sfx e);       /* queue one (16 deep; more are dropped) */
int scope_sfx_take(void);               /* the oldest, or -1 */
const char *scope_sfx_name(int e);      /* "shot", ...: the simulator's names */

/* CORE GUARD: a turret circles the core and shoots the rocks that fall in.
 * Eight shield segments protect the core. */
void core_guard_reset(bool attract);
void core_guard_update(float dt, struct scope_input in);
void core_guard_draw(struct scope_dl *dl);

/* BEAM RUNNER: a jump and run over ASCII-map levels (runner_levels.c) */
enum { RUNNER_ATTRACT, RUNNER_PLAY, RUNNER_DEAD, RUNNER_OVER, RUNNER_CLEAR };
void runner_reset(bool attract);
void runner_update(float dt, struct scope_input in);
void runner_draw(struct scope_dl *dl);
int runner_state(void);   /* RUNNER_*: the music plays while a game runs */
int runner_level(void);   /* from 0 */
int runner_tune(void);    /* the level's music, SD_TUNE_* */
void runner_scenery(bool on);   /* the faint layer behind the levels; on at the start (the port check compares without) */

/* RING DIVER: a 3D tunnel flight through gates (rings with octant blanking) */
void ring_diver_reset(bool attract);
void ring_diver_update(float dt, struct scope_input in);
void ring_diver_draw(struct scope_dl *dl);

/* KIWI DES SCHICKSALS (kiwi.c): a kiwi; fire spins its seeds, then shows
 * one of kiwidesschicksals.de's answers at random (kiwi_answers.c, compiled
 * in: make kiwi-answers fetches them again). The attract mode is the
 * waiting kiwi. */
void kiwi_reset(bool attract);
void kiwi_update(float dt, struct scope_input in);
void kiwi_draw(struct scope_dl *dl);
void kiwi_show(int i);   /* answer i at once (the simulator's checks) */
extern const int kiwi_answer_count;

/* COMICS: xkcd comics from a pack (comic.c; made by the controller's make
 * comics): a title page with the credit, then the pages. Left/right: the
 * comic before or after, fire: the next page. Not a game: no attract mode. */
void comic_pack(const uint8_t *data, uint32_t size);   /* NULL or a bad pack: none */
int comic_count(void);
/* A pack of one, from its title page: after it, or with left and right, comic_wants() asks for another (1: the next,
 * -1: the one before; once, 0: none), and this one goes on meanwhile */
void comic_one(const uint8_t *data, uint32_t size);
int comic_wants(void);
void comic_reset(void);
void comic_update(float dt, struct scope_input in);
void comic_draw(struct scope_dl *dl);

/* TRAILER (trailer.c): a cinema's sound trailer, 44 s, with Giana. Not a
 * game: it plays at once and then shows its last picture; fire plays it
 * again. Its sound is one long effect (SCOPE_SFX_TRAILER), started with it:
 * stop that when the scene is left (sd_stop). */
void trailer_reset(void);
void trailer_update(float dt, struct scope_input in);
void trailer_draw(struct scope_dl *dl);
bool trailer_playing(void);   /* its sound too */
bool trailer_done(void);      /* it ended a while ago: time to go back */
