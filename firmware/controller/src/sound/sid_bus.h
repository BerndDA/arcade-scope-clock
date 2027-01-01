/*
 * The SID board's bus (hardware/sid/README.md, "How the Pico drives it"):
 * PHI2 at 1 MHz on GP20, two 74HC595s on SPI1 (GP26 SCK, GP27 SER) with
 * their latch on GP28, CS# on GP21, OE# on GP22. Writes go out timed: each
 * at its own moment, from a hardware alarm's interrupt, as a C64 would
 * space them. Without the board the pins just toggle (the scope shows them).
 *
 * GP1 is an input, pulled up: the SIDKick's way back, a wire from its A8/IO (J4 pin 4, or hardware/sid's J5 pin 3).
 * As the SNES' sound chip it tells how it is (../../../common/snes/sback.h). Without the wire all works as before.
 *
 * SID_BUS_PARALLEL (make sidkick): a SIDKick pico on a bare Pico 2 W's pins
 * instead, without 595s; see sid_bus.c. SID_KICK (that, or SID_BUS=SIDKICK:
 * the SIDKick in the SID board's socket): its chip switch and DAC mode.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "sback.h"

#define SID_BUS_BACK 1      /* GP1; not with SID_BUS_PARALLEL, it is a data line there */

/* Start PHI2, reset the SID, enable the 595s, then the amplifier (10 ms) */
void sid_bus_init(void);

/* Queue a write for time due_us (time_us_32()); false if the queue is full.
 * Due times must not go backwards. One caller: the main loop. */
bool sid_bus_queue(uint32_t due_us, uint8_t reg, uint8_t val);
/* The writes ever queued, counting on, and one of the last 2048 (QSIZE) of them, sent or not: for the viewer in
 * Mario Kart, which has no RAM for a copy */
uint32_t sid_bus_queued(void);
void sid_bus_look(uint32_t n, uint32_t *due_us, uint8_t *reg, uint8_t *val);
/* Drop what is queued, reset the SID (silence). The SIDKick: also out of
 * its DAC mode, by a restart: for half a second what is queued only sets the
 * registers it starts with. */
void sid_bus_flush(void);
/* The SIDKick started anew, whatever it does: it was found silent after a power cut (2026-12-24). Half a second,
 * as above. A real SID: the reset */
void sid_bus_restart(void);
/* The SIDKick as the SNES' sound chip, if that is in its flash beside its own firmware (../../../sidkick), or as the
 * SID again: started anew, 0.7 or 0.5 s, silent; may be called while it still starts. From sid_bus_up on it takes
 * writes, with SID_BUS_CMD in the register's number (../../../common/snes/slink.h). With the wire back it is up
 * as soon as it says so, a fraction of that; without, whether it has that firmware isn't known. A real SID: nothing */
void sid_bus_snes(bool on);
bool sid_bus_up(void);
/* What it does as that, for who sends it. SAMPLES, one a write (SFILE_DAC): those far too late are left out. SONG, by itself: like SAMPLES it
 * isn't started anew when the sound comes on again. At each sid_bus_snes: CHIP */
enum sid_bus_does { SID_BUS_CHIP, SID_BUS_SAMPLES, SID_BUS_SONG };
void sid_bus_does(enum sid_bus_does d);
/* Our firmware there has those two: known once it has been the SNES' sound chip */
bool sid_bus_more(void);
bool sid_bus_is_snes(void);      /* it is, or is becoming it */
/* As the SNES' sound chip, by the wire back: did it say something in the last 0.1 s, and what (or NULL)? */
bool sid_bus_back(struct sback *b);
/* The bus for who brings the SIDKick new firmware (sidkick.h). wired: this build has one, with a wire back. take: nothing
 * else goes out any more, the speaker is off; false: it is still starting, or the SNES' sound chip: again later. Then raw:
 * a write at once, 4 us, and heard: the next byte on the wire, -1: none. give: it is started anew, as the SID */
bool sid_bus_wired(void);
bool sid_bus_take(void);
void sid_bus_raw(uint8_t reg, uint8_t val);
int sid_bus_heard(void);
void sid_bus_give(void);
/* The SIDKick's own firmware as the SID instead of ours (../../../sidkick, "Which one starts"), to compare the two, until its power goes or something
 * asks for the SNES, songs or the stick. 0.7 s, silent; what plays goes on. False: not now, as sid_bus_take */
bool sid_bus_own(void);
/* Once a frame: did it miss a write since the last call? The writer then repeats sooner (slink_again) */
bool sid_bus_missed(void);
/* Between tunes, without the click of a flush: drop what is queued, the
 * gates off with a short release (about 20 ms down), the volume and the
 * SIDKick's chip as they are. Writes queued 25 ms on find the voices quiet.
 * In the SIDKick's DAC mode, or while it restarts: sid_bus_flush. */
void sid_bus_fade(void);

/* With a SIDKick, registers above $18 don't reach it, so no tune reaches its
 * commands. Or'd into reg, this bit sends one ($1F: its DAC mode). */
#define SID_BUS_CMD 0x80

/* The SIDKick (SID_KICK): the chip it emulates, sent at once if it
 * changed (its config byte 0, applied but not saved in its flash); the
 * queued writes wait 10 ms for it. Nothing on the SID board: its chip is
 * the one in the socket. */
void sid_bus_model(bool is8580);
bool sid_bus_8580(void);   /* the chip last asked for (the viewer follows it) */

/* The volume, 0 (silent) to SID_BUS_LOUDEST (the start), in even steps (who keeps it: notes.h). As the SID the
 * SIDKick does it itself (its config byte 3, applied as the chip is). As the SNES' sound chip
 * our firmware there does it, whatever it plays (SLINK_LOUD); if it is an older one, who sends scales: by sid_bus_gain(), which is the
 * loudest if it needn't. So does who sends samples to its own DAC mode, by sid_bus_volume(). Nothing without a SIDKick */
#define SID_BUS_LOUDEST 14
void sid_bus_set_volume(int v);
int sid_bus_volume(void);
int sid_bus_gain(void);

/* The SIDKick's RGB LED while it is in its DAC mode, where it flashes with the sound: on (the start) or dark. At once,
 * also while samples play. Nothing without a SIDKick */
void sid_bus_dac_led(bool on);
bool sid_bus_dac_lit(void);
/* The same while it is the SID, where its three voices are red, green and blue, all together white. Who turns it off
 * turns it on again */
void sid_bus_sid_led(bool on);

struct sid_bus_stats {
	uint32_t writes;     /* sent */
	uint32_t dropped;    /* queue full */
	uint32_t late_max;   /* the latest a write went out after its due time (us) */
	uint32_t queued_max; /* the most writes waiting at once */
};
void sid_bus_get_stats(struct sid_bus_stats *st, bool reset);

/* The alarm's interrupt, which sends the writes, on the calling core (on) or off there. VECTREX moves it to
 * core 1 while it plays: a digi's 22,050 writes a second cost core 0, which runs the 6809, 3 ms a frame */
void sid_bus_irq_here(bool on);
/* The same as a whole, from core 0: to core 1 (there it goes before the beam's refill) or back. For samples; not
 * during VECTREX, which has its own way */
void sid_bus_core1(bool on);

/* The SID board's speaker: AMP_EN (bit 14 of the 595s) shuts its PAM8302 down; the line out
 * plays on. Off at once; on again with the next write (after the start-up's 10 ms, and with a
 * SIDKick after its restart). Nothing with SID_BUS_PARALLEL: no amplifier there. */
void sid_bus_speaker(bool on);

/* The menu's SOUND OFF: the SID gets no register and the speaker's amplifier is off, whatever plays goes on
 * unheard; on again it gets what it missed, and sounds on. A SIDKick may be taken out or started anew (its boot
 * mode) meanwhile. Only the SIDKick's own commands (its chip, its DAC mode) still go out. */
void sid_bus_mute(bool on);
