#!/usr/bin/env python3
"""Writes spcops.h: the SPC700's 256 instructions as handlers; with the hot ones (hotspc.txt) spchot.h, as gen65.py"""
import sys

o = {}
def op(h, body, note=''):
    assert h not in o, hex(h)
    o[h] = f"o{h:02x}: {{ {body} }}" + (f"   /* {note} */" if note else '')
DPB = 'dp | *ip++'
EA = {   # address, cycles of a read
 'dp': ('const uint32_t e = dp | *ip++;', 3), 'abs': ('const uint32_t e = W16AT(ip); ip += 2;', 4), 'ix': ('const uint32_t e = dp | X;', 3),
 'idx': ('const uint32_t q = *ip++ + X, e = R(dp | (q & 0xFF)) | R(dp | ((q + 1) & 0xFF)) << 8;', 6),
 'dpx': ('const uint32_t e = dp | ((*ip++ + X) & 0xFF);', 4), 'dpy': ('const uint32_t e = dp | ((*ip++ + Y) & 0xFF);', 4),
 'abx': ('const uint32_t e = (W16AT(ip) + X) & 0xFFFF; ip += 2;', 5), 'aby': ('const uint32_t e = (W16AT(ip) + Y) & 0xFFFF; ip += 2;', 5),
 'idy': ('const uint32_t q = *ip++, e = ((R(dp | q) | R(dp | ((q + 1) & 0xFF)) << 8) + Y) & 0xFFFF;', 6)}
RD = {m: (ea + ' const uint32_t b = R(e);', n) for m, (ea, n) in EA.items()}
RD['imm'] = ('const uint32_t b = *ip++;', 2)
ALU = {
 'or': ('const uint32_t r = a | b; NZ(r);', 1), 'and': ('const uint32_t r = a & b; NZ(r);', 1), 'eor': ('const uint32_t r = a ^ b; NZ(r);', 1),
 'cmp': ('const uint32_t r = a + (b ^ 0xFF) + 1; c = r >> 8; NZ(r);', 0),
 'adc': ('const uint32_t r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; h = (a ^ b ^ r) & 0x10; c = r >> 8; NZ(r);', 1),
 'sbc': ('const uint32_t n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; h = (a ^ n ^ r) & 0x10; c = r >> 8; NZ(r);', 1)}
for name, base in (('or', 0x04), ('and', 0x24), ('eor', 0x44), ('cmp', 0x64), ('adc', 0x84), ('sbc', 0xa4)):
    f, keep = ALU[name]
    for off, m in ((0, 'dp'), (1, 'abs'), (2, 'ix'), (3, 'idx'), (4, 'imm'), (0x10, 'dpx'), (0x11, 'abx'), (0x12, 'aby'), (0x13, 'idy')):
        rd, n = RD[m]
        op(base + off, f'{rd} const uint32_t a = A; {f} {"A = r & 0xFF; " if keep else ""}NEXT({n});', f'{name} {m}')
    W = 'W(e, r); ' if keep else ''
    op(base + 5, f'const uint32_t b = R({DPB}), e = {DPB}, a = R(e); {f} {W}NEXT(6);', name + ' dp, dp')
    op(base + 0x14, f'const uint32_t b = *ip++, e = {DPB}, a = R(e); {f} {W}NEXT(5);', name + ' dp, imm')
    op(base + 0x15, f'const uint32_t b = R(dp | Y), e = dp | X, a = R(e); {f} {W}NEXT(5);', name + ' (x), (y)')
for r, l in (('A', ((0xe4, 'dp'), (0xe5, 'abs'), (0xe6, 'ix'), (0xe7, 'idx'), (0xe8, 'imm'), (0xf4, 'dpx'), (0xf5, 'abx'), (0xf6, 'aby'), (0xf7, 'idy'))),
             ('X', ((0xcd, 'imm'), (0xf8, 'dp'), (0xf9, 'dpy'), (0xe9, 'abs'))), ('Y', ((0x8d, 'imm'), (0xeb, 'dp'), (0xfb, 'dpx'), (0xec, 'abs')))):
    for h, m in l: op(h, f'{RD[m][0]} {r} = b; nz = b; NEXT({RD[m][1]});', f'mov {r}, {m}')
for r, l in (('A', ((0xc4, 'dp'), (0xc5, 'abs'), (0xc6, 'ix'), (0xc7, 'idx'), (0xd4, 'dpx'), (0xd5, 'abx'), (0xd6, 'aby'), (0xd7, 'idy'))),
             ('X', ((0xd8, 'dp'), (0xd9, 'dpy'), (0xc9, 'abs'))), ('Y', ((0xcb, 'dp'), (0xdb, 'dpx'), (0xcc, 'abs')))):
    for h, m in l: op(h, f'{EA[m][0]} W(e, {r}); NEXT({EA[m][1] + 1});', f'mov {m}, {r}')
op(0xbf, 'A = R(dp | X); X = (X + 1) & 0xFF; nz = A; NEXT(4);', 'mov a, (x)+')
op(0xaf, 'W(dp | X, A); X = (X + 1) & 0xFF; NEXT(4);', 'mov (x)+, a')
for r, l in (('X', ((0xc8, 'imm'), (0x3e, 'dp'), (0x1e, 'abs'))), ('Y', ((0xad, 'imm'), (0x7e, 'dp'), (0x5e, 'abs')))):
    for h, m in l: op(h, f'{RD[m][0]} const uint32_t a = {r}; {ALU["cmp"][0]} NEXT({RD[m][1]});', f'cmp {r}, {m}')
SH = {'asl': 'const uint32_t r = b << 1; c = b >> 7;', 'rol': 'const uint32_t r = b << 1 | c; c = b >> 7;', 'lsr': 'const uint32_t r = b >> 1; c = b & 1;',
      'ror': 'const uint32_t r = b >> 1 | c << 7; c = b & 1;', 'dec': 'const uint32_t r = b - 1;', 'inc': 'const uint32_t r = b + 1;'}
for name, base in (('asl', 0x0b), ('rol', 0x2b), ('lsr', 0x4b), ('ror', 0x6b), ('dec', 0x8b), ('inc', 0xab)):
    for off, m in ((0, 'dp'), (1, 'abs'), (0x10, 'dpx')): op(base + off, f'{RD[m][0]} {SH[name]} W(e, r); NZ(r); NEXT({RD[m][1] + 1});', f'{name} {m}')
    op(base + 0x11, f'const uint32_t b = A; {SH[name]} A = r & 0xFF; nz = A; NEXT(2);', f'{name} a')
for h, r, s in ((0x1d, 'X', '-'), (0x3d, 'X', '+'), (0xdc, 'Y', '-'), (0xfc, 'Y', '+')): op(h, f'{r} = ({r} {s} 1) & 0xFF; nz = {r}; NEXT(2);')
WEA = 'const uint32_t q = *ip++, e = dp | q, e2 = dp | ((q + 1) & 0xFF);'
RW = WEA + ' const uint32_t w = R(e) | R(e2) << 8;'
NZ16 = lambda x: f'nz = (({x}) & 0xFFFF ? 1 : 0) | (({x}) >> 7 & 0x100);'
for h, s in ((0x1a, '-'), (0x3a, '+')): op(h, f'{RW} const uint32_t r = w {s} 1; W(e, r & 0xFF); W(e2, r >> 8 & 0xFF); {NZ16("r")} NEXT(6);', 'decw, incw')
op(0x5a, f'{RW} const uint32_t r = (Y << 8 | A) + (w ^ 0xFFFF) + 1; c = r >> 16; {NZ16("r")} NEXT(4);', 'cmpw')
op(0x7a, f'{RW} const uint32_t a = Y << 8 | A, r = a + w; v = ~(a ^ w) & (a ^ r) & 0x8000; h = (a ^ w ^ r) & 0x1000; c = r >> 16; {NZ16("r")} A = r & 0xFF; Y = r >> 8 & 0xFF; NEXT(5);', 'addw')
op(0x9a, f'{RW} const uint32_t a = Y << 8 | A, n = w ^ 0xFFFF, r = a + n + 1; v = ~(a ^ n) & (a ^ r) & 0x8000; h = (a ^ n ^ r) & 0x1000; c = r >> 16; {NZ16("r")} A = r & 0xFF; Y = r >> 8 & 0xFF; NEXT(5);', 'subw')
op(0xba, f'{RW} A = w & 0xFF; Y = w >> 8; {NZ16("w")} NEXT(5);', 'movw ya, dp')
op(0xda, f'{WEA} W(e, A); W(e2, Y); NEXT(5);', 'movw dp, ya')
op(0x8f, f'const uint32_t b = *ip++, e = {DPB}; W(e, b); NEXT(5);', 'mov dp, imm')
op(0xfa, f'const uint32_t b = R({DPB}), e = {DPB}; W(e, b); NEXT(5);', 'mov dp, dp')
for i in range(8):
    op(0x02 | i << 5, f'const uint32_t e = {DPB}, r = R(e) | {1 << i}; W(e, r); NEXT(4);', f'set1 {i}')
    op(0x12 | i << 5, f'const uint32_t e = {DPB}, r = R(e) & {0xFF ^ 1 << i}; W(e, r); NEXT(4);', f'clr1 {i}')
    op(0x03 | i << 5, f'const uint32_t b = R({DPB}); const int t = (int8_t)*ip++; if (b & {1 << i}) {{ ip += t; NEXT(7); }} NEXT(5);', f'bbs {i}')
    op(0x13 | i << 5, f'const uint32_t b = R({DPB}); const int t = (int8_t)*ip++; if (!(b & {1 << i})) {{ ip += t; NEXT(7); }} NEXT(5);', f'bbc {i}')
BIT = 'const uint32_t q = W16AT(ip), e = q & 0x1FFF, n = q >> 13; ip += 2; const uint32_t b = R(e);'
for h, f, n in ((0x0a, 'c |= b >> n & 1;', 5), (0x2a, 'c |= ~(b >> n) & 1;', 5), (0x4a, 'c &= b >> n & 1;', 4), (0x6a, 'c &= ~(b >> n) & 1;', 4), (0x8a, 'c ^= b >> n & 1;', 5),
                (0xaa, 'c = b >> n & 1;', 4), (0xca, 'W(e, (b & ~(1u << n)) | c << n);', 6), (0xea, 'W(e, b ^ 1u << n);', 5)): op(h, f'{BIT} {f} NEXT({n});')
op(0x0e, f'{RD["abs"][0]} NZ(A - b); W(e, b | A); NEXT(6);', 'tset1')
op(0x4e, f'{RD["abs"][0]} NZ(A - b); W(e, b & ~A); NEXT(6);', 'tclr1')
for h, cond in ((0x10, '!IS_N'), (0x30, 'IS_N'), (0x50, '!v'), (0x70, 'v'), (0x90, '!c'), (0xb0, 'c'), (0xd0, '!IS_Z'), (0xf0, 'IS_Z')):
    op(h, f'const int t = (int8_t)*ip++; if ({cond}) {{ ip += t; NEXT(4); }} NEXT(2);')
op(0x2f, 'const int t = (int8_t)*ip++; ip += t; NEXT(4);', 'bra')
for h, m, n in ((0x2e, 'dp', 5), (0xde, 'dpx', 6)): op(h, f'{RD[m][0]} const int t = (int8_t)*ip++; if (A != b) {{ ip += t; NEXT({n + 2}); }} NEXT({n});', 'cbne')
op(0x6e, f'const uint32_t e = {DPB}, r = (R(e) - 1) & 0xFF; W(e, r); const int t = (int8_t)*ip++; if (r) {{ ip += t; NEXT(7); }} NEXT(5);', 'dbnz dp')
op(0xfe, 'Y = (Y - 1) & 0xFF; const int t = (int8_t)*ip++; if (Y) { ip += t; NEXT(6); } NEXT(4);', 'dbnz y')
op(0x0d, 'const uint32_t f = FLAGS(); PUSH(f); NEXT(4);', 'push psw')
op(0x8e, 'const uint32_t f = PULL(); SETFLAGS(f); NEXT(4);', 'pop psw')
for h, r in ((0x2d, 'A'), (0x4d, 'X'), (0x6d, 'Y')): op(h, f'PUSH({r}); NEXT(4);')
for h, r in ((0xae, 'A'), (0xce, 'X'), (0xee, 'Y')): op(h, f'{r} = PULL(); NEXT(4);')
CALL = 'const uint32_t q = PC{}; PUSH(q >> 8); PUSH(q); '
op(0x3f, 'const uint32_t t = W16AT(ip); ' + CALL.format(' + 2') + 'JUMP(t); NEXT(8);', 'call')
op(0x4f, 'const uint32_t t = 0xFF00 | *ip; ' + CALL.format(' + 1') + 'JUMP(t); NEXT(6);', 'pcall')
for i in range(1, 16): op(i << 4 | 1, CALL.format('') + f'JUMP(W16AT(ram + {0xffde - 2 * i:#x})); NEXT(8);', f'tcall {i}')
op(0x01, CALL.format('') + 'JUMP(W16AT(ram + 0xffde)); NEXT(8);', 'tcall 0')
op(0x0f, CALL.format('') + 'const uint32_t f = FLAGS(); PUSH(f); s->ib = PSW_B; JUMP(W16AT(ram + 0xffde)); NEXT(8);', 'brk')
RET = 'uint32_t t = PULL(); t |= PULL() << 8; JUMP(t);'
op(0x6f, f'{RET} NEXT(5);', 'ret')
op(0x7f, f'const uint32_t f = PULL(); SETFLAGS(f); {RET} NEXT(6);', 'reti')
op(0x5f, 'const uint32_t t = W16AT(ip); JUMP(t); NEXT(3);', 'jmp')
op(0x1f, 'const uint32_t e = (W16AT(ip) + X) & 0xFFFF; JUMP(W16AT(ram + e)); NEXT(6);', 'jmp (abs + x)')
for h, a, b in ((0x5d, 'X', 'A'), (0x7d, 'A', 'X'), (0xdd, 'A', 'Y'), (0xfd, 'Y', 'A'), (0x9d, 'X', 'SP')): op(h, f'{a} = {b}; nz = {a}; NEXT(2);')
op(0xbd, 'SP = X; NEXT(2);', 'mov sp, x')
op(0xcf, 'const uint32_t r = Y * A; A = r & 0xFF; Y = r >> 8; nz = Y; NEXT(9);', 'mul')
op(0x9e, 'h = (X & 15) <= (Y & 15); uint32_t w = Y << 8 | A; const uint32_t x = X << 9; for (int i = 0; i < 9; i++) { w = (w << 1 | w >> 16) & 0x1FFFF; if (w >= x) w ^= 1; if (w & 1) w = (w - x) & 0x1FFFF; } '
         'Y = w >> 9; v = w & 0x100; A = w & 0xFF; nz = A; NEXT(12);', 'div')
op(0xbe, 'if (A > 0x99 || !c) { A = (A - 0x60) & 0xFF; c = 0; } if ((A & 15) > 9 || !h) A = (A - 6) & 0xFF; nz = A; NEXT(3);', 'das')
op(0xdf, 'if (A > 0x99 || c) { A = (A + 0x60) & 0xFF; c = 1; } if ((A & 15) > 9 || h) A = (A + 6) & 0xFF; nz = A; NEXT(3);', 'daa')
op(0x9f, 'A = (A >> 4 | A << 4) & 0xFF; nz = A; NEXT(5);', 'xcn')
for h, f, n in ((0x00, '', 2), (0x20, 'dp = 0;', 2), (0x40, 'dp = 0x100;', 2), (0x60, 'c = 0;', 2), (0x80, 'c = 1;', 2), (0xe0, 'v = h = 0;', 2), (0xed, 'c ^= 1;', 3),
                (0xa0, 's->ib |= PSW_I;', 3), (0xc0, 's->ib &= ~(uint32_t)PSW_I;', 3), (0xef, 'ip--;', 3), (0xff, 'ip--;', 3)): op(h, f'{f} NEXT({n});')
assert len(o) == 256, [hex(i) for i in range(256) if i not in o]
if len(sys.argv) > 1:
    hot = {int(w, 16) for w in open(sys.argv[1]).read().split()}
    print("/* The SPC700's often used instructions (spc.c); written by genspc.py */\n#ifdef SPC_TABLE")
    print('{ ' + ', '.join(f'&&o{i:02x}' if i in hot else '&&cold' for i in range(256)) + ' }\n#else')
    print('\n'.join(o[i] for i in sorted(hot)) + '\n#endif')
    sys.exit()
print("/* The SPC700's instructions (spc.c); written by genspc.py */")
print('\n'.join(o[i] for i in range(256)))
