#!/usr/bin/env python3
"""Plays the start of a game's first stage in VICE, frame by frame, and records what is on the screen.
  capture.py "GIANA SISTERS.D64"
Writes to build/orbit-game (game data, not in the repo): g.mem (the C64's memory: the sprites), cap.json
(the scenes for the stills), film.json and film.raw (every frame of the run: what shapes.js draws from,
and the original picture). Needs the VICE of firmware/sid-bridge (make vice). Takes a few minutes."""
import json, shutil, sys
from vmon import *

# The Great Giana Sisters: screen at $C800, sprites at $C000 + 64 n, the level's fine scroll in $0404;
# the raster interrupt at $1249 comes once a frame, at line 65. What a frame shows isn't there at one
# moment, as the game moves things ahead of the beam: so each row of characters is read at the line where
# the VIC-II reads it, as VICE does for the clock (taken all at 65, the level jumped to and fro every
# fourth frame)
DIR=ROOT+'/build/orbit-game/'; SNAP=DIR+'start.vsf'; IRQ=0x1249
class Giana(Vice):
    bp=None
    def start(s):   # (a breakpoint set before a snapshot is loaded doesn't stop it: set it anew)
        if s.bp is not None: s.cmd(0x13,struct.pack('<I',s.bp))
        s.load(SNAP); s.joy(); s.bp=s.brk(IRQ); s.go(); s.wait()
    def frame(s,j=0): s.joy(j); s.go(); s.wait()
    def scr(s): return s.mem(0xc800,0xcbff)
    def vic(s): return s.mem(0xd000,0xd02e,bank=3)
os.makedirs(DIR,exist_ok=True); shutil.copy(sys.argv[1],DIR+'game.d64')   # (VICE may write to it)

# To a new game with three lives and the whole time: the intro and the title on fire, until the status line says so
# (start.vsf keeps it for the next time)
if os.path.exists(SNAP): v=Giana('-controlport2device','37')
else:
    v=Giana('-controlport2device','37','-autostart',DIR+'game.d64'); t=time.time()
    while True:
        c=v.mem(0xc828,0xc84f)
        if c[21:23]==b'03' and c[29:31]==b'01' and c[35:37]>b'96': v.joy(); v.save(SNAP); break
        if time.time()-t>110: v.quit(); sys.exit('stage 1 did not start')
        v.joy(0 if c[29:31]==b'01' else FIRE if int(time.time()*4)%2 else 0); v.go(); time.sleep(.03)
    print('stage 1 after %d s'%(time.time()-t))

def sprites(v):
    s=v.scr(); r=v.vic()
    return [dict(n=i,x=r[2*i]|((r[0x10]>>i&1)<<8),y=r[2*i+1],ptr=s[0x3f8+i],mc=r[0x1c]>>i&1,col=r[0x27+i]&15,xx=r[0x1d]>>i&1,yx=r[0x17]>>i&1) for i in range(8) if r[0x15]>>i&1]
def state(v):   # (for the bot)
    return dict(screen=list(v.scr()[:1000]),xs=v.mem(0x0404,0x0404)[0]&7,sprites=sprites(v))
def record(v,j):   # a frame with the joystick at j: what it shows
    st=state(v); st['punk']=v.mem(0xcc03,0xcc03)[0]!=3   # (the game's own test for her second set of sprites)
    v.joy(j)
    for y in range(2,25):
        n=v.brk(0,0xffff); v.cond(n,'RL == $%02x'%(0x34+8*y)); v.go(); v.wait(); v.cmd(0x13,struct.pack('<I',n))
        st['screen'][40*y:40*y+40]=v.mem(0xc800+40*y,0xc827+40*y)
        if y==12: st['xs']=v.mem(0xd016,0xd016,bank=3)[0]&7
    v.go(); v.wait(); return st
def jump_bot(hold,st):
    s=bytes(st['screen']); g=st['sprites'][0]; X=g['x']-24
    x=X//8; y=(g['y']-50)//8; c=lambda cx,cy: s[cy*40+cx] if 0<=cx<40 and 0<=cy<25 else 0
    gap=any(c(x+d,22)==0 for d in (2,3)); wall=any(0<c(x+d,y+2)<0xaa for d in (3,4))
    foe=any(8<=q['x']-g['x']<44 and abs(q['y']-g['y'])<24 for q in st['sprites'] if q['n']>2)
    return hold-1 if hold>0 else 26 if gap or wall or foe else 0
stills={}
v.start()
got=set(); film=[]; raw=open(DIR+'film.raw','wb')
def shot(v):   # (at line 65 the picture is still the frame before's)
    dw,dh,xo,yo,iw,ih,px=v.screen(); x0,y0=136,51
    raw.write(b''.join(px[(y0+y)*dw+x0:(y0+y)*dw+x0+320] for y in range(200)))
def edge(st,row,code):   # where a block begins in a row of characters, from Giana
    i=bytes(st['screen'][row*40:row*40+40]).find(code); return i*8+st['xs']-(st['sprites'][0]['x']-24) if i>=0 else 999
# The first item, then on to the right: onto the lower row of blocks, under the upper gold block, hit it,
# after the ball that rolls out; then the bot
def play():
    while edge(state(v),15,0x43)>44: yield RIGHT
    for _ in range(30): yield UP|RIGHT
    for _ in range(12): yield RIGHT
    while edge(state(v),8,0x46)>20: yield RIGHT
    for _ in range(14): yield 0
    for _ in range(20): yield UP
    for _ in range(42): yield 0
    for _ in range(100):
        if v.mem(0xcc03,0xcc03)[0]!=3: break
        yield RIGHT
    print('punk' if v.mem(0xcc03,0xcc03)[0]!=3 else 'no item','at frame',len(film))
    hold=0
    while True:
        st=state(v); hold=jump_bot(hold,st) if st['sprites'] else 0; yield RIGHT|(UP if hold>4 else 0)
for f,j in enumerate(play()):
    st=state(v)
    if bytes(st['screen'][61:63])!=b'03' or not st['sprites'] or f>=1500: print('the film ends at frame',f); break
    st=record(v,j); s=bytes(st['screen']); g=st['sprites'][0]
    film.append(st); shot(v)
    row=s[22*40:23*40]; e=row.find(0x79)
    ground=g['y']>=0xcb
    if e>=0 and 'gap' not in got and ground and g['ptr']<0x48 and e*8+st['xs']-(g['x']-24)<=100: stills['gap']=st; got.add('gap'); print('gap',f)
    if 'owl' not in got and ground and any(q['ptr'] in (0x92,0x93) and 30<q['x']-g['x']<75 for q in st['sprites']): stills['owl']=st; got.add('owl'); print('owl',f)
    if e>=0 and 'jump' not in got and 'gap' in got and (e+1)*8+st['xs']<=(g['x']-24)+6: stills['jump']=st; got.add('jump'); print('jump',f)
# the block: walk under the gold one, stop, jump (and the memory, with her first set of sprites)
v.start(); phase=0; open(DIR+'g.mem','wb').write(v.mem())
for f in range(420):
    st=state(v); s=bytes(st['screen']); g=st['sprites'][0]; row=s[15*40:16*40]
    e=row.find(0x46); d=(e*8+st['xs']+12)-(g['x']-24+12) if e>=0 else 999
    if phase==0:
        j=RIGHT
        if d<=24: phase=1; t=f
    elif phase==1:
        j=0
        if f-t>20: phase=2; t=f
    else:
        j=UP if f-t<24 else 0
    st=record(v,j); s=bytes(st['screen'])
    if phase==2:
        if 0xf7 in s[480:600]: stills['hit']=st; print('hit',f-t,'frames after the jump'); break   # the crystal is out
        if f-t>75: break
raw.close(); json.dump(film,open(DIR+'film.json','w')); json.dump(dict(stills=stills),open(DIR+'cap.json','w'))
v.quit()
