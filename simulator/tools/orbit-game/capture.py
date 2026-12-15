#!/usr/bin/env python3
"""Plays the start of a game's first stage in VICE, frame by frame, and records what is on the screen.
  capture.py "GIANA SISTERS.D64"
Writes to build/orbit-game (game data, not in the repo): g.mem (the C64's memory: the sprites), cap.json
(the scenes for the stills), film.json and film.raw (every frame of the run: what shapes.js draws from,
and the original picture). Needs the VICE of firmware/sid-bridge (make vice). Takes about a minute."""
import json, shutil, sys
from vmon import *

# The Great Giana Sisters: screen at $C800, sprites at $C000 + 64 n, the level's fine scroll in $0404;
# the raster interrupt at $1249 comes once a frame, at line 65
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

def state(v):
    s=v.scr(); r=v.vic(); xs=v.mem(0x0404,0x0404)[0]&7
    sp=[dict(n=i,x=r[2*i]|((r[0x10]>>i&1)<<8),y=r[2*i+1],ptr=s[0x3f8+i],mc=r[0x1c]>>i&1,col=r[0x27+i]&15,xx=r[0x1d]>>i&1,yx=r[0x17]>>i&1) for i in range(8) if r[0x15]>>i&1]
    return dict(screen=list(s[:1000]),xs=xs,sprites=sp,mc0=r[0x25]&15,mc1=r[0x26]&15)
def jump_bot(hold,st):
    s=bytes(st['screen']); g=st['sprites'][0]; X=g['x']-24
    x=X//8; y=(g['y']-50)//8; c=lambda cx,cy: s[cy*40+cx] if 0<=cx<40 and 0<=cy<25 else 0
    gap=any(c(x+d,22)==0 for d in (2,3)); wall=any(0<c(x+d,y+2)<0xaa for d in (3,4))
    foe=any(8<=q['x']-g['x']<44 and abs(q['y']-g['y'])<24 for q in st['sprites'] if q['n']>2)
    return hold-1 if hold>0 else 26 if gap or wall or foe else 0
stills={}
v.start()
hold=0; got=set(); film=[]; raw=open(DIR+'film.raw','wb')
def shot(v):
    dw,dh,xo,yo,iw,ih,px=v.screen(); x0,y0=136,51
    raw.write(b''.join(px[(y0+y)*dw+x0:(y0+y)*dw+x0+320] for y in range(200)))
for f in range(640):
    st=state(v); s=bytes(st['screen']); g=st['sprites'][0] if st['sprites'] else None
    if s[61:63]!=b'03' or not g:
        print('she died at frame',f); break
    film.append(st); shot(v)
    hold=jump_bot(hold,st); v.frame(RIGHT|(UP if hold>4 else 0))
    row=s[22*40:23*40]; e=row.find(0x79)
    ground=g['y']>=0xcb
    if e>=0 and 'gap' not in got and ground and g['ptr']<0x48 and e*8+st['xs']-(g['x']-24)<=100: stills['gap']=st; got.add('gap'); print('gap',f)
    if 'owl' not in got and ground and any(q['ptr'] in (0x92,0x93) and 30<q['x']-g['x']<75 for q in st['sprites']): stills['owl']=st; got.add('owl'); print('owl',f)
    if e>=0 and 'jump' not in got and 'gap' in got and (e+1)*8+st['xs']<=(g['x']-24)+6: stills['jump']=st; got.add('jump'); print('jump',f)
open(DIR+'g.mem','wb').write(v.mem())
# the block: walk under the gold one, stop, jump
v.start(); phase=0
for f in range(420):
    st=state(v); s=bytes(st['screen']); g=st['sprites'][0]; row=s[15*40:16*40]
    e=row.find(0x46); d=(e*8+st['xs']+12)-(g['x']-24+12) if e>=0 else 999
    if phase==0:
        v.frame(RIGHT)
        if d<=24: phase=1; t=f
    elif phase==1:
        v.frame(0)
        if f-t>20: phase=2; t=f
    else:
        v.frame(UP if f-t<24 else 0)
        if 'hit' not in stills and 0xf7 in s[480:600]: stills['hit']=st; print('hit',f-t,'frames after the jump'); break   # the crystal is out
        if f-t>75: break
raw.close(); json.dump(film,open(DIR+'film.json','w')); json.dump(dict(stills=stills),open(DIR+'cap.json','w'))
v.quit()
