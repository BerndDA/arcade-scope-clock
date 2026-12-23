/* COMICS, see comics.h */
#include "comics.h"

#include <stdio.h>

#include "pad.h"
#include "remote.h"
#include "settings.h"
#include "store.h"

static int place;           /* the server's comic, for the next time (not in the shared RAM) */
static bool there, carded;  /* a comic is on; its card is sent */

void comics_flash(void)
{
	const struct store_file *f = store_find("comics/comics");
	comic_pack(store_data(f), f ? f->size : 0);
}

/* The server's: the pad's card, with a comic's title page or without a picture */
static void card(const char *what)
{
	if (what) pad_picture_none();
	else pad_picture_later(0);
	pad_card_begin();
	pad_card_line('K', "COMICS");
	pad_card_line('T', "xkcd on the scope");
	if (what) pad_card_line('X', "%s. The comics come from %s (make serve).", what, settings.server);
	else pad_card_line('L', "Comics\t%d", remote_count());
	pad_card_line('S', "by Randall Munroe, xkcd.com (CC BY-NC 2.5)");
	pad_card_line('H', "LEFT / RIGHT: the comic   A: the next page");
	pad_card_line('H', "START: next scene   MENU or SELECT: the menu");
	pad_card_send();
}

static void show(void)
{
	uint32_t size;
	const uint8_t *data = remote_file(&size);

	comic_one(data, size);
	there = true;
	place = remote_place();
	if (!carded) card(NULL);
	carded = true;
}

static void enter(bool attract)
{
	(void)attract;
	there = carded = false;
	if (settings.server[0]) {
		comic_pack(NULL, 0);
		remote_start("comics", false, place, NULL, 0);
	} else {
		comics_flash();
	}
	comic_reset();
}

static void leave(void)
{
	if (remote_state() == REMOTE_OFF) return;
	comic_pack(NULL, 0);   /* it was in the shared RAM */
	remote_stop();
}

static void update(bool paused, struct scope_input in, struct pad_state pad)
{
	(void)pad;
	if (remote_state() != REMOTE_OFF) {   /* behind the menu, too */
		const enum remote_state was = remote_state();
		if (remote_poll()) {
			show();
		} else if (remote_state() == REMOTE_FAILED && was != REMOTE_FAILED) {
			card(remote_error());
			carded = false;
		}
	}
	if (paused) return;
	comic_update(0.02f, in);
	const int by = there ? comic_wants() : 0;
	if (!by) return;
	there = false;
	if (remote_step(by)) show();
	else comic_pack(NULL, 0);
}

static void draw(struct scope_dl *dl)
{
	if (remote_state() == REMOTE_OFF || there) {
		comic_draw(dl);
		return;
	}
	char s[48];
	remote_hint(s, sizeof s);
	scope_text(dl, "COMICS", 0.0f, 0.12f, 0.12f);
	scope_text(dl, s, 0.0f, -0.12f, 0.08f);
}

const struct mode comics_mode = {.parts = MODE_REMOTE | MODE_REMOTE_BUF, .enter = enter, .leave = leave, .update = update, .draw = draw};
