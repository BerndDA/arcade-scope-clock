/* The serial console's line after @ and the help, see console.c. Main loop only. */
#pragma once

#include <stdbool.h>

void console_help(void);
void console_start(void);   /* @ typed: a line follows */
bool console_key(int c);    /* true: the line took the key */
