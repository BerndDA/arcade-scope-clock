# The clock's files in the flash

Tunes, ROMs, games and comics in one area of the Pico's flash, for the [controller](../../controller/README.md#the-files-in-the-flash). Written from the Mac now and then, otherwise only read. Plain C, no platform code.

| File | What |
| --- | --- |
| [store.h](store.h), [store.c](store.c) | The directory, finding a file, adding and removing, moving files together |
| [store_link.h](store_link.h), [store_link.c](store_link.c) | The same over a serial line, the clock's end; the Mac's is [store.py](../../controller/tools/store.py) |
| [test/store_test.c](test/store_test.c), [test/tool_test.py](test/tool_test.py) | `make check` |

**Why not littlefs:** it keeps a file in 4 KB blocks all over the flash. The emulators read a ROM while they run, through a pointer, and there is no RAM to copy one to: a Game Boy cartridge has up to 1 MB, the clock has 5 KB of RAM left. So here each file lies in one piece. Files are written once and read often, so what littlefs is good at (many small writes, wear) isn't needed.

**The area:** two copies of the directory (16 KB each, up to 255 files, and a sector for marks), then the files, each from the start of a 4 KB sector. That wastes 2 KB a file on average (200 KB with 99 tunes), but a file never shares a sector with another, so writing one can't harm it. An entry is the name (`kind/NAME`), place, size and CRC-32. The directory is read in place, sorted by name; only a change needs RAM (20 KB, on the clock the C64 emulator's).

**A change** writes the file to free sectors, reads it back against its CRC, and at the end writes the whole directory over the older of the two copies. The copy with the higher number and a right CRC counts. So a power cut leaves the old state or the new one. Sectors of a removed file are used again only after that.

**Moving:** if there is room for a new file, but not in one piece, files move down until there is. The directory first says which file goes where, then each sector copied gets a mark (a byte in the marks' sector, which the flash can clear without erasing). After a power cut `store_open()` goes on at the first sector without one: what it needs is still there, as a sector is only written over once it has been copied itself.

`make check` does 20,000 random sessions on a simulated flash that allows only what a real one does, with the power cut in the middle of an erase or a write (also while it recovers), and compares every file; then it runs store.py against the clock's end on a pty.
