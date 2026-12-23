/* The SPC700's often used instructions (spc.c); written by genspc.py */
#ifdef SPC_TABLE
{ &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&o08, &&cold, &&cold, &&o0b, &&cold, &&cold, &&cold, &&cold, &&o10, &&cold, &&cold, &&o13, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&o1c, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&o24, &&cold, &&cold, &&cold, &&o28, &&cold, &&cold, &&o2b, &&cold, &&o2d, &&cold, &&o2f, &&o30, &&cold, &&cold, &&o33, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&o3d, &&cold, &&o3f, &&cold, &&cold, &&cold, &&cold, &&o44, &&cold, &&cold, &&cold, &&o48, &&cold, &&cold, &&o4b, &&cold, &&o4d, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&o5c, &&o5d, &&cold, &&o5f, &&o60, &&cold, &&cold, &&cold, &&o64, &&cold, &&cold, &&cold, &&o68, &&o69, &&cold, &&o6b, &&cold, &&o6d, &&cold, &&o6f, &&cold, &&cold, &&cold, &&cold, &&cold, &&o75, &&cold, &&cold, &&o78, &&cold, &&o7a, &&cold, &&o7c, &&o7d, &&o7e, &&cold, &&o80, &&cold, &&cold, &&cold, &&o84, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&o8d, &&cold, &&o8f, &&o90, &&cold, &&cold, &&cold, &&cold, &&o95, &&o96, &&cold, &&o98, &&cold, &&o9a, &&o9b, &&cold, &&cold, &&o9e, &&o9f, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&oa8, &&cold, &&cold, &&oab, &&cold, &&oad, &&oae, &&cold, &&ob0, &&cold, &&cold, &&cold, &&cold, &&cold, &&ob6, &&cold, &&cold, &&cold, &&oba, &&obb, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&cold, &&oc4, &&oc5, &&cold, &&cold, &&oc8, &&oc9, &&cold, &&ocb, &&occ, &&ocd, &&oce, &&ocf, &&od0, &&cold, &&cold, &&cold, &&od4, &&od5, &&cold, &&od7, &&od8, &&cold, &&oda, &&cold, &&cold, &&odd, &&ode, &&cold, &&cold, &&cold, &&oe2, &&oe3, &&oe4, &&oe5, &&oe6, &&oe7, &&oe8, &&cold, &&cold, &&oeb, &&oec, &&oed, &&oee, &&cold, &&of0, &&cold, &&of2, &&of3, &&of4, &&of5, &&of6, &&of7, &&of8, &&cold, &&cold, &&ofb, &&ofc, &&ofd, &&ofe, &&cold }
#else
o08: { const uint32_t b = *ip++; const uint32_t a = A; const uint32_t r = a | b; NZ(r); A = r & 0xFF; NEXT(2); }   /* or imm */
o0b: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t r = b << 1; c = b >> 7; W(e, r); NZ(r); NEXT(4); }   /* asl dp */
o10: { const int t = (int8_t)*ip++; if (!IS_N) { ip += t; NEXT(4); } NEXT(2); }
o13: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (!(b & 1)) { ip += t; NEXT(7); } NEXT(5); }   /* bbc 0 */
o1c: { const uint32_t b = A; const uint32_t r = b << 1; c = b >> 7; A = r & 0xFF; nz = A; NEXT(2); }   /* asl a */
o24: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a & b; NZ(r); A = r & 0xFF; NEXT(3); }   /* and dp */
o28: { const uint32_t b = *ip++; const uint32_t a = A; const uint32_t r = a & b; NZ(r); A = r & 0xFF; NEXT(2); }   /* and imm */
o2b: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t r = b << 1 | c; c = b >> 7; W(e, r); NZ(r); NEXT(4); }   /* rol dp */
o2d: { PUSH(A); NEXT(4); }
o2f: { const int t = (int8_t)*ip++; ip += t; NEXT(4); }   /* bra */
o30: { const int t = (int8_t)*ip++; if (IS_N) { ip += t; NEXT(4); } NEXT(2); }
o33: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (!(b & 2)) { ip += t; NEXT(7); } NEXT(5); }   /* bbc 1 */
o3d: { X = (X + 1) & 0xFF; nz = X; NEXT(2); }
o3f: { const uint32_t t = W16AT(ip); const uint32_t q = PC + 2; PUSH(q >> 8); PUSH(q); JUMP(t); NEXT(8); }   /* call */
o44: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a ^ b; NZ(r); A = r & 0xFF; NEXT(3); }   /* eor dp */
o48: { const uint32_t b = *ip++; const uint32_t a = A; const uint32_t r = a ^ b; NZ(r); A = r & 0xFF; NEXT(2); }   /* eor imm */
o4b: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t r = b >> 1; c = b & 1; W(e, r); NZ(r); NEXT(4); }   /* lsr dp */
o4d: { PUSH(X); NEXT(4); }
o5c: { const uint32_t b = A; const uint32_t r = b >> 1; c = b & 1; A = r & 0xFF; nz = A; NEXT(2); }   /* lsr a */
o5d: { X = A; nz = X; NEXT(2); }
o5f: { const uint32_t t = W16AT(ip); JUMP(t); NEXT(3); }   /* jmp */
o60: { c = 0; NEXT(2); }
o64: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(3); }   /* cmp dp */
o68: { const uint32_t b = *ip++; const uint32_t a = A; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(2); }   /* cmp imm */
o69: { const uint32_t b = R(dp | *ip++), e = dp | *ip++, a = R(e); const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(6); }   /* cmp dp, dp */
o6b: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t r = b >> 1 | c << 7; c = b & 1; W(e, r); NZ(r); NEXT(4); }   /* ror dp */
o6d: { PUSH(Y); NEXT(4); }
o6f: { uint32_t t = PULL(); t |= PULL() << 8; JUMP(t); NEXT(5); }   /* ret */
o75: { const uint32_t e = (W16AT(ip) + X) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(5); }   /* cmp abx */
o78: { const uint32_t b = *ip++, e = dp | *ip++, a = R(e); const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(5); }   /* cmp dp, imm */
o7a: { const uint32_t q = *ip++, e = dp | q, e2 = dp | ((q + 1) & 0xFF); const uint32_t w = R(e) | R(e2) << 8; const uint32_t a = Y << 8 | A, r = a + w; v = ~(a ^ w) & (a ^ r) & 0x8000; h = (a ^ w ^ r) & 0x1000; c = r >> 16; nz = ((r) & 0xFFFF ? 1 : 0) | ((r) >> 7 & 0x100); A = r & 0xFF; Y = r >> 8 & 0xFF; NEXT(5); }   /* addw */
o7c: { const uint32_t b = A; const uint32_t r = b >> 1 | c << 7; c = b & 1; A = r & 0xFF; nz = A; NEXT(2); }   /* ror a */
o7d: { A = X; nz = A; NEXT(2); }
o7e: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t a = Y; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(3); }   /* cmp Y, dp */
o80: { c = 1; NEXT(2); }
o84: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(3); }   /* adc dp */
o8d: { const uint32_t b = *ip++; Y = b; nz = b; NEXT(2); }   /* mov Y, imm */
o8f: { const uint32_t b = *ip++, e = dp | *ip++; W(e, b); NEXT(5); }   /* mov dp, imm */
o90: { const int t = (int8_t)*ip++; if (!c) { ip += t; NEXT(4); } NEXT(2); }
o95: { const uint32_t e = (W16AT(ip) + X) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(5); }   /* adc abx */
o96: { const uint32_t e = (W16AT(ip) + Y) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(5); }   /* adc aby */
o98: { const uint32_t b = *ip++, e = dp | *ip++, a = R(e); const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); W(e, r); NEXT(5); }   /* adc dp, imm */
o9a: { const uint32_t q = *ip++, e = dp | q, e2 = dp | ((q + 1) & 0xFF); const uint32_t w = R(e) | R(e2) << 8; const uint32_t a = Y << 8 | A, n = w ^ 0xFFFF, r = a + n + 1; v = ~(a ^ n) & (a ^ r) & 0x8000; h = (a ^ n ^ r) & 0x1000; c = r >> 16; nz = ((r) & 0xFFFF ? 1 : 0) | ((r) >> 7 & 0x100); A = r & 0xFF; Y = r >> 8 & 0xFF; NEXT(5); }   /* subw */
o9b: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const uint32_t r = b - 1; W(e, r); NZ(r); NEXT(5); }   /* dec dpx */
o9e: { h = (X & 15) <= (Y & 15); uint32_t w = Y << 8 | A; const uint32_t x = X << 9; for (int i = 0; i < 9; i++) { w = (w << 1 | w >> 16) & 0x1FFFF; if (w >= x) w ^= 1; if (w & 1) w = (w - x) & 0x1FFFF; } Y = w >> 9; v = w & 0x100; A = w & 0xFF; nz = A; NEXT(12); }   /* div */
o9f: { A = (A >> 4 | A << 4) & 0xFF; nz = A; NEXT(5); }   /* xcn */
oa8: { const uint32_t b = *ip++; const uint32_t a = A; const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(2); }   /* sbc imm */
oab: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t r = b + 1; W(e, r); NZ(r); NEXT(4); }   /* inc dp */
oad: { const uint32_t b = *ip++; const uint32_t a = Y; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(2); }   /* cmp Y, imm */
oae: { A = PULL(); NEXT(4); }
ob0: { const int t = (int8_t)*ip++; if (c) { ip += t; NEXT(4); } NEXT(2); }
ob6: { const uint32_t e = (W16AT(ip) + Y) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(5); }   /* sbc aby */
oba: { const uint32_t q = *ip++, e = dp | q, e2 = dp | ((q + 1) & 0xFF); const uint32_t w = R(e) | R(e2) << 8; A = w & 0xFF; Y = w >> 8; nz = ((w) & 0xFFFF ? 1 : 0) | ((w) >> 7 & 0x100); NEXT(5); }   /* movw ya, dp */
obb: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const uint32_t r = b + 1; W(e, r); NZ(r); NEXT(5); }   /* inc dpx */
oc4: { const uint32_t e = dp | *ip++; W(e, A); NEXT(4); }   /* mov dp, A */
oc5: { const uint32_t e = W16AT(ip); ip += 2; W(e, A); NEXT(5); }   /* mov abs, A */
oc8: { const uint32_t b = *ip++; const uint32_t a = X; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(2); }   /* cmp X, imm */
oc9: { const uint32_t e = W16AT(ip); ip += 2; W(e, X); NEXT(5); }   /* mov abs, X */
ocb: { const uint32_t e = dp | *ip++; W(e, Y); NEXT(4); }   /* mov dp, Y */
occ: { const uint32_t e = W16AT(ip); ip += 2; W(e, Y); NEXT(5); }   /* mov abs, Y */
ocd: { const uint32_t b = *ip++; X = b; nz = b; NEXT(2); }   /* mov X, imm */
oce: { X = PULL(); NEXT(4); }
ocf: { const uint32_t r = Y * A; A = r & 0xFF; Y = r >> 8; nz = Y; NEXT(9); }   /* mul */
od0: { const int t = (int8_t)*ip++; if (!IS_Z) { ip += t; NEXT(4); } NEXT(2); }
od4: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); W(e, A); NEXT(5); }   /* mov dpx, A */
od5: { const uint32_t e = (W16AT(ip) + X) & 0xFFFF; ip += 2; W(e, A); NEXT(6); }   /* mov abx, A */
od7: { const uint32_t q = *ip++, e = ((R(dp | q) | R(dp | ((q + 1) & 0xFF)) << 8) + Y) & 0xFFFF; W(e, A); NEXT(7); }   /* mov idy, A */
od8: { const uint32_t e = dp | *ip++; W(e, X); NEXT(4); }   /* mov dp, X */
oda: { const uint32_t q = *ip++, e = dp | q, e2 = dp | ((q + 1) & 0xFF); W(e, A); W(e2, Y); NEXT(5); }   /* movw dp, ya */
odd: { A = Y; nz = A; NEXT(2); }
ode: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const int t = (int8_t)*ip++; if (A != b) { ip += t; NEXT(8); } NEXT(6); }   /* cbne */
oe2: { const uint32_t e = dp | *ip++, r = R(e) | 128; W(e, r); NEXT(4); }   /* set1 7 */
oe3: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (b & 128) { ip += t; NEXT(7); } NEXT(5); }   /* bbs 7 */
oe4: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); A = b; nz = b; NEXT(3); }   /* mov A, dp */
oe5: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); A = b; nz = b; NEXT(4); }   /* mov A, abs */
oe6: { const uint32_t e = dp | X; const uint32_t b = R(e); A = b; nz = b; NEXT(3); }   /* mov A, ix */
oe7: { const uint32_t q = *ip++ + X, e = R(dp | (q & 0xFF)) | R(dp | ((q + 1) & 0xFF)) << 8; const uint32_t b = R(e); A = b; nz = b; NEXT(6); }   /* mov A, idx */
oe8: { const uint32_t b = *ip++; A = b; nz = b; NEXT(2); }   /* mov A, imm */
oeb: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); Y = b; nz = b; NEXT(3); }   /* mov Y, dp */
oec: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); Y = b; nz = b; NEXT(4); }   /* mov Y, abs */
oed: { c ^= 1; NEXT(3); }
oee: { Y = PULL(); NEXT(4); }
of0: { const int t = (int8_t)*ip++; if (IS_Z) { ip += t; NEXT(4); } NEXT(2); }
of2: { const uint32_t e = dp | *ip++, r = R(e) & 127; W(e, r); NEXT(4); }   /* clr1 7 */
of3: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (!(b & 128)) { ip += t; NEXT(7); } NEXT(5); }   /* bbc 7 */
of4: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); A = b; nz = b; NEXT(4); }   /* mov A, dpx */
of5: { const uint32_t e = (W16AT(ip) + X) & 0xFFFF; ip += 2; const uint32_t b = R(e); A = b; nz = b; NEXT(5); }   /* mov A, abx */
of6: { const uint32_t e = (W16AT(ip) + Y) & 0xFFFF; ip += 2; const uint32_t b = R(e); A = b; nz = b; NEXT(5); }   /* mov A, aby */
of7: { const uint32_t q = *ip++, e = ((R(dp | q) | R(dp | ((q + 1) & 0xFF)) << 8) + Y) & 0xFFFF; const uint32_t b = R(e); A = b; nz = b; NEXT(6); }   /* mov A, idy */
of8: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); X = b; nz = b; NEXT(3); }   /* mov X, dp */
ofb: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); Y = b; nz = b; NEXT(4); }   /* mov Y, dpx */
ofc: { Y = (Y + 1) & 0xFF; nz = Y; NEXT(2); }
ofd: { Y = A; nz = Y; NEXT(2); }
ofe: { Y = (Y - 1) & 0xFF; const int t = (int8_t)*ip++; if (Y) { ip += t; NEXT(6); } NEXT(4); }   /* dbnz y */
#endif
