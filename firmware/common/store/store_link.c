/* The store's files over a serial line, see store_link.h */
#include "store_link.h"

#include <stdio.h>
#include <string.h>

static uint32_t u32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static void answer(const struct store_link_io *io, enum store_err e)
{
	static const char *const text[] = {"=ok", "=err no room", "=err too many files", "=err bad name", "=err bad data"};
	io->line(text[e]);
}

bool store_link_run(const struct store_link_io *io, struct store_link_work *w)
{
	uint8_t head[8];
	char s[96];

	store_begin(&w->store);
	io->line("=ok store 1");
	for (;;) {
		if (!io->read(head, sizeof head)) return false;
		const uint32_t n = head[2] | (uint32_t)head[3] << 8;
		if (head[0] != 'S' || n > STORE_SECTOR || !io->read(w->data, n) || store_crc(0, w->data, n) != u32(head + 4)) {
			io->line("=err out of step");
			return false;
		}
		w->data[n] = 0;
		switch (head[1]) {
		case 'L':
			store_commit();
			for (int i = 0; i < store_count(""); i++) {
				const struct store_file *f = store_nth("", i);
				snprintf(s, sizeof s, "=file %lu %08lx %s", (unsigned long)f->size, (unsigned long)f->crc, f->name);
				io->line(s);
			}
			snprintf(s, sizeof s, "=ok %lu", (unsigned long)store_free());
			io->line(s);
			break;
		case 'P': {
			if (n < 9) { answer(io, STORE_BAD_DATA); break; }
			const uint32_t size = u32(w->data), crc = u32(w->data + 4);
			const char *name = (const char *)w->data + 8;
			enum store_err e = store_put(name, size, crc);
			if (e == STORE_NO_ROOM && store_make_room(size)) e = store_put(name, size, crc);
			answer(io, e);
			break;
		}
		case 'D': answer(io, store_write(w->data, n)); break;
		case 'R': answer(io, store_remove((const char *)w->data) ? STORE_OK : STORE_BAD_NAME); break;
		case 'C': store_commit(); answer(io, STORE_OK); break;
		case 'Q': store_commit(); answer(io, STORE_OK); return true;
		default: io->line("=err out of step"); return false;
		}
	}
}
