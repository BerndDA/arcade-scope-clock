#!/usr/bin/env python3
"""The game for our own C64 emulator (firmware/common/c64, C64_GAME): the machine at the start of stage 1,
and a run in VICE to compare with.
  reference.py [frames [stage ["GIANA SISTERS.D64"]]]     the disk image only the first time; 0 frames: only giana.c64
Writes to build/orbit-game (game data, not in the repo):
  giana.c64   the state (another stage's: giana-<stage>.c64, ref-<stage>.bin)
              (struct c64_state in c64.h), then the 64 KB of RAM
  ref.bin     per frame, at the raster interrupt at line 65: the joystick that follows, line, cycle, the
              VIC-II's registers (47), the RAM"""
import struct, sys
from vmon import *
DIR=ROOT+'/build/orbit-game/'; IRQ=0x1249
N=int(sys.argv[1]) if len(sys.argv)>1 else 1500
STAGE=int(sys.argv[2]) if len(sys.argv)>2 else 1; TAG='' if STAGE==1 else '-%d'%STAGE
if not os.path.exists(DIR+'start.vsf'):
    if len(sys.argv)<4 or not sys.argv[3]: sys.exit('the first time it needs the game: the disk image (make giana D64=...)')
    stage1(sys.argv[3],DIR+'start.vsf').quit()
v=Vice('-controlport2device','37')
names={}
b=v.cmd(0x83,b'\0'); n,=struct.unpack('<H',b[:2]); o=2
for _ in range(n): l=b[o]; names[b[o+1]]=b[o+4:o+4+b[o+3]].decode(); o+=l+1
def regs():
    b=v.cmd(0x31,b'\0'); n,=struct.unpack('<H',b[:2]); o=2; r={}
    for _ in range(n): l=b[o]; r[names[b[o+1]]]=struct.unpack('<H',b[o+2:o+4])[0]; o+=l+1
    return r
def modules(f):   # a snapshot's modules: name -> bytes
    d=open(f,'rb').read(); o=19+2+16; m={}   # magic, version, machine
    if d[o:o+13]==b'VICE Version\x1a': o+=13+4+4
    while o<len(d):
        name=d[o:o+16].rstrip(b'\0').decode('latin-1'); size,=struct.unpack('<I',d[o+18:o+22]); m[name]=d[o+22:o+size]; o+=size
    return m
v.load(DIR+'start.vsf'); v.joy(); v.brk(IRQ); v.go(); v.wait()
if STAGE>1:      # the stage before it, over (what the game's cheat does)
    v.poke(0x20,bytes([STAGE-1])); v.poke(0x46d,b'\xff')
    for _ in range(1000):
        v.go(); v.wait(); s=v.mem(0xc800,0xc8ff)
        if bytes(s[69:71])==b'%02d'%STAGE and v.mem(0xd015,0xd015,bank=3)[0]: break
r=regs(); v.save(DIR+'giana.vsf'); time.sleep(.3)
m=modules(DIR+'giana.vsf'); print(r)
def cia(b):   # PRA PRB DDRA DDRB, timers; IER CRA CRB at 13, latches
    ta,tb=struct.unpack('<HH',b[4:8]); la,lb=struct.unpack('<HH',b[16:20])
    return struct.pack('<4H8B',ta,tb,la,lb,b[0],b[2],b[13]&0x1f,b[14],b[15],0,0,0)
vic=v.mem(0xd000,0xd02e,bank=3); ram=bytearray(v.mem()); ram[0]=r['00']; ram[1]=r['01']
open(DIR+'giana'+TAG+'.c64','wb').write(b'C64GAME2'+struct.pack('<2H8B',r['PC'],r['LIN'],r['A'],r['X'],r['Y'],r['SP'],r['FL'],r['CYC'],vic[0x19]&15,0)
    +vic+b'\0'+cia(m['CIA1'])+cia(m['CIA2'])+v.mem(0xd400,0xd41f,bank=3)+v.mem(0xd800,0xdbff,bank=3)+ram)

# The run: right, and a jump where something is in the way (the bot of capture.py)
hold=0
if N==0: v.quit(); sys.exit()
with open(DIR+'ref'+TAG+'.bin','wb') as f:
    for n in range(N):
        ram=v.mem(); vic=v.mem(0xd000,0xd02e,bank=3); r=regs(); s=ram[0xc800:0xcc00]
        X=vic[0]-24; x=X//8; y=(vic[1]-50)//8; c=lambda a,b: s[b*40+a] if 0<=a<40 and 0<=b<25 else 0
        gap=any(c(x+d,22)==0 for d in (2,3)); wall=any(0<c(x+d,y+2)<0xaa for d in (3,4))
        foe=any(vic[0x15]>>i&1 and s[0x3f8+i]!=0xc0 and 8<=vic[2*i]-vic[0]<44 and abs(vic[2*i+1]-vic[1])<24 for i in range(3,8))
        hold=hold-1 if hold>0 else 26 if gap or wall or foe else 0
        j=RIGHT|(UP if hold>4 else 0)
        f.write(struct.pack('<BHB',j,r['LIN'],r['CYC'])+vic+ram)
        v.joy(j); v.go(); v.wait()
v.quit(); print(N,'frames')
