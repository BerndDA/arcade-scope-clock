/* Our player beside libxmp (brew install libxmp): `against FILE.mod ... `: how alike each 50 ms of each channel sound (their
 * loudness, and the correlation of the samples), and the lengths. A channel by itself: together, two that drift apart by a
 * hair's breadth look different and sound the same. `WAV=out.wav against FILE.mod`: ours, to be heard */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xmp.h>

#include "mod.h"

#define HZ 44100
#define PART (HZ / 20)

static uint8_t file[0x200000];
static struct mod m;

static void wav(const char *name, const float *x, uint32_t n)
{
	FILE *f = fopen(name, "wb");
	const uint32_t bytes = n * 2, h[11] = { 0x46464952, 36 + bytes, 0x45564157, 0x20746D66, 16, 0x10001, HZ, HZ * 2, 0x100002, 0x61746164, bytes };
	float most = 1e-9f;
	for (uint32_t i = 0; i < n; i++) most = fmaxf(most, fabsf(x[i]));
	fwrite(h, 4, 11, f);
	for (uint32_t i = 0; i < n; i++) { const int16_t s = (int16_t)(x[i] / most * 32000.0f); fwrite(&s, 2, 1, f); }
	fclose(f);
}

/* Only this channel's notes; of the others what changes the song's course */
static void alone(uint8_t *f, int patterns, int channels, int only)
{
	for (int i = 0; i < patterns * 64 * channels; i++) {
		uint8_t *const p = f + 1084 + 4 * i;
		const int e = p[2] & 15;
		if (i % channels == only) continue;
		p[0] = p[1] = 0;
		p[2] &= 15;
		if (e != 11 && e != 13 && e != 15 && !(e == 14 && (p[3] >> 4 == 6 || p[3] >> 4 == 14))) p[2] = p[3] = 0;
	}
}

int main(int argc, char **argv)
{
	int wrong = 0;
	static uint8_t whole[sizeof file];
	for (int k = 1; k < argc; k++) {
		FILE *f = fopen(argv[k], "rb");
		if (!f) return 2;
		const size_t size = fread(whole, 1, sizeof whole, f);
		fclose(f);
		memcpy(file, whole, size);
		if (!mod_load(&m, file, size, HZ)) { printf("%s: not for us\n", argv[k]); wrong = 1; continue; }
		const int channels = m.channels, patterns = m.patterns;
		if (getenv("WAV")) {
			const uint32_t n = mod_length(&m);
			float *const a = malloc(n * sizeof *a);
			mod_run(&m, a, (int)n);
			wav(getenv("WAV"), a, n);
			free(a);
		}
		for (int only = 0; only < channels; only++) {
		memcpy(file, whole, size);
		alone(file, patterns, channels, only);
		mod_load(&m, file, size, HZ);
		const uint32_t n = mod_length(&m) / PART * PART;
		float *const a = malloc(n * sizeof *a);
		int16_t *const b = calloc(n, 2);
		mod_run(&m, a, (int)n);

		xmp_context x = xmp_create_context();
		struct xmp_module_info info;
		if (xmp_load_module_from_memory(x, file, (long)size)) return 2;
		xmp_start_player(x, HZ, XMP_FORMAT_MONO);
		xmp_set_player(x, XMP_PLAYER_INTERP, XMP_INTERP_LINEAR);
		xmp_set_player(x, XMP_PLAYER_DSP, 0);
		xmp_get_module_info(x, &info);
		const double theirs = info.seq_data[0].duration / 1000.0;
		xmp_play_buffer(x, b, (int)n * 2, 0);
		double aa = 0, bb = 0;
		for (uint32_t i = 0; i < n; i++) { aa += (double)a[i] * (double)a[i]; bb += (double)b[i] * b[i]; }
		if (aa == 0 && bb == 0) { printf("%s, channel %d: silent\n", argv[k], only + 1); goto next; }
		const double scale = sqrt(aa / bb);
		int parts = 0, loud = 0, alike = 0;
		for (uint32_t p = 0; p < n; p += PART) {
			double sa = 0, sb = 0, best = 0;
			for (uint32_t i = p; i < p + PART; i++) { sa += (double)a[i] * (double)a[i]; sb += scale * scale * b[i] * b[i]; }
			if (sa < aa / n * PART * 0.001 && sb < aa / n * PART * 0.001) continue;
			parts++;
			for (int lag = -200; lag <= 200; lag++) {
				double ab = 0, l = 0;
				for (int i = (int)p; i < (int)(p + PART); i++) if (i + lag >= 0 && i + lag < (int)n) { ab += (double)a[i] * b[i + lag]; l += (double)b[i + lag] * b[i + lag]; }
				best = fmax(best, ab / sqrt(sa * l + 1e-20));
			}
			const bool same = fabs(10 * log10((sa + 1e-9) / (sb + 1e-9))) < 1.5;
			loud += same;
			alike += best > 0.9;
			if (getenv("SHOW") && (!same || best <= 0.9)) printf("  %.2f s: %.1f dB, %.2f\n", (double)p / HZ, 10 * log10((sa + 1e-9) / (sb + 1e-9)), best);
		}
		printf("%s, channel %d: %.1f s (libxmp %.1f); of %d parts %.1f %% as loud, %.1f %% the same wave\n", argv[k], only + 1,
			(double)n / HZ, theirs, parts, 100.0 * loud / parts, 100.0 * alike / parts);
		if (loud < parts * 0.95 || alike < parts * 0.9) wrong = 1;
next:
		xmp_end_player(x); xmp_release_module(x); xmp_free_context(x);
		free(a); free(b);
		}
	}
	return wrong;
}
