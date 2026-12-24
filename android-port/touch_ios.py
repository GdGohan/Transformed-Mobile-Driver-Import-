"""Maakt build/touch_ios.tex en build/hud_ios.bin (hud_ios.py): de touchknoppen van de iOS-versie (plaatjes en animaties), gelezen uit de eigen IPA (packs.py).
Het bestand bevat spelbeelden van SEGA: alleen voor eigen gebruik, niet meesturen of publiceren.
   python touch_ios.py          (Windows: JPEG XR wordt door Windows zelf gelezen; numpy nodig)

De knoppen worden per beeldje samengesteld zoals het iOS-scherm HUD_1PLAYER_P1 ze tekent. Namen: kFirst + soort * 256 + beeldje."""
import concurrent.futures as cf, math, pathlib, struct, subprocess, sys, tempfile, zlib
import numpy as np
from packs import Pack
import hud_ios
HERE = pathlib.Path(__file__).resolve().parent; OUT = HERE / 'build/touch_ios.tex'
kFirst = 0x70550000; DRIFT, STEER, KNOB, ITEM, PAUSE, UP, DOWN, NONE = range(8)   # as TouchLayout.h
U = 0xffffffff; AR = 4 / 3
u = lambda b, o, n=1: struct.unpack_from('<%dI' % n, b, o); f = lambda b, o, n=1: struct.unpack_from('<%df' % n, b, o)

def h(k):   # the games' name hash
    k = k.encode(); n = len(k); a = b = 0x9E3779B9; c = 0x04C11DB7
    def mix(a, b, c):
        for p, q, r in ((13, 8, 13), (12, 16, 5), (3, 10, 15)):
            a = (a - b - c) & U; a ^= c >> p; b = (b - c - a) & U; b ^= (a << q) & U; c = (c - a - b) & U; c ^= b >> r
        return a, b, c
    g = lambda s: int.from_bytes(s, 'little'); i = 0
    while n - i >= 12: a, b, c = mix((a + g(k[i:i+4])) & U, (b + g(k[i+4:i+8])) & U, (c + g(k[i+8:i+12])) & U); i += 12
    r = k[i:]; return mix((a + g(r[:4])) & U, (b + g(r[4:8])) & U, (c + n + (g(r[8:11]) << 8)) & U)[2]

def unsip(b):   # zlib streams, three at a time in turns of 32 KB; b[28] of them are the scene, the next b[36] its pictures
    c = []; i = 48
    while u(b, i)[0]: c += u(b, i); i += 4
    out = [bytearray() for _ in c]; slot = [0, 1, 2]; nxt = 3; p = u(b, 8)[0]
    while any(s is not None for s in slot):
        for k in range(3):
            s = slot[k]
            if s is None: continue
            n = min(32768, c[s] - len(out[s])); out[s] += b[p:p+n]; p += n
            if len(out[s]) == c[s]: slot[k] = nxt if nxt < len(c) else None; nxt += 1
    return [zlib.decompress(bytes(x)) for x in out]

def jxr(data, w, hh):   # JPEG XR through Windows' own decoder
    ps = "Add-Type -AssemblyName PresentationCore,WindowsBase; $s=[IO.File]::OpenRead($args[0]); $d=New-Object System.Windows.Media.Imaging.WmpBitmapDecoder($s,'PreservePixelFormat','OnLoad'); $c=New-Object System.Windows.Media.Imaging.FormatConvertedBitmap($d.Frames[0],[System.Windows.Media.PixelFormats]::Bgra32,$null,0); $n=$c.PixelWidth*4; $b=New-Object byte[] ($n*$c.PixelHeight); $c.CopyPixels($b,$n,0); [IO.File]::WriteAllBytes($args[1],$b); $s.Close()"
    with tempfile.TemporaryDirectory() as t:
        t = pathlib.Path(t); (t/'a.jxr').write_bytes(data); (t/'a.ps1').write_text(ps); subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', str(t/'a.ps1'), str(t/'a.jxr'), str(t/'a.raw')], check=True)
        return np.frombuffer((t/'a.raw').read_bytes(), np.uint8).reshape(hh, w, 4)[..., [2, 1, 0, 3]].astype(float)

def pvrtc4(d,w,hh):
    bw,bh=w//4,hh//4; q=np.frombuffer(d[:bw*bh*8],'<u4').reshape(-1,2)
    y,x=np.mgrid[0:bh,0:bw]; z=np.zeros_like(x)
    for i in range(12): z|=((y>>i&1)<<(2*i))|((x>>i&1)<<(2*i+1))
    m=q[z,0]; c=q[z,1].astype(np.int64)
    def col(v,B):
        op=v>>15&1
        if B: o=[v>>10&31,v>>5&31,v&31]; t=[v>>8&15,v>>4&15,v&15]; t=[(k<<1)|(k>>3) for k in t]
        else:
            b=v>>1&15; o=[v>>10&31,v>>5&31,(b<<1)|(b>>3)]; r,g,b=v>>8&15,v>>4&15,v>>1&7; t=[(r<<1)|(r>>3),(g<<1)|(g>>3),(b<<2)|(b>>1)]
        return np.stack([np.where(op,o[i],t[i]) for i in range(3)]+[np.where(op,15,(v>>12&7)<<1)],-1)
    A=col(c&0xffff,0); B=col(c>>16&0xffff,1)
    Y,X=np.mgrid[0:hh,0:w]; ax,ay=X-2,Y-2; fx,fy=(ax&3)[...,None],(ay&3)[...,None]; x0,y0=(ax>>2)%bw,(ay>>2)%bh; x1,y1=(x0+1)%bw,(y0+1)%bh
    def up(P):
        s=(P[y0,x0]*(4-fx)+P[y0,x1]*fx)*(4-fy)+(P[y1,x0]*(4-fx)+P[y1,x1]*fx)*fy; r=(s>>1)+(s>>6); r[...,3]=s[...,3]+(s[...,3]>>4); return r
    A,B=up(A),up(B); bits=(m[Y>>2,X>>2]>>(((Y&3)*4+(X&3))*2).astype(np.uint32))&3; md=(c&1)[Y>>2,X>>2]
    k=np.where(md==0,np.array([0,3,5,8])[bits],np.array([0,4,4,8])[bits])[...,None]; r=(A*(8-k)+B*k)>>3; r[...,3][(md==1)&(bits==2)]=0; return r

class Scene:
    def __init__(s, name='ioshud_elements/ioshud_elements_en'):
        z = Pack('ios', 'common').get('ui/felores/%s.sta.sip' % name); P = unsip(z); n, m = z[28], z[36]; b = b''.join(P[:n]); s.gpu = b''.join(P[n:n+m]); c = {}; p = 0
        while p + 16 <= len(b) and b[p+12:p+16] == b'\x11\x22\x33\x44': i, sz, d = struct.unpack_from('<4sII', b, p); c.setdefault(i.decode(), b[p+16:p+16+d]); p += sz
        t = c['PTEX']; s.k, s.o = c.get('KFRM', bytes(8)), c.get('OBJS', bytes(20)); s.fonts = hud_ios.fonts(c['FONT']) if 'FONT' in c else {}; q = c['TEXT']; n, _, e = u(q, 8, 3); s.text = {k: q[o:].split(b'\0', 1)[0] for k, o in (u(q, e+12*i, 2) for i in range(n))}; s.kf = {u(s.k, 4+20*i)[0]: struct.unpack_from('<IH2xff', s.k, 8+20*i) for i in range(u(s.k, 0)[0])}
        n, _, e = u(s.o, 8, 3); s.obj = {u(s.o, e+16*i)[0]: (s.o[e+16*i+4:e+16*i+8].decode(), u(s.o, e+16*i+8)[0]) for i in range(n)}
        n, cnt = u(t, 0, 2); s.pack = [u(t, 12+32*i, 6) for i in range(n)]; e = 8+32*n; s.rec = {u(t, e+56*i)[0]: (f(t, e+4+56*i, 8), u(t, e+36+56*i)[0]) for i in range(cnt)}; s.sheets = {}
    def picture(s, k):
        uv, p = s.rec[k]
        if p not in s.sheets:
            w, hh, bpp, fm, o, z = s.pack[p]; d = s.gpu[o:o+z]; s.sheets[p] = jxr(d, w, hh) if fm == 7 else pvrtc4(d, w, hh).astype(float)
        a = s.sheets[p]; hh, w = a.shape[:2]; a = a[round(min(uv[1::2])*hh):round(max(uv[1::2])*hh), round(min(uv[0::2])*w):round(max(uv[0::2])*w)]; return np.concatenate([a[..., :3]*(a[..., 3:4]/255), a[..., 3:4]], -1)   # premultiplied
    def at(s, i, t):   # an object's state at a frame: size, origin, x y sx sy rotation, alpha, colour
        ty, d = s.obj[i]; pp, cn, wd, ht = s.kf[u(s.o, d + (8 if ty == 'TXTR' else 0))[0]]; F = []
        for j in range(cn):
            o = pp + 0x28*j; F.append((u(s.k, o+4)[0], f(s.k, o+12, 4) + f(s.k, o+32), tuple(s.k[o+8:o+12])))
        a = [x for x in F if x[0] <= t][-1]; b = next((x for x in F if x[0] > t), a); k = (t-a[0])/(b[0]-a[0]) if b is not a else 0
        return wd, ht, f(s.o, d + (0x34 if ty == 'TXTR' else 0x14), 2), [x+(y-x)*k for x, y in zip(a[1], b[1])], a[2][3]+(b[2][3]-a[2][3])*k, a[2][:3]
    def draws(s, i, times, M=(1, 0, 0, 1, 0, 0), out=None):   # (layer, name, texture, w, h, transform, alpha, colour), in heights of the scene
        out = [] if out is None else out; ty, d = s.obj.get(i, ('', 0))
        if ty not in ('TXTR', 'GROP'): return out
        t = times.get(i, 0)
        if t is None: return out
        w, hh, org, (x, y, sx, sy, r), al, col = s.at(i, t); ox, oy = org[0]*AR, org[1]; c, sn = math.cos(r), math.sin(r)
        L = (c*sx, -sn*sy, sn*sx, c*sy); T = (x*AR+ox-(L[0]*ox+L[1]*oy), y+oy-(L[2]*ox+L[3]*oy))
        N = (M[0]*L[0]+M[1]*L[2], M[0]*L[1]+M[1]*L[3], M[2]*L[0]+M[3]*L[2], M[2]*L[1]+M[3]*L[3], M[0]*T[0]+M[1]*T[1]+M[4], M[2]*T[0]+M[3]*T[1]+M[5])
        if ty == 'TXTR': out.append((u(s.o, d+0x30)[0], i, u(s.o, d)[0], w*AR, hh, N, al, col))
        elif al: 
            n, p = u(s.o, d+0x1c, 2)
            for k in u(s.o, p, n) if n else (): s.draws(k, times, N, out)
        return out

S = Scene(); I = lambda n: h('HUD_1PLAYER_P1\\' + n) if isinstance(n, str) else n
def middle(q): N = q[5]; return N[0]*q[3]/2+N[1]*q[4]/2+N[4], N[2]*q[3]/2+N[3]*q[4]/2+N[5]
def bake(L, cx, cy, w, hh, px):   # the draws in the w x hh box round cx, cy at px pixels a scene height, premultiplied
    H = round(hh*px); W = round(w*px); img = np.zeros((H, W, 4)); x0, y0 = cx-w/2, cy-hh/2; SS = 3; gy, gx = np.mgrid[0:H*SS, 0:W*SS]
    L = sorted((q for q in L if q[6] > 0 and q[5][0]*q[5][3] != q[5][1]*q[5][2]), key=lambda q: -q[0])
    # a button is blue over red, and the red shows along the blue one's soft edge: there the red one is left out, as far as the blue one is there
    def edge(q, over):
        a, b = S.picture(q[2]), S.picture(over[2])
        if over[3:5] != q[3:5] or not np.allclose(over[5], q[5], atol=1e-4) or a.shape != b.shape or abs(a[..., 3]-b[..., 3]).mean() > 4 or (b[..., 3] > 200).mean() < .1: return None
        m = np.pad((b[..., 3] > 200).astype(float), 3); around = [(y, x) for y in range(-2, 3) for x in range(-2, 3) if y*y+x*x < 6]
        for how in (np.minimum.reduce, lambda t: sum(t)/len(t)): m = how([np.roll(m, k, (0, 1)) for k in around])
        return (1-(over[6]/255)*(1-m[3:-3, 3:-3]))[..., None]
    L = [(*q, next((e for e in (edge(q, over) for over in L[i+1:]) if e is not None), None)) for i, q in enumerate(L)]
    for lay, name, tx, w1, h1, N, al, col, less in L:
        a = S.picture(tx) if less is None else S.picture(tx)*less; h2, w2 = a.shape[:2]; X = (gx+.5)/SS/px+x0-N[4]; Y = (gy+.5)/SS/px+y0-N[5]; det = N[0]*N[3]-N[1]*N[2]
        P = (N[3]*X-N[1]*Y)/det/w1*w2-.5; Q = (-N[2]*X+N[0]*Y)/det/h1*h2-.5; ok = (P > -.5) & (P < w2-.5) & (Q > -.5) & (Q < h2-.5); P = P.clip(0, w2-1); Q = Q.clip(0, h2-1)
        p0, q0 = P.astype(int), Q.astype(int); fu, fv = (P-p0)[..., None], (Q-q0)[..., None]; p1, q1 = np.minimum(p0+1, w2-1), np.minimum(q0+1, h2-1)
        r = (a[q0, p0]*(1-fu)+a[q0, p1]*fu)*(1-fv)+(a[q1, p0]*(1-fu)+a[q1, p1]*fu)*fv; r *= ok[..., None]; r = r.reshape(H, SS, W, SS, 4).mean((1, 3)); r[..., :3] *= np.array(col)/255; r *= al/255
        img = img*(1-r[..., 3:4]/255)+r
    return img

STRIP = [I('ARROWUP_ANIM'), I('ARROWDOWN_ANIM')]; ANCHORS = {I('ANCHOR_BOTTOMLEFT'): 110, I('ANCHOR_BOTTOMRIGHT'): 110, I('ANCHOR_TOPRIGHT'): 110}
ON = {I(n): 10 for n in ('STEER', 'DRIFT', 'PAUSE', 'ITEM')}
def part(anchor, group, more):   # the draws of one button, in place
    t = {**ANCHORS, **ON, **{I(k): v for k, v in more.items()}}; L = S.draws(I(anchor), t); inside = set()
    def walk(i):
        inside.add(i); ty, d = S.obj.get(i, ('', 0))
        if ty == 'GROP':
            n, p = u(S.o, d+0x1c, 2)
            for k in u(S.o, p, n) if n else (): walk(k)
    walk(I(group)); return [q for q in L if q[1] in inside]
def ring(L, name): q = next(q for q in L if q[1] == I(name)); return (*middle(q), abs(q[5][3])*q[4])

MULT = [0x452f2a61, 0x51290439, 0x5eddfa73, 0xf7e2f11c, 0x37f4c378, 0x8f2b810e, 0x61b2ccc4, 0x7c3ef963]   # the pictures "x2" to "x9"
pics = {}   # name -> premultiplied picture
jobs = {}   # name -> what bake makes it from
def button(kind, anchor, group, surround, start, frames, size, more={}, extra=None):
    for k in range(frames+1):
        L = part(anchor, group, {**more, group: start+k, **{q: start+k for q in textures(group)}}); cx, cy, w = ring(L, surround); jobs[kFirst + kind*256 + k] = (extra, L, cx, cy, w, w, size/w)
def textures(group):
    r = []
    def walk(i):
        ty, d = S.obj.get(i, ('', 0))
        if ty == 'TXTR': r.append(i)
        elif ty == 'GROP':
            n, p = u(S.o, d+0x1c, 2)
            for k in u(S.o, p, n) if n else (): walk(k)
    walk(I(group)); return r
def bars(a):   # the pause sign is text in the scene: two bars, as measured on a picture of the game
    n = a.shape[0]; y, x = np.mgrid[0:n*3, 0:n*3]; X, Y = (x+.5)/3/n-.5, (y+.5)/3/n-.5; m = ((abs(abs(X)-.073) < .038) & (abs(Y) < .155)).reshape(n, 3, n, 3).mean((1, 3))[..., None]; return a*(1-m)+255*m
def badges():   # how many shots are left: white on a blue disc with a white edge. Its own pictures are 30 x 22 pixels; the same at eight times that, with the Windows version's numbers in it, which are the same ones
    P = hud_ios.Pc(); n = 8; y, x = np.mgrid[0:22*n*3, 0:30*n*3]; r = np.hypot((x+.5)/3/n-15, (y+.5)/3/n-11); part = lambda m: m.reshape(22*n, 3, 30*n, 3).mean((1, 3))[..., None]
    disc = part(r < 10.9); fill = part(r < 8.75); back = (disc-fill)*np.array([240, 242, 243, 243.])+fill*np.array([23, 51, 78, 212.])
    for k in range(2, 10):
        name = 0x70550700+k; a = P.picture(MULT[k-2]); a = np.concatenate([a[..., :3]*(a[..., 3:4]/255), a[..., 3:4]], -1); ys, xs = np.where((a[..., 3] > 128) & (a[..., 0] > 120)); x0, x1, y0, y1 = xs.min(), xs.max()+1, ys.min(), ys.max()+1
        s = (x1-x0)/(13.8*n); X = (np.arange(30*n)+.5-15*n)*s+(x0+x1)/2-.5; Y = (np.arange(22*n)+.5-11.4*n)*s+(y0+y1)/2-.5; ok = ((X > 0) & (X < a.shape[1]-1))[None, :, None]*((Y > 0) & (Y < a.shape[0]-1))[:, None, None]; X = X.clip(0, a.shape[1]-1.01); Y = Y.clip(0, a.shape[0]-1.01)
        i, j = Y.astype(int), X.astype(int); fy, fx = (Y-i)[:, None, None], (X-j)[None, :, None]; at = lambda di, dj: a[i+di][:, j+dj]; g = ((at(0, 0)*(1-fx)+at(0, 1)*fx)*(1-fy)+(at(1, 0)*(1-fx)+at(1, 1)*fx)*fy)*ok; pics[name] = back*(1-g[..., 3:4]/255)+g
def make():
    badges()
    button(DRIFT, 'ANCHOR_BOTTOMRIGHT', 'DRIFT', 'DRIFT_SURROUND', 460, 10, 368)
    button(PAUSE, 'ANCHOR_TOPRIGHT', 'PAUSE', 'PAUSE_SURROUND', 20, 10, 180, extra=bars)
    # the steering wheel: its area, and the knob (0 blue to 10 red) cut to the Windows knob's square
    L = part('ANCHOR_BOTTOMLEFT', 'STEER', {}); cx, cy, w = ring(L, 'STEER_SURROUND'); knob = [I('STEER_DOME'), I('STEER_ITEM')]; jobs[kFirst+STEER*256] = (None, [q for q in L if q[1] not in knob], cx, cy, w, w, 368/w)
    for k in range(11):
        L = [q for q in part('ANCHOR_BOTTOMLEFT', 'STEER', {'STEER_DOME': 80+k*1.1, 'STEER_ITEM': 80+k}) if q[1] in knob]; mx, my = middle(L[0]); d = w*93.5/224.6*1.02; jobs[kFirst+KNOB*256+k] = (None, L, mx, my, d, d, 200/d)
    # the item button: 0 empty, 1..10 the dome comes with an item, 11..20 it goes red
    blue, red = 0x38dc6ad2, 0x0d639b0e; plus = 0x8900aa2d; colour = I('WEAPONBUTTON_COLOUR'); back = I('WEAPON_BACK_GROUP')
    for k in range(21):
        L = [q for q in part('ANCHOR_BOTTOMRIGHT', 'ITEM', {'WEAPON_V2': 0, back: 20, colour: 0 if k == 0 else min(10+k, 20), blue: 215+max(k-10, 0), red: 215+max(k-10, 0)}) if q[1] in textures(back) or (q[1] == plus and k == 0)]
        cx, cy, w = ring(L, 'WEAPON_RING'); jobs[kFirst+ITEM*256+k] = (None, L, cx, cy, w, w, 200/w)
    # the arrows over and under it, one turn of their loop in 30 pictures
    for kind, g in ((UP, 'ARROWUP_ANIM'),):   # those under it are the same upside down
        n = textures(g)
        for k in range(30):
            L = part('ANCHOR_BOTTOMRIGHT', g, {g: 44, **{q: 45+5*k for q in n}}); M = [middle(q) for q in L]; jobs[kFirst+kind*256+k] = (None, L, sum(m[0] for m in M)/5, (min(m[1] for m in M)+max(m[1] for m in M))/2, .1, .1452, 1322)
            if k == 0: print('%s arrows: middle %.4f from the item button\'s, box .1000 x .1452' % (g, (min(m[1] for m in M)+max(m[1] for m in M))/2-cy))
    pics[kFirst+NONE*256] = np.zeros((8, 8, 4))
    letters = hud_ios.build(S, h, pics)   # the rest of the race screen: its pictures and letters here, the rest in its own file
    tap = 0x58fcc9f2; strings = []   # the track's introduction, with what it says in each language, by what the Windows version says
    for l in ('en', 'fr', 'ge', 'it', 'sp'): strings.append((hud_ios.Pc('track_intro/track_intro_'+l).text[tap].lstrip(b'\xef\x80'), Scene('iostrack_intro/iostrack_intro_'+l).text[tap]))
    print([(a.decode(), b.decode()) for a, b in strings]); hud_ios.build(Scene('iostrack_intro/iostrack_intro_en'), h, pics, letters, strings)
    # the pictures, side by side, and one sheet of them
    for j in jobs.values(): [S.picture(q[2]) for q in j[1] if q[6] > 0]
    def one(j): a = bake(*j[1:]); return j[0](a) if j[0] else a
    with cf.ThreadPoolExecutor(6) as ex: pics.update(zip(jobs, ex.map(one, jobs.values())))
    W = 2048; sheet = np.zeros((2*W, W, 4)); rec = []; x = y = 1; row = 0
    for name, a in sorted(pics.items(), key=lambda q: -q[1].shape[0]):
        hh, w = a.shape[:2]
        if x+w+1 > W: x = 1; y += row+2; row = 0
        assert y+hh+1 <= 2*W, 'sheet full'; sheet[y:y+hh, x:x+w] = a; rec.append((name, x, y, w, hh)); x += w+2; row = max(row, hh)
    H = (y+row+64) & ~63; sheet = sheet[:H]; al = sheet[..., 3:4]; rgb = np.where(al > .5, sheet[..., :3]*255/np.maximum(al, .5), 255).clip(0, 255); out = np.concatenate([rgb[..., [2, 1, 0]], al], -1).round().clip(0, 255).astype(np.uint8)
    dds = struct.pack('<4s7I44x8I5I', b'DDS ', 124, 0x100f, H, W, W*4, 0, 0, 32, 0x41, 0, 32, 0xff0000, 0xff00, 0xff, 0xff000000, 0x1000, 0, 0, 0, 0); assert len(dds) == 128
    # the game's own texture pack record (ST_EmTextureManager.cpp) with one package; TouchPictures.h sets the two addresses
    corner = lambda x, y, w, hh: (x, y, x+w, y, x+w, y+hh, x, y+hh)
    rec += [(n-UP*256+DOWN*256, x, y+hh, w, -hh) for n, x, y, w, hh in rec if n >> 8 == (kFirst >> 8)+UP]
    pack = struct.pack('<III', len(rec), 1, 0)+b''.join(struct.pack('<I8fI', n, *(v/(W, H)[k & 1] for k, v in enumerate(corner(*q))), 0) for n, *q in rec)
    at = 8+len(pack)+8; OUT.write_bytes(struct.pack('<4sI', b'TIOS', at)+pack+struct.pack('<II', 0, 128+W*H*4)+dds+out.tobytes())
    print(len(rec), 'pictures, rows', H, '->', OUT, OUT.stat().st_size >> 10, 'KB'); return sheet
def write_png(path, sheet):
    """A picture of a sheet, on grey."""
    a = sheet[..., :3] + 90 * (1 - sheet[..., 3:4] / 255)
    chunk = lambda kind, data: struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    rows = b''.join(b'\0' + row.tobytes() for row in a.round().clip(0, 255).astype(np.uint8))
    header = struct.pack('>IIBBBBB', *sheet.shape[1::-1], 8, 2, 0, 0, 0)
    pathlib.Path(path).write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) + chunk(b'IDAT', zlib.compress(rows, 5)) + chunk(b'IEND', b''))
if __name__ == '__main__':
    sheet = make()
    if len(sys.argv) > 1: write_png(sys.argv[1], sheet)
