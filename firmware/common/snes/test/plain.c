/* The emulator's two processors as they are, where check.c doesn't watch them */
#include "snes.h"

void lake_cpu_runOpcode(Cpu *c);
void lake_spc_runOpcode(Spc *s);
void cpu_runOpcode(Cpu *c) { lake_cpu_runOpcode(c); }
void spc_runOpcode(Spc *s) { lake_spc_runOpcode(s); }
