/* Our player of packed .xm songs beside libxmp with the original: `xm_against SONG.xmc SONG.xm [...]`. Tick by tick, each
 * channel by itself: its volume and pitch as the players have them, and how loud the sound comes out. libxmp may be a tick
 * earlier or later. SHOW=1: the first differences. WAV=out.wav: our sound of the first song, to be heard */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xmp.h>

#include "xmc.h"

#define HZ 44100
#define TICKS 40000
#define SECONDS 100             /* of each channel's sound */

static uint8_t file[0x200000];
static struct xmc m;
static float buf[HZ];
struct state { float volume, pitch, loud; };
static struct state ours[TICKS][XMC_CHANNELS], theirs[TICKS][XMC_CHANNELS];
static struct { short order, row; } at[TICKS];

static xmp_context start(const char *path)
{
	xmp_context x = xmp_create_context();
	if (xmp_load_module(x, path) || xmp_start_player(x, HZ, XMP_FORMAT_MONO)) return NULL;
	xmp_set_player(x, XMP_PLAYER_INTERP, XMP_INTERP_LINEAR);
	xmp_set_player(x, XMP_PLAYER_DSP, 0);
	return x;
}

static void wav(const char *path)
{
	const uint32_t n = m.length, h[11] = { 0x46464952, 36 + n * 2, 0x45564157, 0x20746D66, 16, 0x10001, HZ, HZ * 2, 0x100002, 0x61746164, n * 2 };
	float *const a = malloc(n * sizeof *a), most = 1e-9f;
	xmc_run(&m, a, (int)n);
	for (uint32_t i = 0; i < n; i++) most = fmaxf(most, fabsf(a[i]));
	FILE *f = fopen(path, "wb");
	fwrite(h, 4, 11, f);
	for (uint32_t i = 0; i < n; i++) { const int16_t s = (int16_t)(a[i] / most * 32000.0f); fwrite(&s, 2, 1, f); }
	fclose(f);
}

static int compare(const char *packed, const char *original)
{
	FILE *f = fopen(packed, "rb");
	if (!f) return 1;
	const size_t size = fread(file, 1, sizeof file, f);
	fclose(f);
	xmp_context x = start(original);
	if (!xmc_load(&m, file, size, HZ) || !x) { printf("%s: won't load\n", packed); return 1; }
	struct xmp_module_info info;
	struct xmp_frame_info i;
	xmp_get_module_info(x, &info);
	const int channels = m.channels;
	const float seconds = (float)m.length / HZ, want = (float)info.seq_data[0].duration / 1000.0f;
	int n = 0, bad = fabsf(seconds - want) > 0.1f;

	while (n < TICKS && m.played + HZ / 10 < m.length && !xmp_play_frame(x)) {
		xmp_get_frame_info(x, &i);
		xmc_run(&m, buf, 1);
		at[n].order = (short)m.order;
		at[n].row = (short)m.row;
		if (i.row != m.row) { printf("%s: tick %d: row %d, libxmp %d\n", packed, n, m.row, i.row); return 1; }
		for (int c = 0; c < channels; c++) {
			const struct xmc_channel *const a = &m.ch[c];
			const struct xmp_channel_info *const b = &i.channel_info[c];
			ours[n][c] = (struct state){ a->data ? a->to * 128.0f * 64.0f : -1.0f, 12.0f * log2f((float)a->step / 65536.0f * HZ / 8363.0f + 1e-9f), 0 };
			theirs[n][c] = (struct state){ b->volume, b->period ? 12.0f * log2f(428.0f * 4096.0f / (float)b->period) : 0.0f, 0 };
		}
		if (m.left) xmc_run(&m, buf, (int)m.left);
		n++;
	}
	int heard = 0;
	for (int c = 0; c < channels; c++) {
		xmp_end_player(x);
		xmp_free_context(x);
		x = start(original);
		for (int k = 0; k < channels; k++) xmp_channel_mute(x, k, k != c);
		xmc_load(&m, file, size, HZ);
		m.mute = ~(1u << c);
		for (int t = 0; t < n && m.played < SECONDS * HZ && !xmp_play_frame(x); t++) {
			xmp_get_frame_info(x, &i);
			xmc_run(&m, buf, 1);
			const int k = 1 + (int)m.left, l = i.buffer_size / 2;
			xmc_run(&m, buf + 1, (int)m.left);
			const int16_t *const b = i.buffer;
			double p = 0, q = 0;
			for (int j = 0; j < k; j++) p += (double)buf[j] * buf[j];
			for (int j = 0; j < l; j++) q += (double)b[j] * b[j];
			ours[t][c].loud = (float)sqrt(p / k);
			theirs[t][c].loud = (float)sqrt(q / l) / 8000.0f;
			heard = t > heard ? t : heard;
		}
	}
	int ticks = 0, volume = 0, pitch = 0, sounds = 0, loud = 0, show = getenv("SHOW") ? 30 : 0;
	for (int c = 0; c < channels; c++) for (int t = 1; t + 1 < n; t++) {
		const struct state *const a = &ours[t][c];
		float v = 1e9f, p = 1e9f, least = 1e9f, most = 0;
		for (int d = -1; d <= 1; d++) {
			const struct state *const b = &theirs[t + d][c];
			v = fminf(v, fabsf(a->volume - b->volume));
			p = fminf(p, fabsf(a->pitch - b->pitch));
			least = fminf(least, b->loud);
			most = fmaxf(most, b->loud);
		}
		if (t < heard && (a->loud > 0.01f || least > 0.01f)) {
			sounds++;
			if (a->loud < least * 0.8f - 0.01f || a->loud > most * 1.25f + 0.01f) {
				loud++;
				if (show && show--) printf("  channel %d, %d/%d: sounds %.3f, libxmp %.3f\n", c + 1, at[t].order, at[t].row, (double)a->loud, (double)theirs[t][c].loud);
			}
		}
		if (a->volume < 1.0f) continue;
		ticks++;
		const bool worse = v > 2.5f + 0.05f * a->volume, other = p > 0.3f;
		volume += worse;
		pitch += other;
		if ((worse || other) && show && show--)
			printf("  channel %d, %d/%d: volume %.1f, libxmp %.1f; pitch %.2f, libxmp %.2f\n", c + 1, at[t].order, at[t].row, (double)a->volume, (double)theirs[t][c].volume, (double)a->pitch, (double)theirs[t][c].pitch);
	}
	const char *const name = strrchr(packed, '/');
	bad |= volume > ticks / 50 || pitch > ticks / 50 || loud > sounds / 25 || !ticks;
	printf("%s: %d channels, %.1f s (libxmp %.1f); other volume in %.2f %% of the ticks, other pitch in %.2f %%, sounds louder or softer in %.2f %%%s\n", name ? name + 1 : packed, channels,
	       (double)seconds, (double)want, 100.0 * volume / ticks, 100.0 * pitch / ticks, 100.0 * loud / (sounds ? sounds : 1), bad ? ": TOO MUCH" : "");
	xmp_end_player(x);
	xmp_free_context(x);
	return bad;
}

int main(int argc, char **argv)
{
	int bad = 0;
	if (argc < 3) return 2;
	for (int i = 1; i + 1 < argc; i += 2) {
		bad |= compare(argv[i], argv[i + 1]);
		if (i == 1 && getenv("WAV")) {
			FILE *f = fopen(argv[1], "rb");
			const size_t size = fread(file, 1, sizeof file, f);
			fclose(f);
			if (xmc_load(&m, file, size, HZ)) wav(getenv("WAV"));
		}
	}
	return bad;
}
