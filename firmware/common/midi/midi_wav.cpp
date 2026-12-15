// A .mid through the arranger onto a reSID, to a WAV (make wav): what the bridge will play
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "sid.h"
extern "C" {
#include "midi_sid.h"
#include "smf.h"
}

static reSID::SID chip;
static void wr(uint8_t r, uint8_t v) { chip.write(r, v); }

int main(int argc, char **argv)
{
	int n;
	if (argc != 3) { fprintf(stderr, "usage: midi_wav in.mid out.wav\n"); return 1; }
	struct smf_event *e = smf_load(argv[1], &n);
	if (!e) { fprintf(stderr, "%s: not a MIDI file\n", argv[1]); return 1; }
	const double phi = 986842, rate = 44100;
	chip.set_chip_model(reSID::MOS8580);
	chip.set_sampling_parameters(phi, reSID::SAMPLE_RESAMPLE, rate);
	ms_init(wr, (uint32_t)phi);
	std::vector<short> out;
	short buf[1024];
	double cyc = 0;
	uint64_t end = e[n - 1].us + 1500000;
	int at = 0;
	// Which of its notes are heard: on some voice within 0.15 s of their time
	struct want { int note; uint64_t until; };
	std::vector<want> wants;
	int heard = 0, notes = 0;
	for (uint64_t t = 0; t < end; t += MS_TICK_US) {
		while (at < n && e[at].us <= t) { ms_midi(e[at].status, e[at].d1, e[at].d2);
			if ((e[at].status & 0xF0) == 0x90 && e[at].d2 && e[at].status != 0x99) {
				wants.push_back({e[at].d1, t + MS_DELAY * MS_TICK_US + 150000});
				notes++;
			}
			at++;
		}
		ms_tick();
		for (size_t i = 0; i < wants.size();) {
			bool h = false;
			for (int v = 0; v < 3; v++) h |= ms_voice_note(v) == wants[i].note;
			heard += h;
			if (h || wants[i].until < t) wants.erase(wants.begin() + i);
			else i++;
		}
		cyc += phi * MS_TICK_US / 1e6;
		reSID::cycle_count d = (reSID::cycle_count)cyc;
		cyc -= d;
		while (d > 0) { int k = chip.clock(d, buf, 1024); out.insert(out.end(), buf, buf + k); }
	}
	FILE *f = fopen(argv[2], "wb");
	if (!f) { perror(argv[2]); return 1; }
	uint32_t bytes = (uint32_t)out.size() * 2, v;
	uint16_t h;
	fwrite("RIFF", 1, 4, f); v = bytes + 36; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
	v = 16; fwrite(&v, 4, 1, f); h = 1; fwrite(&h, 2, 1, f); fwrite(&h, 2, 1, f);
	v = 44100; fwrite(&v, 4, 1, f); v = 88200; fwrite(&v, 4, 1, f); h = 2; fwrite(&h, 2, 1, f); h = 16; fwrite(&h, 2, 1, f);
	fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f); fwrite(out.data(), 2, out.size(), f);
	fclose(f);
	printf("%s: %.1f s, %d of %d notes heard (without the drums)\n", argv[2], out.size() / rate, heard, notes);
	free(e);
}
