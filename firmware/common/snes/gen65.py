#!/usr/bin/env python3
"""Writes w65ops.h: the 65816's 256 instructions as handlers, for one width of A (M8) and of X, Y (X8); with the names
of the hot ones (hot65.txt) w65hot.h: those of all widths, and the table with `cold` for the others"""
import sys

o = []
def op(h, body, note=''): o.append(f"OP({h:02x}) {{ {body} }}" + (f"   /* {note} */" if note else ''))
# address, its bank-0 kind, (fetches, bytes of memory, cycles inside)
DP = '(D + *ip++) & 0xFFFF'
modes = {
 'idx': (0x01, 'const uint32_t e = s->db + RZ16((D + *ip++ + X) & 0xFFFF);', '', (2, 2, 1)),
 'sr':  (0x03, 'const uint32_t e = (S + *ip++) & 0xFFFF;', 'Z', (2, 0, 1)),
 'dp':  (0x05, f'const uint32_t e = {DP};', 'Z', (2, 0, 0)),
 'idl': (0x07, f'uint32_t e = {DP}; e = RZ16(e) | RZ8((e + 2) & 0xFFFF) << 16;', '', (2, 3, 0)),
 'imm': (0x09, None, None, None),
 'abs': (0x0d, 'const uint32_t e = s->db + *(const u16 *)ip; ip += 2;', '', (3, 0, 0)),
 'abl': (0x0f, 'const uint32_t e = *(const u16 *)ip | (uint32_t)ip[2] << 16; ip += 3;', '', (4, 0, 0)),
 'idy': (0x11, f'const uint32_t e = s->db + RZ16({DP}) + Y;', '', (2, 2, 'R')),
 'idp': (0x12, f'const uint32_t e = s->db + RZ16({DP});', '', (2, 2, 0)),
 'isy': (0x13, 'const uint32_t e = s->db + RZ16((S + *ip++) & 0xFFFF) + Y;', '', (2, 2, 2)),
 'dpx': (0x15, 'const uint32_t e = (D + *ip++ + X) & 0xFFFF;', 'Z', (2, 0, 1)),
 'ily': (0x17, f'uint32_t e = {DP}; e = (RZ16(e) | RZ8((e + 2) & 0xFFFF) << 16) + Y;', '', (2, 3, 0)),
 'aby': (0x19, 'const uint32_t e = s->db + *(const u16 *)ip + Y; ip += 2;', '', (3, 0, 'R')),
 'abx': (0x1d, 'const uint32_t e = s->db + *(const u16 *)ip + X; ip += 2;', '', (3, 0, 'R')),
 'alx': (0x1f, 'const uint32_t e = (*(const u16 *)ip | (uint32_t)ip[2] << 16) + X; ip += 3;', '', (4, 0, 0)),
}
def cost(t, w, n=1, write=False, extra=0):
    f, m, i = t
    if i == 'R': i = '1' if write else '!X8'
    i = f'{i} + {extra}' if extra else i
    return f"NEXT(T_({f}, {m} + {n} * (2 - {w}), {i}));"
def rd(k, w): return f'({w} ? R{k}8(e) : R{k}16(e))'
def wr(k, w, v): return f'if ({w}) W{k}8(e, {v}); else W{k}16(e, {v});'
A8 = 'A = (A & 0xFF00) | (r & 0xFF); NZ8(r);'
LOG = lambda c: f'if (M8) {{ const uint32_t r = A {c} b; {A8} }} else {{ A = (A {c} b) & 0xFFFF; nz = A; }}'
ADC = ('if (RARE(s->dec)) { uint32_t o; const uint32_t r = dec_add(M8 ? A & 0xFF : A, b, c, 2 - M8, &o); c = r >> 16; v = o; '
       'if (M8) { ' + A8 + ' } else { A = r & 0xFFFF; nz = A; } } '
       'else if (M8) { const uint32_t a = A & 0xFF, r = a + b + c; v = ~(a ^ b) & (a ^ r) & 0x80; c = r >> 8; ' + A8 + ' } '
       'else { const uint32_t r = A + b + c; v = ~(A ^ b) & (A ^ r) & 0x8000; c = r >> 16; A = r & 0xFFFF; nz = A; }')
SBC = ('if (RARE(s->dec)) { uint32_t o; const uint32_t r = dec_sub(M8 ? A & 0xFF : A, b, c, 2 - M8, &o); c = r >> 16; v = o; '
       'if (M8) { ' + A8 + ' } else { A = r & 0xFFFF; nz = A; } } '
       'else if (M8) { const uint32_t a = A & 0xFF, n = b ^ 0xFF, r = a + n + c; v = ~(a ^ n) & (a ^ r) & 0x80; c = r >> 8; ' + A8 + ' } '
       'else { const uint32_t n = b ^ 0xFFFF, r = A + n + c; v = ~(A ^ n) & (A ^ r) & 0x8000; c = r >> 16; A = r & 0xFFFF; nz = A; }')
def CMP(reg, w): return (f'if ({w}) {{ const uint32_t r = ({reg} & 0xFF) + (b ^ 0xFF) + 1; c = r >> 8; NZ8(r); }} '
       f'else {{ const uint32_t r = {reg} + (b ^ 0xFFFF) + 1; c = r >> 16; NZ16(r); }}')
LDA = 'if (M8) { A = (A & 0xFF00) | b; NZ8(b); } else { A = b; nz = b; }'
def LDI(reg): return f'{reg} = b; if (X8) NZ8(b); else nz = b;'
IMM = lambda w: f'const uint32_t b = {w} ? *ip : *(const u16 *)ip; ip += 2 - {w};'
for name, base, f in (('ora', 0x00, LOG('|')), ('and', 0x20, LOG('&')), ('eor', 0x40, LOG('^')), ('adc', 0x60, ADC), ('sta', 0x80, None), ('lda', 0xa0, LDA), ('cmp', 0xc0, CMP('A', 'M8')), ('sbc', 0xe0, SBC)):
    for m, (off, ea, k, t) in modes.items():
        if m == 'imm':
            if f: op(base + off, f'{IMM("M8")} {f} NEXT(T_(3 - M8, 0, 0));', name + ' imm')
        elif f: op(base + off, f'{ea} const uint32_t b = {rd(k, "M8")}; {f} {cost(t, "M8")}', f'{name} {m}')
        else: op(base + off, f'{ea} {wr(k, "M8", "A")} {cost(t, "M8", write=True)}', f'{name} {m}')
dpy = ('', 'const uint32_t e = (D + *ip++ + Y) & 0xFFFF;', 'Z', (2, 0, 1))
for h, m, body in ((0xa2, 'imm', LDI('X')), (0xa6, 'dp', LDI('X')), (0xae, 'abs', LDI('X')), (0xb6, 'dpy', LDI('X')), (0xbe, 'aby', LDI('X')),
                   (0xa0, 'imm', LDI('Y')), (0xa4, 'dp', LDI('Y')), (0xac, 'abs', LDI('Y')), (0xb4, 'dpx', LDI('Y')), (0xbc, 'abx', LDI('Y')),
                   (0xe0, 'imm', CMP('X', 'X8')), (0xe4, 'dp', CMP('X', 'X8')), (0xec, 'abs', CMP('X', 'X8')),
                   (0xc0, 'imm', CMP('Y', 'X8')), (0xc4, 'dp', CMP('Y', 'X8')), (0xcc, 'abs', CMP('Y', 'X8'))):
    if m == 'imm': op(h, f'{IMM("X8")} {body} NEXT(T_(3 - X8, 0, 0));'); continue
    _, ea, k, t = dpy if m == 'dpy' else modes[m]
    op(h, f'{ea} const uint32_t b = {rd(k, "X8")}; {body} {cost(t, "X8")}')
for h, m, reg in ((0x86, 'dp', 'X'), (0x8e, 'abs', 'X'), (0x96, 'dpy', 'X'), (0x84, 'dp', 'Y'), (0x8c, 'abs', 'Y'), (0x94, 'dpx', 'Y')):
    _, ea, k, t = dpy if m == 'dpy' else modes[m]
    op(h, f'{ea} {wr(k, "X8", reg)} {cost(t, "X8")}')
for h, m in ((0x64, 'dp'), (0x74, 'dpx'), (0x9c, 'abs'), (0x9e, 'abx')):
    _, ea, k, t = modes[m]
    op(h, f'{ea} {wr(k, "M8", "0")} {cost(t, "M8", write=True)}', 'stz')
BIT = 'if (M8) { nz = ((A & b & 0xFF) != 0) | (b & 0x80) << 9; v = b & 0x40; } else { nz = ((A & b) != 0) | (b & 0x8000) << 1; v = b & 0x4000; }'
for h, m in ((0x24, 'dp'), (0x2c, 'abs'), (0x34, 'dpx'), (0x3c, 'abx')):
    _, ea, k, t = modes[m]
    op(h, f'{ea} const uint32_t b = {rd(k, "M8")}; {BIT} {cost(t, "M8")}', 'bit')
op(0x89, f'{IMM("M8")} nz = (nz & 0x18000 ? 0x10000 : 0) | ((A & b & (M8 ? 0xFF : 0xFFFF)) != 0); NEXT(T_(3 - M8, 0, 0));', 'bit imm')
SH = {'asl': 'c = b >> (M8 ? 7 : 15); const uint32_t r = b << 1;', 'rol': 'const uint32_t r = b << 1 | c; c = b >> (M8 ? 7 : 15);',
      'lsr': 'c = b & 1; const uint32_t r = b >> 1;', 'ror': 'const uint32_t r = b >> 1 | c << (M8 ? 7 : 15); c = b & 1;',
      'inc': 'const uint32_t r = b + 1;', 'dec': 'const uint32_t r = b - 1;'}
for name, base, acc in (('asl', 0x00, 0x0a), ('rol', 0x20, 0x2a), ('lsr', 0x40, 0x4a), ('ror', 0x60, 0x6a), ('dec', 0xc0, 0x3a), ('inc', 0xe0, 0x1a)):
    for off, m in ((0x06, 'dp'), (0x0e, 'abs'), (0x16, 'dpx'), (0x1e, 'abx')):
        _, ea, k, t = modes[m]
        op(base + off, f'{ea} const uint32_t b = {rd(k, "M8")}; {SH[name]} {wr(k, "M8", "r")} if (M8) NZ8(r); else NZ16(r); {cost(t, "M8", 2, True, 1)}', f'{name} {m}')
    op(acc, f'const uint32_t b = M8 ? A & 0xFF : A; {SH[name]} if (M8) {{ {A8} }} else {{ A = r & 0xFFFF; nz = A; }} NEXT(T_(1, 0, 1));', name)
for h, m, e in ((0x04, 'dp', 'b | A'), (0x0c, 'abs', 'b | A'), (0x14, 'dp', 'b & ~A'), (0x1c, 'abs', 'b & ~A')):
    _, ea, k, t = modes[m]
    op(h, f'{ea} const uint32_t b = {rd(k, "M8")}; nz = (nz & 0x18000 ? 0x10000 : 0) | ((A & b) != 0); {wr(k, "M8", e)} {cost(t, "M8", 2, True, 1)}', 'tsb, trb')
for h, cond in ((0x10, '!IS_N'), (0x30, 'IS_N'), (0x50, '!v'), (0x70, 'v'), (0x90, '!c'), (0xb0, 'c'), (0xd0, '!IS_Z')):
    op(h, f'const int o = (int8_t)*ip++; if ({cond}) {{ ip += o; NEXT(T_(2, 0, 1)); }} NEXT(T_(2, 0, 0));')
# LDA dp, BEQ back to it: nothing but an interrupt can change it (and one between the two may just have: so look again)
op(0xf0, 'const int o = (int8_t)*ip++; if (IS_Z) { ip += o; if (o == -4 && *ip == 0xA5 && !(M8 ? RZ8((D + ip[1]) & 0xFFFF) : RZ16((D + ip[1]) & 0xFFFF))) { s->idle += (uint32_t)cyc; cyc = 0; goto out; } NEXT(T_(2, 0, 1)); } NEXT(T_(2, 0, 0));', 'beq')
op(0x80, 'const int o = (int8_t)*ip++; ip += o; NEXT(T_(2, 0, 1));', 'bra')
op(0x82, 'const int o = (int16_t)*(const u16 *)ip; JUMP(s->k | ((PC + 2 + (uint32_t)o) & 0xFFFF)); NEXT(T_(3, 0, 1));', 'brl')
op(0x4c, 'const uint32_t t = s->k | *(const u16 *)ip; JUMP(t); NEXT(T_(3, 0, 0));', 'jmp')
op(0x5c, 'const uint32_t t = *(const u16 *)ip; s->k = (uint32_t)ip[2] << 16; JUMP(s->k | t); NEXT(T_(4, 0, 0));', 'jml')
op(0x6c, 'const uint32_t t = RZ16(*(const u16 *)ip); JUMP(s->k | t); NEXT(T_(3, 2, 0));', 'jmp ind')
op(0x7c, 'const uint32_t t = R16(s->k | ((*(const u16 *)ip + X) & 0xFFFF)); JUMP(s->k | t); NEXT(T_(5, 0, 1));', 'jmp iax')
op(0xdc, 'const uint32_t e = *(const u16 *)ip, t = RZ16(e); s->k = (uint32_t)RZ8((e + 2) & 0xFFFF) << 16; JUMP(s->k | t); NEXT(T_(3, 3, 0));', 'jml ind')
op(0x20, 'const uint32_t t = s->k | *(const u16 *)ip; PUSH16(PC + 1); JUMP(t); NEXT(T_(3, 2, 1));', 'jsr')
op(0x22, 'const uint32_t t = *(const u16 *)ip, k = (uint32_t)ip[2] << 16; PUSH8(s->k >> 16); PUSH16(PC + 2); s->k = k; JUMP(k | t); NEXT(T_(4, 3, 1));', 'jsl')
op(0xfc, 'PUSH16(PC + 1); const uint32_t t = R16(s->k | ((*(const u16 *)ip + X) & 0xFFFF)); JUMP(s->k | t); NEXT(T_(5, 2, 1));', 'jsr iax')
op(0x60, 'const uint32_t t = (PULL16() + 1) & 0xFFFF; JUMP(s->k | t); NEXT(T_(1, 2, 3));', 'rts')
op(0x6b, 'const uint32_t t = (PULL16() + 1) & 0xFFFF; s->k = (uint32_t)PULL8() << 16; JUMP(s->k | t); NEXT(T_(1, 3, 2));', 'rtl')
op(0x40, 'const uint32_t f = PULL8(); SETFLAGS(f); const uint32_t t = PULL16(); s->k = (uint32_t)PULL8() << 16; JUMP(s->k | t); NEXT_I(T_(1, 4, 2));', 'rti')
for h, vec in ((0x00, 0xffe6), (0x02, 0xffe4)):
    op(h, f'const uint32_t f = FLAGS(); PUSH8(s->k >> 16); PUSH16(PC + 1); PUSH8(f); s->p |= W65_I; s->dec = 0; s->k = 0; const uint32_t t = R16({vec:#x}); JUMP(t); NEXT(T_(2, 6, 0));', 'brk, cop')
for h, b in ((0x18, 'c = 0;'), (0x38, 'c = 1;'), (0xb8, 'v = 0;'), (0xd8, 's->dec = 0;'), (0xf8, 's->dec = W65_D;'), (0x78, 's->p |= W65_I;'), (0xea, ''),
    (0xaa, 'X = X8 ? A & 0xFF : A; if (X8) NZ8(X); else nz = X;'), (0xa8, 'Y = X8 ? A & 0xFF : A; if (X8) NZ8(Y); else nz = Y;'),
    (0x8a, 'if (M8) { A = (A & 0xFF00) | (X & 0xFF); NZ8(X); } else { A = X; nz = A; }'), (0x98, 'if (M8) { A = (A & 0xFF00) | (Y & 0xFF); NZ8(Y); } else { A = Y; nz = A; }'),
    (0x9b, 'Y = X; if (X8) NZ8(Y); else nz = Y;'), (0xbb, 'X = Y; if (X8) NZ8(X); else nz = X;'), (0xba, 'X = X8 ? S & 0xFF : S & 0xFFFF; if (X8) NZ8(X); else nz = X;'),
    (0x9a, 'S = X;'), (0x1b, 'S = A;'), (0x3b, 'A = S & 0xFFFF; nz = A;'), (0x5b, 'D = A; nz = D;'), (0x7b, 'A = D; nz = A;'),
    *[(h, f'{r} = ({r} {s} 1) & (X8 ? 0xFF : 0xFFFF); if (X8) NZ8({r}); else nz = {r};') for h, r, s in ((0xe8, 'X', '+'), (0xca, 'X', '-'), (0xc8, 'Y', '+'), (0x88, 'Y', '-'))]):
    op(h, f'{b} NEXT(T_(1, 0, 1));')
op(0x58, 's->p &= ~(uint32_t)W65_I; NEXT_I(T_(1, 0, 1));', 'cli')
op(0xeb, 'A = (A >> 8 | A << 8) & 0xFFFF; NZ8(A); NEXT(T_(1, 0, 2));', 'xba')
op(0xfb, 'const uint32_t t = c; c = s->e; s->e = t; if (t) { const uint32_t f = FLAGS() | W65_M | W65_X; SETFLAGS(f); S = 0x100 | (S & 0xFF); } NEXT(T_(1, 0, 1));', 'xce')
op(0xc2, 'const uint32_t f = FLAGS() & ~(uint32_t)*ip++; SETFLAGS(f); NEXT_I(T_(2, 0, 1));', 'rep')
op(0xe2, 'const uint32_t f = FLAGS() | *ip++; SETFLAGS(f); NEXT(T_(2, 0, 1));', 'sep')
op(0x08, 'const uint32_t f = FLAGS(); PUSH8(f); NEXT(T_(1, 1, 1));', 'php')
op(0x28, 'const uint32_t f = PULL8(); SETFLAGS(f); NEXT_I(T_(1, 1, 2));', 'plp')
for h, r, w in ((0x48, 'A', 'M8'), (0xda, 'X', 'X8'), (0x5a, 'Y', 'X8')):
    op(h, f'if ({w}) PUSH8({r}); else PUSH16({r}); NEXT(T_(1, 2 - {w}, 1));')
op(0x68, 'const uint32_t b = M8 ? PULL8() : PULL16(); ' + LDA + ' NEXT(T_(1, 2 - M8, 2));', 'pla')
for h, r in ((0xfa, 'X'), (0x7a, 'Y')): op(h, f'const uint32_t b = X8 ? PULL8() : PULL16(); {LDI(r)} NEXT(T_(1, 2 - X8, 2));')
op(0x8b, 'PUSH8(s->db >> 16); NEXT(T_(1, 1, 1));', 'phb')
op(0x4b, 'PUSH8(s->k >> 16); NEXT(T_(1, 1, 1));', 'phk')
op(0xab, 'const uint32_t b = PULL8(); s->db = b << 16; NZ8(b); NEXT(T_(1, 1, 2));', 'plb')
op(0x0b, 'PUSH16(D); NEXT(T_(1, 2, 1));', 'phd')
op(0x2b, 'D = PULL16(); nz = D; NEXT(T_(1, 2, 2));', 'pld')
op(0xf4, 'const uint32_t b = *(const u16 *)ip; ip += 2; PUSH16(b); NEXT(T_(3, 2, 0));', 'pea')
op(0xd4, f'const uint32_t b = RZ16({DP}); PUSH16(b); NEXT(T_(2, 4, 0));', 'pei')
op(0x62, 'const uint32_t b = PC + 2 + *(const u16 *)ip; ip += 2; PUSH16(b); NEXT(T_(3, 2, 1));', 'per')
for h, s in ((0x54, '+'), (0x44, '-')):
    op(h, f'const uint32_t to = (uint32_t)ip[0] << 16, from = (uint32_t)ip[1] << 16, b = R8(from | X); s->db = to; W8(to | Y, b); X = (X {s} 1) & (X8 ? 0xFF : 0xFFFF); '
          f'Y = (Y {s} 1) & (X8 ? 0xFF : 0xFFFF); if (A) ip--; else ip += 2; A = (A - 1) & 0xFFFF; NEXT(T_(3, 2, 2));', 'mvn, mvp')
op(0xcb, 's->waiting = 1; cyc = 0; goto out;', 'wai')
op(0xdb, 'ip--; cyc = 0; goto out;', 'stp')
op(0x42, 'ip++; NEXT(T_(2, 0, 0));', 'wdm')
seen = [l[3:5] for l in o]
assert sorted(seen) == [f'{i:02x}' for i in range(256)], (set(f'{i:02x}' for i in range(256)) - set(seen), [x for x in seen if seen.count(x) > 1])
if len(sys.argv) > 1:
    hot, by = set(open(sys.argv[1]).read().split()), {l[3:5]: l for l in o}
    print('/* The 65816\'s often used instructions (w65.c); written by gen65.py */\n#ifdef W65_TABLE\n{')
    for m in ('ww', 'wb', 'bw', 'bb'):
        print('{ ' + ', '.join(f'&&{m}_{i:02x}' if f'{m}_{i:02x}' in hot else '&&cold' for i in range(256)) + ' },')
    print('}\n#else')
    for n, m in enumerate(('ww', 'wb', 'bw', 'bb')):
        print(f'#undef M8\n#undef X8\n#define M8 {n >> 1}\n#define X8 {n & 1}')
        for i in range(256):
            if f'{m}_{i:02x}' in hot: print(by[f'{i:02x}'].replace(f'OP({i:02x})', f'{m}_{i:02x}:', 1))
    print('#endif')
    sys.exit()
print('/* The 65816\'s instructions for one width (w65.c); written by gen65.py */')
print('\n'.join(sorted(o)))
