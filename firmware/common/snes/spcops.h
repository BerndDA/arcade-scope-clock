/* The SPC700's instructions (spc.c); written by genspc.py */
o00: {  NEXT(2); }
o01: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffde)); NEXT(8); }   /* tcall 0 */
o02: { const uint32_t e = dp | *ip++, r = R(e) | 1; W(e, r); NEXT(4); }   /* set1 0 */
o03: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (b & 1) { ip += t; NEXT(7); } NEXT(5); }   /* bbs 0 */
o04: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a | b; NZ(r); A = r & 0xFF; NEXT(3); }   /* or dp */
o05: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a | b; NZ(r); A = r & 0xFF; NEXT(4); }   /* or abs */
o06: { const uint32_t e = dp | X; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a | b; NZ(r); A = r & 0xFF; NEXT(3); }   /* or ix */
o07: { const uint32_t q = *ip++ + X, e = R(dp | (q & 0xFF)) | R(dp | ((q + 1) & 0xFF)) << 8; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a | b; NZ(r); A = r & 0xFF; NEXT(6); }   /* or idx */
o08: { const uint32_t b = *ip++; const uint32_t a = A; const uint32_t r = a | b; NZ(r); A = r & 0xFF; NEXT(2); }   /* or imm */
o09: { const uint32_t b = R(dp | *ip++), e = dp | *ip++, a = R(e); const uint32_t r = a | b; NZ(r); W(e, r); NEXT(6); }   /* or dp, dp */
o0a: { const uint32_t q = W16AT(ip), e = q & 0x1FFF, n = q >> 13; ip += 2; const uint32_t b = R(e); c |= b >> n & 1; NEXT(5); }
o0b: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t r = b << 1; c = b >> 7; W(e, r); NZ(r); NEXT(4); }   /* asl dp */
o0c: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); const uint32_t r = b << 1; c = b >> 7; W(e, r); NZ(r); NEXT(5); }   /* asl abs */
o0d: { const uint32_t f = FLAGS(); PUSH(f); NEXT(4); }   /* push psw */
o0e: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); NZ(A - b); W(e, b | A); NEXT(6); }   /* tset1 */
o0f: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); const uint32_t f = FLAGS(); PUSH(f); s->ib = PSW_B; JUMP(W16AT(ram + 0xffde)); NEXT(8); }   /* brk */
o10: { const int t = (int8_t)*ip++; if (!IS_N) { ip += t; NEXT(4); } NEXT(2); }
o11: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffdc)); NEXT(8); }   /* tcall 1 */
o12: { const uint32_t e = dp | *ip++, r = R(e) & 254; W(e, r); NEXT(4); }   /* clr1 0 */
o13: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (!(b & 1)) { ip += t; NEXT(7); } NEXT(5); }   /* bbc 0 */
o14: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a | b; NZ(r); A = r & 0xFF; NEXT(4); }   /* or dpx */
o15: { const uint32_t e = (W16AT(ip) + X) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a | b; NZ(r); A = r & 0xFF; NEXT(5); }   /* or abx */
o16: { const uint32_t e = (W16AT(ip) + Y) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a | b; NZ(r); A = r & 0xFF; NEXT(5); }   /* or aby */
o17: { const uint32_t q = *ip++, e = ((R(dp | q) | R(dp | ((q + 1) & 0xFF)) << 8) + Y) & 0xFFFF; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a | b; NZ(r); A = r & 0xFF; NEXT(6); }   /* or idy */
o18: { const uint32_t b = *ip++, e = dp | *ip++, a = R(e); const uint32_t r = a | b; NZ(r); W(e, r); NEXT(5); }   /* or dp, imm */
o19: { const uint32_t b = R(dp | Y), e = dp | X, a = R(e); const uint32_t r = a | b; NZ(r); W(e, r); NEXT(5); }   /* or (x), (y) */
o1a: { const uint32_t q = *ip++, e = dp | q, e2 = dp | ((q + 1) & 0xFF); const uint32_t w = R(e) | R(e2) << 8; const uint32_t r = w - 1; W(e, r & 0xFF); W(e2, r >> 8 & 0xFF); nz = ((r) & 0xFFFF ? 1 : 0) | ((r) >> 7 & 0x100); NEXT(6); }   /* decw, incw */
o1b: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const uint32_t r = b << 1; c = b >> 7; W(e, r); NZ(r); NEXT(5); }   /* asl dpx */
o1c: { const uint32_t b = A; const uint32_t r = b << 1; c = b >> 7; A = r & 0xFF; nz = A; NEXT(2); }   /* asl a */
o1d: { X = (X - 1) & 0xFF; nz = X; NEXT(2); }
o1e: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); const uint32_t a = X; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(4); }   /* cmp X, abs */
o1f: { const uint32_t e = (W16AT(ip) + X) & 0xFFFF; JUMP(W16AT(ram + e)); NEXT(6); }   /* jmp (abs + x) */
o20: { dp = 0; NEXT(2); }
o21: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffda)); NEXT(8); }   /* tcall 2 */
o22: { const uint32_t e = dp | *ip++, r = R(e) | 2; W(e, r); NEXT(4); }   /* set1 1 */
o23: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (b & 2) { ip += t; NEXT(7); } NEXT(5); }   /* bbs 1 */
o24: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a & b; NZ(r); A = r & 0xFF; NEXT(3); }   /* and dp */
o25: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a & b; NZ(r); A = r & 0xFF; NEXT(4); }   /* and abs */
o26: { const uint32_t e = dp | X; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a & b; NZ(r); A = r & 0xFF; NEXT(3); }   /* and ix */
o27: { const uint32_t q = *ip++ + X, e = R(dp | (q & 0xFF)) | R(dp | ((q + 1) & 0xFF)) << 8; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a & b; NZ(r); A = r & 0xFF; NEXT(6); }   /* and idx */
o28: { const uint32_t b = *ip++; const uint32_t a = A; const uint32_t r = a & b; NZ(r); A = r & 0xFF; NEXT(2); }   /* and imm */
o29: { const uint32_t b = R(dp | *ip++), e = dp | *ip++, a = R(e); const uint32_t r = a & b; NZ(r); W(e, r); NEXT(6); }   /* and dp, dp */
o2a: { const uint32_t q = W16AT(ip), e = q & 0x1FFF, n = q >> 13; ip += 2; const uint32_t b = R(e); c |= ~(b >> n) & 1; NEXT(5); }
o2b: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t r = b << 1 | c; c = b >> 7; W(e, r); NZ(r); NEXT(4); }   /* rol dp */
o2c: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); const uint32_t r = b << 1 | c; c = b >> 7; W(e, r); NZ(r); NEXT(5); }   /* rol abs */
o2d: { PUSH(A); NEXT(4); }
o2e: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const int t = (int8_t)*ip++; if (A != b) { ip += t; NEXT(7); } NEXT(5); }   /* cbne */
o2f: { const int t = (int8_t)*ip++; ip += t; NEXT(4); }   /* bra */
o30: { const int t = (int8_t)*ip++; if (IS_N) { ip += t; NEXT(4); } NEXT(2); }
o31: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffd8)); NEXT(8); }   /* tcall 3 */
o32: { const uint32_t e = dp | *ip++, r = R(e) & 253; W(e, r); NEXT(4); }   /* clr1 1 */
o33: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (!(b & 2)) { ip += t; NEXT(7); } NEXT(5); }   /* bbc 1 */
o34: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a & b; NZ(r); A = r & 0xFF; NEXT(4); }   /* and dpx */
o35: { const uint32_t e = (W16AT(ip) + X) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a & b; NZ(r); A = r & 0xFF; NEXT(5); }   /* and abx */
o36: { const uint32_t e = (W16AT(ip) + Y) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a & b; NZ(r); A = r & 0xFF; NEXT(5); }   /* and aby */
o37: { const uint32_t q = *ip++, e = ((R(dp | q) | R(dp | ((q + 1) & 0xFF)) << 8) + Y) & 0xFFFF; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a & b; NZ(r); A = r & 0xFF; NEXT(6); }   /* and idy */
o38: { const uint32_t b = *ip++, e = dp | *ip++, a = R(e); const uint32_t r = a & b; NZ(r); W(e, r); NEXT(5); }   /* and dp, imm */
o39: { const uint32_t b = R(dp | Y), e = dp | X, a = R(e); const uint32_t r = a & b; NZ(r); W(e, r); NEXT(5); }   /* and (x), (y) */
o3a: { const uint32_t q = *ip++, e = dp | q, e2 = dp | ((q + 1) & 0xFF); const uint32_t w = R(e) | R(e2) << 8; const uint32_t r = w + 1; W(e, r & 0xFF); W(e2, r >> 8 & 0xFF); nz = ((r) & 0xFFFF ? 1 : 0) | ((r) >> 7 & 0x100); NEXT(6); }   /* decw, incw */
o3b: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const uint32_t r = b << 1 | c; c = b >> 7; W(e, r); NZ(r); NEXT(5); }   /* rol dpx */
o3c: { const uint32_t b = A; const uint32_t r = b << 1 | c; c = b >> 7; A = r & 0xFF; nz = A; NEXT(2); }   /* rol a */
o3d: { X = (X + 1) & 0xFF; nz = X; NEXT(2); }
o3e: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t a = X; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(3); }   /* cmp X, dp */
o3f: { const uint32_t t = W16AT(ip); const uint32_t q = PC + 2; PUSH(q >> 8); PUSH(q); JUMP(t); NEXT(8); }   /* call */
o40: { dp = 0x100; NEXT(2); }
o41: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffd6)); NEXT(8); }   /* tcall 4 */
o42: { const uint32_t e = dp | *ip++, r = R(e) | 4; W(e, r); NEXT(4); }   /* set1 2 */
o43: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (b & 4) { ip += t; NEXT(7); } NEXT(5); }   /* bbs 2 */
o44: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a ^ b; NZ(r); A = r & 0xFF; NEXT(3); }   /* eor dp */
o45: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a ^ b; NZ(r); A = r & 0xFF; NEXT(4); }   /* eor abs */
o46: { const uint32_t e = dp | X; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a ^ b; NZ(r); A = r & 0xFF; NEXT(3); }   /* eor ix */
o47: { const uint32_t q = *ip++ + X, e = R(dp | (q & 0xFF)) | R(dp | ((q + 1) & 0xFF)) << 8; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a ^ b; NZ(r); A = r & 0xFF; NEXT(6); }   /* eor idx */
o48: { const uint32_t b = *ip++; const uint32_t a = A; const uint32_t r = a ^ b; NZ(r); A = r & 0xFF; NEXT(2); }   /* eor imm */
o49: { const uint32_t b = R(dp | *ip++), e = dp | *ip++, a = R(e); const uint32_t r = a ^ b; NZ(r); W(e, r); NEXT(6); }   /* eor dp, dp */
o4a: { const uint32_t q = W16AT(ip), e = q & 0x1FFF, n = q >> 13; ip += 2; const uint32_t b = R(e); c &= b >> n & 1; NEXT(4); }
o4b: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t r = b >> 1; c = b & 1; W(e, r); NZ(r); NEXT(4); }   /* lsr dp */
o4c: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); const uint32_t r = b >> 1; c = b & 1; W(e, r); NZ(r); NEXT(5); }   /* lsr abs */
o4d: { PUSH(X); NEXT(4); }
o4e: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); NZ(A - b); W(e, b & ~A); NEXT(6); }   /* tclr1 */
o4f: { const uint32_t t = 0xFF00 | *ip; const uint32_t q = PC + 1; PUSH(q >> 8); PUSH(q); JUMP(t); NEXT(6); }   /* pcall */
o50: { const int t = (int8_t)*ip++; if (!v) { ip += t; NEXT(4); } NEXT(2); }
o51: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffd4)); NEXT(8); }   /* tcall 5 */
o52: { const uint32_t e = dp | *ip++, r = R(e) & 251; W(e, r); NEXT(4); }   /* clr1 2 */
o53: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (!(b & 4)) { ip += t; NEXT(7); } NEXT(5); }   /* bbc 2 */
o54: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a ^ b; NZ(r); A = r & 0xFF; NEXT(4); }   /* eor dpx */
o55: { const uint32_t e = (W16AT(ip) + X) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a ^ b; NZ(r); A = r & 0xFF; NEXT(5); }   /* eor abx */
o56: { const uint32_t e = (W16AT(ip) + Y) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a ^ b; NZ(r); A = r & 0xFF; NEXT(5); }   /* eor aby */
o57: { const uint32_t q = *ip++, e = ((R(dp | q) | R(dp | ((q + 1) & 0xFF)) << 8) + Y) & 0xFFFF; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a ^ b; NZ(r); A = r & 0xFF; NEXT(6); }   /* eor idy */
o58: { const uint32_t b = *ip++, e = dp | *ip++, a = R(e); const uint32_t r = a ^ b; NZ(r); W(e, r); NEXT(5); }   /* eor dp, imm */
o59: { const uint32_t b = R(dp | Y), e = dp | X, a = R(e); const uint32_t r = a ^ b; NZ(r); W(e, r); NEXT(5); }   /* eor (x), (y) */
o5a: { const uint32_t q = *ip++, e = dp | q, e2 = dp | ((q + 1) & 0xFF); const uint32_t w = R(e) | R(e2) << 8; const uint32_t r = (Y << 8 | A) + (w ^ 0xFFFF) + 1; c = r >> 16; nz = ((r) & 0xFFFF ? 1 : 0) | ((r) >> 7 & 0x100); NEXT(4); }   /* cmpw */
o5b: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const uint32_t r = b >> 1; c = b & 1; W(e, r); NZ(r); NEXT(5); }   /* lsr dpx */
o5c: { const uint32_t b = A; const uint32_t r = b >> 1; c = b & 1; A = r & 0xFF; nz = A; NEXT(2); }   /* lsr a */
o5d: { X = A; nz = X; NEXT(2); }
o5e: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); const uint32_t a = Y; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(4); }   /* cmp Y, abs */
o5f: { const uint32_t t = W16AT(ip); JUMP(t); NEXT(3); }   /* jmp */
o60: { c = 0; NEXT(2); }
o61: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffd2)); NEXT(8); }   /* tcall 6 */
o62: { const uint32_t e = dp | *ip++, r = R(e) | 8; W(e, r); NEXT(4); }   /* set1 3 */
o63: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (b & 8) { ip += t; NEXT(7); } NEXT(5); }   /* bbs 3 */
o64: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(3); }   /* cmp dp */
o65: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(4); }   /* cmp abs */
o66: { const uint32_t e = dp | X; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(3); }   /* cmp ix */
o67: { const uint32_t q = *ip++ + X, e = R(dp | (q & 0xFF)) | R(dp | ((q + 1) & 0xFF)) << 8; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(6); }   /* cmp idx */
o68: { const uint32_t b = *ip++; const uint32_t a = A; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(2); }   /* cmp imm */
o69: { const uint32_t b = R(dp | *ip++), e = dp | *ip++, a = R(e); const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(6); }   /* cmp dp, dp */
o6a: { const uint32_t q = W16AT(ip), e = q & 0x1FFF, n = q >> 13; ip += 2; const uint32_t b = R(e); c &= ~(b >> n) & 1; NEXT(4); }
o6b: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t r = b >> 1 | c << 7; c = b & 1; W(e, r); NZ(r); NEXT(4); }   /* ror dp */
o6c: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); const uint32_t r = b >> 1 | c << 7; c = b & 1; W(e, r); NZ(r); NEXT(5); }   /* ror abs */
o6d: { PUSH(Y); NEXT(4); }
o6e: { const uint32_t e = dp | *ip++, r = (R(e) - 1) & 0xFF; W(e, r); const int t = (int8_t)*ip++; if (r) { ip += t; NEXT(7); } NEXT(5); }   /* dbnz dp */
o6f: { uint32_t t = PULL(); t |= PULL() << 8; JUMP(t); NEXT(5); }   /* ret */
o70: { const int t = (int8_t)*ip++; if (v) { ip += t; NEXT(4); } NEXT(2); }
o71: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffd0)); NEXT(8); }   /* tcall 7 */
o72: { const uint32_t e = dp | *ip++, r = R(e) & 247; W(e, r); NEXT(4); }   /* clr1 3 */
o73: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (!(b & 8)) { ip += t; NEXT(7); } NEXT(5); }   /* bbc 3 */
o74: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(4); }   /* cmp dpx */
o75: { const uint32_t e = (W16AT(ip) + X) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(5); }   /* cmp abx */
o76: { const uint32_t e = (W16AT(ip) + Y) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(5); }   /* cmp aby */
o77: { const uint32_t q = *ip++, e = ((R(dp | q) | R(dp | ((q + 1) & 0xFF)) << 8) + Y) & 0xFFFF; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(6); }   /* cmp idy */
o78: { const uint32_t b = *ip++, e = dp | *ip++, a = R(e); const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(5); }   /* cmp dp, imm */
o79: { const uint32_t b = R(dp | Y), e = dp | X, a = R(e); const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(5); }   /* cmp (x), (y) */
o7a: { const uint32_t q = *ip++, e = dp | q, e2 = dp | ((q + 1) & 0xFF); const uint32_t w = R(e) | R(e2) << 8; const uint32_t a = Y << 8 | A, r = a + w; v = ~(a ^ w) & (a ^ r) & 0x8000; h = (a ^ w ^ r) & 0x1000; c = r >> 16; nz = ((r) & 0xFFFF ? 1 : 0) | ((r) >> 7 & 0x100); A = r & 0xFF; Y = r >> 8 & 0xFF; NEXT(5); }   /* addw */
o7b: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const uint32_t r = b >> 1 | c << 7; c = b & 1; W(e, r); NZ(r); NEXT(5); }   /* ror dpx */
o7c: { const uint32_t b = A; const uint32_t r = b >> 1 | c << 7; c = b & 1; A = r & 0xFF; nz = A; NEXT(2); }   /* ror a */
o7d: { A = X; nz = A; NEXT(2); }
o7e: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t a = Y; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(3); }   /* cmp Y, dp */
o7f: { const uint32_t f = PULL(); SETFLAGS(f); uint32_t t = PULL(); t |= PULL() << 8; JUMP(t); NEXT(6); }   /* reti */
o80: { c = 1; NEXT(2); }
o81: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffce)); NEXT(8); }   /* tcall 8 */
o82: { const uint32_t e = dp | *ip++, r = R(e) | 16; W(e, r); NEXT(4); }   /* set1 4 */
o83: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (b & 16) { ip += t; NEXT(7); } NEXT(5); }   /* bbs 4 */
o84: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(3); }   /* adc dp */
o85: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(4); }   /* adc abs */
o86: { const uint32_t e = dp | X; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(3); }   /* adc ix */
o87: { const uint32_t q = *ip++ + X, e = R(dp | (q & 0xFF)) | R(dp | ((q + 1) & 0xFF)) << 8; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(6); }   /* adc idx */
o88: { const uint32_t b = *ip++; const uint32_t a = A; const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(2); }   /* adc imm */
o89: { const uint32_t b = R(dp | *ip++), e = dp | *ip++, a = R(e); const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); W(e, r); NEXT(6); }   /* adc dp, dp */
o8a: { const uint32_t q = W16AT(ip), e = q & 0x1FFF, n = q >> 13; ip += 2; const uint32_t b = R(e); c ^= b >> n & 1; NEXT(5); }
o8b: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t r = b - 1; W(e, r); NZ(r); NEXT(4); }   /* dec dp */
o8c: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); const uint32_t r = b - 1; W(e, r); NZ(r); NEXT(5); }   /* dec abs */
o8d: { const uint32_t b = *ip++; Y = b; nz = b; NEXT(2); }   /* mov Y, imm */
o8e: { const uint32_t f = PULL(); SETFLAGS(f); NEXT(4); }   /* pop psw */
o8f: { const uint32_t b = *ip++, e = dp | *ip++; W(e, b); NEXT(5); }   /* mov dp, imm */
o90: { const int t = (int8_t)*ip++; if (!c) { ip += t; NEXT(4); } NEXT(2); }
o91: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffcc)); NEXT(8); }   /* tcall 9 */
o92: { const uint32_t e = dp | *ip++, r = R(e) & 239; W(e, r); NEXT(4); }   /* clr1 4 */
o93: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (!(b & 16)) { ip += t; NEXT(7); } NEXT(5); }   /* bbc 4 */
o94: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(4); }   /* adc dpx */
o95: { const uint32_t e = (W16AT(ip) + X) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(5); }   /* adc abx */
o96: { const uint32_t e = (W16AT(ip) + Y) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(5); }   /* adc aby */
o97: { const uint32_t q = *ip++, e = ((R(dp | q) | R(dp | ((q + 1) & 0xFF)) << 8) + Y) & 0xFFFF; const uint32_t b = R(e); const uint32_t a = A; const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(6); }   /* adc idy */
o98: { const uint32_t b = *ip++, e = dp | *ip++, a = R(e); const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); W(e, r); NEXT(5); }   /* adc dp, imm */
o99: { const uint32_t b = R(dp | Y), e = dp | X, a = R(e); const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r); W(e, r); NEXT(5); }   /* adc (x), (y) */
o9a: { const uint32_t q = *ip++, e = dp | q, e2 = dp | ((q + 1) & 0xFF); const uint32_t w = R(e) | R(e2) << 8; const uint32_t a = Y << 8 | A, n = w ^ 0xFFFF, r = a + n + 1; v = ~(a ^ n) & (a ^ r) & 0x8000; h = (a ^ n ^ r) & 0x1000; c = r >> 16; nz = ((r) & 0xFFFF ? 1 : 0) | ((r) >> 7 & 0x100); A = r & 0xFF; Y = r >> 8 & 0xFF; NEXT(5); }   /* subw */
o9b: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const uint32_t r = b - 1; W(e, r); NZ(r); NEXT(5); }   /* dec dpx */
o9c: { const uint32_t b = A; const uint32_t r = b - 1; A = r & 0xFF; nz = A; NEXT(2); }   /* dec a */
o9d: { X = SP; nz = X; NEXT(2); }
o9e: { h = (X & 15) <= (Y & 15); uint32_t w = Y << 8 | A; const uint32_t x = X << 9; for (int i = 0; i < 9; i++) { w = (w << 1 | w >> 16) & 0x1FFFF; if (w >= x) w ^= 1; if (w & 1) w = (w - x) & 0x1FFFF; } Y = w >> 9; v = w & 0x100; A = w & 0xFF; nz = A; NEXT(12); }   /* div */
o9f: { A = (A >> 4 | A << 4) & 0xFF; nz = A; NEXT(5); }   /* xcn */
oa0: { s->ib |= PSW_I; NEXT(3); }
oa1: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffca)); NEXT(8); }   /* tcall 10 */
oa2: { const uint32_t e = dp | *ip++, r = R(e) | 32; W(e, r); NEXT(4); }   /* set1 5 */
oa3: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (b & 32) { ip += t; NEXT(7); } NEXT(5); }   /* bbs 5 */
oa4: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t a = A; const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(3); }   /* sbc dp */
oa5: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(4); }   /* sbc abs */
oa6: { const uint32_t e = dp | X; const uint32_t b = R(e); const uint32_t a = A; const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(3); }   /* sbc ix */
oa7: { const uint32_t q = *ip++ + X, e = R(dp | (q & 0xFF)) | R(dp | ((q + 1) & 0xFF)) << 8; const uint32_t b = R(e); const uint32_t a = A; const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(6); }   /* sbc idx */
oa8: { const uint32_t b = *ip++; const uint32_t a = A; const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(2); }   /* sbc imm */
oa9: { const uint32_t b = R(dp | *ip++), e = dp | *ip++, a = R(e); const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r); W(e, r); NEXT(6); }   /* sbc dp, dp */
oaa: { const uint32_t q = W16AT(ip), e = q & 0x1FFF, n = q >> 13; ip += 2; const uint32_t b = R(e); c = b >> n & 1; NEXT(4); }
oab: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); const uint32_t r = b + 1; W(e, r); NZ(r); NEXT(4); }   /* inc dp */
oac: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); const uint32_t r = b + 1; W(e, r); NZ(r); NEXT(5); }   /* inc abs */
oad: { const uint32_t b = *ip++; const uint32_t a = Y; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(2); }   /* cmp Y, imm */
oae: { A = PULL(); NEXT(4); }
oaf: { W(dp | X, A); X = (X + 1) & 0xFF; NEXT(4); }   /* mov (x)+, a */
ob0: { const int t = (int8_t)*ip++; if (c) { ip += t; NEXT(4); } NEXT(2); }
ob1: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffc8)); NEXT(8); }   /* tcall 11 */
ob2: { const uint32_t e = dp | *ip++, r = R(e) & 223; W(e, r); NEXT(4); }   /* clr1 5 */
ob3: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (!(b & 32)) { ip += t; NEXT(7); } NEXT(5); }   /* bbc 5 */
ob4: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const uint32_t a = A; const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(4); }   /* sbc dpx */
ob5: { const uint32_t e = (W16AT(ip) + X) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(5); }   /* sbc abx */
ob6: { const uint32_t e = (W16AT(ip) + Y) & 0xFFFF; ip += 2; const uint32_t b = R(e); const uint32_t a = A; const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(5); }   /* sbc aby */
ob7: { const uint32_t q = *ip++, e = ((R(dp | q) | R(dp | ((q + 1) & 0xFF)) << 8) + Y) & 0xFFFF; const uint32_t b = R(e); const uint32_t a = A; const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r); A = r & 0xFF; NEXT(6); }   /* sbc idy */
ob8: { const uint32_t b = *ip++, e = dp | *ip++, a = R(e); const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r); W(e, r); NEXT(5); }   /* sbc dp, imm */
ob9: { const uint32_t b = R(dp | Y), e = dp | X, a = R(e); const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r); W(e, r); NEXT(5); }   /* sbc (x), (y) */
oba: { const uint32_t q = *ip++, e = dp | q, e2 = dp | ((q + 1) & 0xFF); const uint32_t w = R(e) | R(e2) << 8; A = w & 0xFF; Y = w >> 8; nz = ((w) & 0xFFFF ? 1 : 0) | ((w) >> 7 & 0x100); NEXT(5); }   /* movw ya, dp */
obb: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const uint32_t r = b + 1; W(e, r); NZ(r); NEXT(5); }   /* inc dpx */
obc: { const uint32_t b = A; const uint32_t r = b + 1; A = r & 0xFF; nz = A; NEXT(2); }   /* inc a */
obd: { SP = X; NEXT(2); }   /* mov sp, x */
obe: { if (A > 0x99 || !c) { A = (A - 0x60) & 0xFF; c = 0; } if ((A & 15) > 9 || !h) A = (A - 6) & 0xFF; nz = A; NEXT(3); }   /* das */
obf: { A = R(dp | X); X = (X + 1) & 0xFF; nz = A; NEXT(4); }   /* mov a, (x)+ */
oc0: { s->ib &= ~(uint32_t)PSW_I; NEXT(3); }
oc1: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffc6)); NEXT(8); }   /* tcall 12 */
oc2: { const uint32_t e = dp | *ip++, r = R(e) | 64; W(e, r); NEXT(4); }   /* set1 6 */
oc3: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (b & 64) { ip += t; NEXT(7); } NEXT(5); }   /* bbs 6 */
oc4: { const uint32_t e = dp | *ip++; W(e, A); NEXT(4); }   /* mov dp, A */
oc5: { const uint32_t e = W16AT(ip); ip += 2; W(e, A); NEXT(5); }   /* mov abs, A */
oc6: { const uint32_t e = dp | X; W(e, A); NEXT(4); }   /* mov ix, A */
oc7: { const uint32_t q = *ip++ + X, e = R(dp | (q & 0xFF)) | R(dp | ((q + 1) & 0xFF)) << 8; W(e, A); NEXT(7); }   /* mov idx, A */
oc8: { const uint32_t b = *ip++; const uint32_t a = X; const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r); NEXT(2); }   /* cmp X, imm */
oc9: { const uint32_t e = W16AT(ip); ip += 2; W(e, X); NEXT(5); }   /* mov abs, X */
oca: { const uint32_t q = W16AT(ip), e = q & 0x1FFF, n = q >> 13; ip += 2; const uint32_t b = R(e); W(e, (b & ~(1u << n)) | c << n); NEXT(6); }
ocb: { const uint32_t e = dp | *ip++; W(e, Y); NEXT(4); }   /* mov dp, Y */
occ: { const uint32_t e = W16AT(ip); ip += 2; W(e, Y); NEXT(5); }   /* mov abs, Y */
ocd: { const uint32_t b = *ip++; X = b; nz = b; NEXT(2); }   /* mov X, imm */
oce: { X = PULL(); NEXT(4); }
ocf: { const uint32_t r = Y * A; A = r & 0xFF; Y = r >> 8; nz = Y; NEXT(9); }   /* mul */
od0: { const int t = (int8_t)*ip++; if (!IS_Z) { ip += t; NEXT(4); } NEXT(2); }
od1: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffc4)); NEXT(8); }   /* tcall 13 */
od2: { const uint32_t e = dp | *ip++, r = R(e) & 191; W(e, r); NEXT(4); }   /* clr1 6 */
od3: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (!(b & 64)) { ip += t; NEXT(7); } NEXT(5); }   /* bbc 6 */
od4: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); W(e, A); NEXT(5); }   /* mov dpx, A */
od5: { const uint32_t e = (W16AT(ip) + X) & 0xFFFF; ip += 2; W(e, A); NEXT(6); }   /* mov abx, A */
od6: { const uint32_t e = (W16AT(ip) + Y) & 0xFFFF; ip += 2; W(e, A); NEXT(6); }   /* mov aby, A */
od7: { const uint32_t q = *ip++, e = ((R(dp | q) | R(dp | ((q + 1) & 0xFF)) << 8) + Y) & 0xFFFF; W(e, A); NEXT(7); }   /* mov idy, A */
od8: { const uint32_t e = dp | *ip++; W(e, X); NEXT(4); }   /* mov dp, X */
od9: { const uint32_t e = dp | ((*ip++ + Y) & 0xFF); W(e, X); NEXT(5); }   /* mov dpy, X */
oda: { const uint32_t q = *ip++, e = dp | q, e2 = dp | ((q + 1) & 0xFF); W(e, A); W(e2, Y); NEXT(5); }   /* movw dp, ya */
odb: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); W(e, Y); NEXT(5); }   /* mov dpx, Y */
odc: { Y = (Y - 1) & 0xFF; nz = Y; NEXT(2); }
odd: { A = Y; nz = A; NEXT(2); }
ode: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); const int t = (int8_t)*ip++; if (A != b) { ip += t; NEXT(8); } NEXT(6); }   /* cbne */
odf: { if (A > 0x99 || c) { A = (A + 0x60) & 0xFF; c = 1; } if ((A & 15) > 9 || h) A = (A + 6) & 0xFF; nz = A; NEXT(3); }   /* daa */
oe0: { v = h = 0; NEXT(2); }
oe1: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffc2)); NEXT(8); }   /* tcall 14 */
oe2: { const uint32_t e = dp | *ip++, r = R(e) | 128; W(e, r); NEXT(4); }   /* set1 7 */
oe3: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (b & 128) { ip += t; NEXT(7); } NEXT(5); }   /* bbs 7 */
oe4: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); A = b; nz = b; NEXT(3); }   /* mov A, dp */
oe5: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); A = b; nz = b; NEXT(4); }   /* mov A, abs */
oe6: { const uint32_t e = dp | X; const uint32_t b = R(e); A = b; nz = b; NEXT(3); }   /* mov A, ix */
oe7: { const uint32_t q = *ip++ + X, e = R(dp | (q & 0xFF)) | R(dp | ((q + 1) & 0xFF)) << 8; const uint32_t b = R(e); A = b; nz = b; NEXT(6); }   /* mov A, idx */
oe8: { const uint32_t b = *ip++; A = b; nz = b; NEXT(2); }   /* mov A, imm */
oe9: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); X = b; nz = b; NEXT(4); }   /* mov X, abs */
oea: { const uint32_t q = W16AT(ip), e = q & 0x1FFF, n = q >> 13; ip += 2; const uint32_t b = R(e); W(e, b ^ 1u << n); NEXT(5); }
oeb: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); Y = b; nz = b; NEXT(3); }   /* mov Y, dp */
oec: { const uint32_t e = W16AT(ip); ip += 2; const uint32_t b = R(e); Y = b; nz = b; NEXT(4); }   /* mov Y, abs */
oed: { c ^= 1; NEXT(3); }
oee: { Y = PULL(); NEXT(4); }
oef: { ip--; NEXT(3); }
of0: { const int t = (int8_t)*ip++; if (IS_Z) { ip += t; NEXT(4); } NEXT(2); }
of1: { const uint32_t q = PC; PUSH(q >> 8); PUSH(q); JUMP(W16AT(ram + 0xffc0)); NEXT(8); }   /* tcall 15 */
of2: { const uint32_t e = dp | *ip++, r = R(e) & 127; W(e, r); NEXT(4); }   /* clr1 7 */
of3: { const uint32_t b = R(dp | *ip++); const int t = (int8_t)*ip++; if (!(b & 128)) { ip += t; NEXT(7); } NEXT(5); }   /* bbc 7 */
of4: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); A = b; nz = b; NEXT(4); }   /* mov A, dpx */
of5: { const uint32_t e = (W16AT(ip) + X) & 0xFFFF; ip += 2; const uint32_t b = R(e); A = b; nz = b; NEXT(5); }   /* mov A, abx */
of6: { const uint32_t e = (W16AT(ip) + Y) & 0xFFFF; ip += 2; const uint32_t b = R(e); A = b; nz = b; NEXT(5); }   /* mov A, aby */
of7: { const uint32_t q = *ip++, e = ((R(dp | q) | R(dp | ((q + 1) & 0xFF)) << 8) + Y) & 0xFFFF; const uint32_t b = R(e); A = b; nz = b; NEXT(6); }   /* mov A, idy */
of8: { const uint32_t e = dp | *ip++; const uint32_t b = R(e); X = b; nz = b; NEXT(3); }   /* mov X, dp */
of9: { const uint32_t e = dp | ((*ip++ + Y) & 0xFF); const uint32_t b = R(e); X = b; nz = b; NEXT(4); }   /* mov X, dpy */
ofa: { const uint32_t b = R(dp | *ip++), e = dp | *ip++; W(e, b); NEXT(5); }   /* mov dp, dp */
ofb: { const uint32_t e = dp | ((*ip++ + X) & 0xFF); const uint32_t b = R(e); Y = b; nz = b; NEXT(4); }   /* mov Y, dpx */
ofc: { Y = (Y + 1) & 0xFF; nz = Y; NEXT(2); }
ofd: { Y = A; nz = Y; NEXT(2); }
ofe: { Y = (Y - 1) & 0xFF; const int t = (int8_t)*ip++; if (Y) { ip += t; NEXT(6); } NEXT(4); }   /* dbnz y */
off: { ip--; NEXT(3); }
