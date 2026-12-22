/*
 * The store's files over a serial line, from tools/store.py in the controller. The Mac sends packets:
 *   'S', the command, u16 length, u32 crc32 of the data, the data (little endian, up to 4 KB)
 *   L  list              P  put: u32 size, u32 crc32, the name       D  the file's next 4 KB
 *   R  remove: the name  C  commit                                   Q  commit and end
 * and waits after each for a line: "=ok ..." or "=err ...". Before L's a line for each file: "=file size crc name".
 * The clock's log may come between; its lines don't begin with '='.
 */
#pragma once

#include "store.h"

struct store_link_io {
	bool (*read)(uint8_t *buf, uint32_t n);   /* n bytes; false: none came for a while */
	void (*line)(const char *s);
};
struct store_link_work {
	struct store_work store;
	uint8_t data[STORE_SECTOR + 4];
};

/* Until Q (true), or the line is quiet or out of step (false): then what wasn't committed is dropped */
bool store_link_run(const struct store_link_io *io, struct store_link_work *w);
