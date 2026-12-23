#pragma once
#include <stdbool.h>
#ifdef KART_PROFILE
void profile_on(bool now);
void profile_print(void);
#else
static inline void profile_on(bool now) { (void)now; }
static inline void profile_print(void) { }
#endif
