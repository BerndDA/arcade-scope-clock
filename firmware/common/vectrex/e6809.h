/* The Vectrex's MC6809 (e6809.c, from Vectrex_EMU / vecx; GPL-3.0) */
#ifndef E6809_H
#define E6809_H

/* The bus, vectrex.c's: everything but the BIOS and the RAM, which the CPU reads itself */
/* vectrex.c's trial run: RAM writes kept in an undo log of 32 */
extern int vx_trial, vx_ud_n;
extern int vx_touched, vx_wr_n, vx_peeked;   /* the trial touched the VIA, wrote to it, read from it quietly */
extern unsigned vx_peek_room;                /* (the VIA quiet for so many cycles: reads that don't change it are good) */
extern unsigned short vx_ud_a[32];
extern unsigned char vx_ud_d[32];
unsigned char vx_bus_read (unsigned address);
void vx_bus_write (unsigned address, unsigned char data);

/* The data bus's last byte, for a read no chip answers (open bus); the idle cycle's: the BIOS byte at $FFFF */
extern unsigned char e6809_obus, e6809_obus_idle;
/* Unknown opcodes, post-bytes and EXG/TFR registers met so far (a crashed game) */
extern unsigned long e6809_bad;

void e6809_reset (void);
/* One instruction, or the interrupt: returns its cycles */
unsigned e6809_sstep (unsigned irq_i, unsigned irq_f);
/* Instructions on while they need nothing of the VIA (vectrex.c's vx_run) */
unsigned e6809_run (unsigned irq, unsigned room, unsigned budget, unsigned *st, unsigned *n);
/* The registers, for a dry run of an instruction (vectrex.c) */
void e6809_save (unsigned *st);
void e6809_restore (const unsigned *st);
unsigned e6809_get_pc (void);

#endif
