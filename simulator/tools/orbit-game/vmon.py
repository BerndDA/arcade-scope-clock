"""VICE's binary monitor: run a C64 program frame by frame, read its memory and picture."""
import atexit, os, socket, struct, subprocess, sys, time
ROOT=os.path.abspath(os.path.join(os.path.dirname(__file__),'..','..','..'))
VICE=ROOT+'/firmware/sid-bridge/build-vice'   # make vice there
UP,DOWN,LEFT,RIGHT,FIRE=1,2,4,8,16
class Vice:
    def __init__(s, *args, port=6510, log='/dev/null'):
        s.p=subprocess.Popen([VICE+'/src/x64sc','-default','-directory',VICE+'/data','-sounddev','dummy','-binarymonitor','-binarymonitoraddress',f'ip4://127.0.0.1:{port}','-warp',*args],stdout=open(log,'w'),stderr=subprocess.STDOUT)
        atexit.register(s.p.kill)   # whatever happens to the script
        for _ in range(100):
            try: s.s=socket.create_connection(('127.0.0.1',port)); break
            except OSError: time.sleep(.1)
        s.s.settimeout(10); s.buf=b''; s.id=1; s.cp={}
    def _rd(s,n):
        while len(s.buf)<n:
            d=s.s.recv(1<<20)
            if not d: raise EOFError
            s.buf+=d
        r,s.buf=s.buf[:n],s.buf[n:]; return r
    def resp(s):
        h=s._rd(12); n,=struct.unpack('<I',h[2:6]); return h[6],h[7],struct.unpack('<I',h[8:12])[0],s._rd(n)
    def cmd(s,c,body=b''):
        s.id+=1; s.s.sendall(struct.pack('<BBIIB',2,2,len(body),s.id,c)+body)
        while 1:
            t,e,i,b=s.resp()
            if i==s.id:
                if e: raise RuntimeError(f'cmd {c:02x} error {e:02x}')
                return b
    def go(s): s.cmd(0xaa)
    def wait(s):            # until stopped
        while 1:
            t,e,i,b=s.resp()
            if t==0x62: return struct.unpack('<H',b[:2])[0]
    def mem(s,a=0,e=0xffff,bank=1): return s.cmd(1,struct.pack('<BHHBH',0,a,e,0,bank))[2:]
    def poke(s,a,data,bank=0): s.cmd(2,struct.pack('<BHHBH',0,a,a+len(data)-1,0,bank)+bytes(data))
    def banks(s):
        b=s.cmd(0x82); n,=struct.unpack('<H',b[:2]); o=2; r={}
        for _ in range(n): l=b[o]; r[b[o+4:o+4+b[o+3]].decode()]=struct.unpack('<H',b[o+1:o+3])[0]; o+=l+1
        return r
    def joy(s,v=0): s.cmd(0xa2,struct.pack('<HH',1,0xff^v))   # port 2 (-controlport2device 37); UP | RIGHT ..., 0: released
    def space(s,on): s.cmd(0xa2,struct.pack('<HH',0,0xff^FIRE*on))   # fire in port 1 (-controlport1device 37) is the space bar's line
    def brk(s,a,e=None,op=4): return struct.unpack('<I',s.cmd(0x12,struct.pack('<HHBBBB',a,e or a,1,1,op,0))[:4])[0]
    def cond(s,n,c): s.cmd(0x22,struct.pack('<IB',n,len(c))+c.encode()+b'\0')
    def save(s,f): s.cmd(0x41,bytes([0,0,len(f)])+f.encode()+b'\0')
    def load(s,f): s.cmd(0x42,bytes([len(f)])+f.encode()+b'\0')
    def keys(s,t): s.cmd(0x72,bytes([len(t)])+t)
    def screen(s):
        b=s.cmd(0x84,bytes([0,0])); fl,=struct.unpack('<I',b[:4]); dw,dh,xo,yo,iw,ih=struct.unpack('<6H',b[4:16]); px=b[4+fl+4:]
        return dw,dh,xo,yo,iw,ih,px
    def quit(s):
        try: s.cmd(0xbb)
        except Exception: pass
        try: s.p.wait(5)
        except Exception: s.p.kill()

def stage1(d64, snap):   # a new game with three lives and the whole time, kept as a snapshot; returns the VICE
    """The cracker's screen on space, the intro and the title on fire, until the status line says stage 1 (Giana Sisters: screen at $C800)"""
    import shutil
    d=os.path.dirname(snap); os.makedirs(d,exist_ok=True); shutil.copy(d64,d+'/game.d64')   # (VICE may write to it)
    v=Vice('-controlport1device','37','-controlport2device','37','-autostart',d+'/game.d64'); t=time.time(); spaced=False; waits=0
    while True:
        c=v.mem(0xc828,0xc84f)
        if c[21:23]==b'03' and c[29:31]==b'01' and c[35:37]>b'96': v.joy(); v.space(0); v.save(snap); break
        if time.time()-t>110: v.quit(); sys.exit('stage 1 did not start')
        if not spaced:   # (too early it goes wrong: only once the cracker's screen waits for it, at $C7AB)
            r=v.cmd(0x31,b'\0'); pc=[struct.unpack('<H',r[o+2:o+4])[0] for o in range(2,len(r),4) if r[o+1]==3][0]; waits=waits+1 if 0xc7a8<=pc<=0xc7b4 else 0
            if waits>=20:
                for on in (1,0): v.space(on); v.go(); time.sleep(.3)
                spaced=True; print('space after %d s'%(time.time()-t),flush=True)
            v.go(); time.sleep(.03); continue
        v.joy(0 if c[29:31]==b'01' else FIRE if int(time.time()*4)%2 else 0); v.go(); time.sleep(.03)
    print('stage 1 after %d s'%(time.time()-t)); return v
