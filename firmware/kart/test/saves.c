/* The best times' place in the flash (src/saves.c, compiled in here) with the power cut at random while it erases or
 * writes: after each start the newest complete save is there, never a broken or older one. `saves OUT`: the 16 KB at last */
#include <setjmp.h>
#include <stdlib.h>

#include "../src/saves.c"

uint8_t fake_flash[0x400000];
static jmp_buf cut;
static int until;       /* bytes to the power cut */
static int erased_late, begun;
static void byte(uint32_t at, uint8_t v, bool erase)
{
	if (at < OFFSET || at >= 0x3FC000) { printf("outside: %x\n", (unsigned)at); exit(1); }
	if (until-- <= 0) longjmp(cut, 1);
	if (erase) fake_flash[at] = 0xFF;
	else fake_flash[at] &= v;       /* a flash only clears bits */
}
void flash_range_erase(uint32_t at, size_t n) { if (begun) erased_late++; for (size_t i = 0; i < n; i++) byte(at + (uint32_t)i, 0, true); }
void flash_range_program(uint32_t at, const uint8_t *p, size_t n) { for (size_t i = 0; i < n; i++) byte(at + (uint32_t)i, p[i], false); }
int flash_safe_execute(void (*f)(void *), void *p, uint32_t ms) { (void)ms; f(p); return 0; }

static uint8_t sram[SAVE_BYTES], old[SAVE_BYTES], want[SAVE_BYTES];
int main(int argc, char **argv)
{
	static int cuts, saves, starts;
	srand(1);
	for (uint32_t i = OFFSET; i < 0x3FC000; i++) fake_flash[i] = (uint8_t)rand();   /* the clock's files */
	for (starts = 0; starts < 3000; starts++) {
		newest = -1; begun = 0; erased_late = 0; writes = 0; unsettled = 0;
		until = rand() % 5 ? 1 << 30 : rand() % 13000;
		if (setjmp(cut)) { cuts++; continue; }  /* old or want: both are allowed, looked at after the next start */
		saves_begin();
		saves_load(sram);
		if (memcmp(sram, want, SAVE_BYTES) && memcmp(sram, old, SAVE_BYTES)) { printf("start %d: not what was saved\n", starts); return 1; }
		memcpy(want, sram, SAVE_BYTES); memcpy(old, sram, SAVE_BYTES);
		begun = 1;
		const int n = rand() % 6;
		for (int k = 0; k < n; k++) {
			until = rand() % 8 ? 1 << 30 : rand() % 2500;
			for (int i = rand() % 30; i >= 0; i--) sram[rand() % SAVE_BYTES] = (uint8_t)rand();
			sram[0]++;
			memcpy(want, sram, SAVE_BYTES);
			for (int f = 0; f < 100; f++) saves_frame(sram);
			if ((int)writes != k + 1 || (k < 3 && erased_late)) { printf("start %d: save %d not written, or erased in the game\n", starts, k); return 1; }
			memcpy(old, sram, SAVE_BYTES);
			saves++;
		}
	}
	if (failed) { printf("%u failed\n", (unsigned)failed); return 1; }
	printf("best times: %d starts, %d saves, %d power cuts: always the newest whole save\n", starts, saves, cuts);
	if (argc > 1) {
		until = 1 << 30; newest = -1; saves_begin();
		FILE *o = fopen(argv[1], "wb"); fwrite(fake_flash + OFFSET, 1, 0x4000, o); fclose(o);
		saves_load(sram); char name[1024]; snprintf(name, sizeof name, "%s.sram", argv[1]);
		o = fopen(name, "wb"); fwrite(sram, 1, SAVE_BYTES, o); fclose(o);
	}
	return 0;
}
