#!/usr/bin/env python3
"""Every sprite of the game, once, from VICE: for the sheet of sprites beside their orbits (node shapes.js sheet).
  sprites.py [frames [stages]]     frames per stage (default 2500), stages like 1-32 (default) or 3,7
Goes to each stage with the game's cheat (as reference.py), lets the bot of capture.py run (again after a game over, with jumps a bit at random), and notes every
sprite it shows (its 63 bytes, colour, multicolour, the multicolour registers, expansion) with the stage and
the frame it was first seen. Giana's poses, both sets, come from the memory. Needs start.vsf (capture.py or
reference.py make it from the disk image) and the VICE of firmware/vice (make vice).
Writes build/orbit-game/sprites.json (game data, not in the repo)."""
import json, random, sys
from vmon import *
DIR=ROOT+'/build/orbit-game/'; SNAP=DIR+'start.vsf'; IRQ=0x1249
if not os.path.exists(SNAP): sys.exit('needs build/orbit-game/start.vsf: python3 reference.py 0 1 "GIANA SISTERS.D64"')
N=int(sys.argv[1]) if len(sys.argv)>1 else 2500
def stages(a):
    r=[]
    for p in a.split(','):
        lo,_,hi=p.partition('-'); r+=range(int(lo),int(hi or lo)+1)
    return r
STAGES=stages(sys.argv[2]) if len(sys.argv)>2 else range(1,33)
POSE,POSE_END,MAGIC_END=0x30,0x5d,0x66    # (as in scopegame.c)

v=Vice('-controlport2device','37'); bp=None
def start(stage):   # stage 1 from the snapshot, another with the cheat: the stage before it, over
    global bp
    if bp is not None: v.cmd(0x13,struct.pack('<I',bp))
    v.load(SNAP); v.joy(); bp=v.brk(IRQ); v.go(); v.wait()
    if stage==1: return True
    v.poke(0x20,bytes([stage-1])); v.poke(0x46d,b'\xff')
    for _ in range(1500):
        v.go(); v.wait()
        if bytes(v.mem(0xc845,0xc846))==b'%02d'%stage and v.mem(0xd015,0xd015,bank=3)[0]: return True
    return False

out=dict(giana=[],others=[]); seen={}
for stage in STAGES:
    if not start(stage): print('stage',stage,'did not come'); continue
    if stage==1:   # her poses: the first set at $CC00, the second (after the first item) at $A080, and the cloud
        m=v.mem(); vic=v.mem(0xd000,0xd02e,bank=3)
        for punk,base in ((0,0xcc00),(1,0xa080)):
            for p in range(POSE,POSE_END-3*punk,3):   # ($5A is never swapped)
                o=base+(p-POSE)*64
                out['giana'].append(dict(ptr=p,punk=punk,data=[list(m[o+64*i:o+64*i+63]) for i in range(3)]))
        for p in range(POSE_END,MAGIC_END,3):
            out['giana'].append(dict(ptr=p,punk=0,magic=1,data=[list(m[0xc000+64*(p+i):0xc000+64*(p+i)+63]) for i in range(3)]))
        out['mc']=[vic[0x25]&15,vic[0x26]&15]
    hold=0; new=0; off=0; tries=1; rnd=random.Random(stage)
    for f in range(N):
        s=v.mem(0xc800,0xcbff); vic=v.mem(0xd000,0xd02e,bank=3)
        off=0 if s[69:71]==b'%02d'%stage else off+1   # (a life lost: the status line goes for a while)
        if off>300:   # game over, or the stage is done: once more from its start
            if not start(stage): break
            off=0; tries+=1; continue
        for i in range(3,8):
            if not vic[0x15]>>i&1: continue
            p=s[0x3f8+i]
            if p<POSE_END: continue
            d=v.mem(0xc000+64*p,0xc000+64*p+62)
            q=dict(ptr=p,mc=vic[0x1c]>>i&1,col=vic[0x27+i]&15,mc1=vic[0x25]&15,mc2=vic[0x26]&15,xx=vic[0x1d]>>i&1,yx=vic[0x17]>>i&1)
            k=(bytes(d),q['mc'],q['col'],q['mc1'],q['mc2'],q['xx'],q['yx'])
            if k in seen: seen[k]['n']+=1; continue
            q.update(data=list(d),stage=stage,frame=f,n=1); seen[k]=q; out['others'].append(q); new+=1
        # the bot of capture.py: right, and a jump at gaps, walls and what comes
        X=vic[0]-24; x=X//8; y=(vic[1]-50)//8; c=lambda a,b: s[b*40+a] if 0<=a<40 and 0<=b<25 else 0
        gap=any(c(x+d,22)==0 for d in (2,3)); wall=any(0<c(x+d,y+2)<0xaa for d in (3,4))
        foe=any(vic[0x15]>>i&1 and 8<=vic[2*i]-vic[0]<44 and abs(vic[2*i+1]-vic[1])<24 for i in range(3,8))
        hold=hold-1 if hold>0 else rnd.randint(18,32) if gap or wall or foe or rnd.random()<.01 else 0   # (a bit at random: each try goes elsewhere)
        v.joy(RIGHT|(UP if hold>4 else 0)); v.go()
        try: v.wait()
        except TimeoutError:   # no more of the stage's raster interrupt: the game is over
            v.buf=b''
            if not start(stage): break
            off=0; tries+=1
    print('stage %d: %d tries, %d new sprites'%(stage,tries,new),flush=True)
v.quit()
json.dump(out,open(DIR+'sprites.json','w'))
print(len(out['giana']),'poses of Giana,',len(out['others']),'other sprites')
