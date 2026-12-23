"""Maakt build/hud_ios.bin: het racescherm van de iOS-versie (plek, rondeteller, timer, naamplaatjes, meldingen), gelezen uit de eigen
IPA en omgerekend naar het 16:9-scherm van de pc-versie. Aangeroepen door touch_ios.py, dat ook de plaatjes en letters in touch_ios.tex zet.
Alleen voor eigen gebruik, niet meesturen of publiceren.

De onderdelen heten in beide versies hetzelfde; het spel vindt deze eerst (HudOverlay.h) en laat de rest van zijn scherm zoals het is."""
import pathlib, struct, zlib
import numpy as np
from packs import Pack
HERE = pathlib.Path(__file__).resolve().parent; OUT = HERE / 'build/hud_ios.bin'
FIRST, FONTS, PICS, GLYPHS = 0x70560000, 0x70570000, 0x70550800, 0x70550a00   # names of the key frames, fonts, pictures and letter pages
AR, W = 4/3, 16/9
SCALE = 768/640; LEFT, TOP = W/2-SCALE*AR/2, .5-SCALE/2   # its 1024 x 768 scene keeps its pixels' size, in the middle of the screen (SiffRendererEm::Initialise): 1136 x 640 at 16:9
PARTS = {'ANCHOR_TOPLEFT': (150, -1, 'POS_GROUP POS_GROUP_RING LAP_GROUP VERSUS_GAUGE BATTLE_RACE PLAYER_LIFE_BAR TIME_ATTACK_WT'), 'ANCHOR_TOP': (150, 0, 'LAPS LAP_FINAL TIMER_CENTRAL DRIFT_TIMER ENEMY_HEALTH STAR_MAIN_TEXT_GROUP'),
         'ANCHOR_RIGHT': (150, 1, 'SCORING_GROUP_MAIN 2b7f60e8'), None: (0, 0, 'WRONG_WAY CENTRAL_TEXT_STRING_GROUP'), 'band': (0, 2, 'RESULT_OVERLAY'), 'tags': (0, 0, 'OPPONENT_MARKERS')}
WHITE = (0x7365e28b, 0xab11ca5c)   # the lap signs: in both versions, but light blue in the Windows one
DIN = (0x6eee69ce, 0x6dd67d9c); BOLD_PC, DIN_PC = 0x9c35edd5, 0xae7e8f6d
U = 0xffffffff
# the track's introduction: the iOS version's group for it slides in from the left in 22 frames and out to the right in 10 (its key frames 10, 32, 60, 70), all
# of it at once; here each part does, as the game plays them one by one. side: 4 comes from beyond the screen's edge, 5 does and hangs from the left, 3 is as wide as the screen
INTRO = 'INLINE3_TRACK_INTRO\\'; INTRO_OUT = HERE / 'build/intro_ios.bin'; INTRO_KF = 0x70568000; BAND = 0x43a98fb7
INTRO_PARTS = {'slide': (0, 4, 'BUTTONS TRACK_LOGO'), 'all': (0, 2, 'MIRROR_INTRO_GROUP')}
u = lambda b, o, n=1: struct.unpack_from('<%dI' % n, b, o); f = lambda b, o, n=1: struct.unpack_from('<%df' % n, b, o)

class Pc:   # the Windows version's scene file: its letters, and what its objects are
    def __init__(s, name='hud_elements/hud_elements_en'):
        p = Pack('pc', 'Frontend').get('ui/frontend/%s.stz' % name); b = zlib.decompressobj().decompress(p[72:]); c = {}; o = 0
        while o+16 <= len(b) and b[o+12:o+16] == b'\x11\x22\x33\x44': i, sz, d = struct.unpack_from('<4sII', b, o); c.setdefault(i.decode(), b[o+16:o+16+d]); o += sz
        s.k, s.o, s.p, s.fo = c['KFRM'], c['OBJS'], c['PTEX'], c['FONT']; t = c['TEXT']; n, _, e = u(t, 8, 3); s.text = {k: t[o:].split(b'\0', 1)[0] for k, o in (u(t, e+12*i, 2) for i in range(n))}; s.kf = {u(s.k, 4+20*i)[0]: struct.unpack_from('<IH2xff', s.k, 8+20*i) for i in range(u(s.k, 0)[0])}
        n, _, e = u(s.o, 8, 3); s.obj = {u(s.o, e+16*i)[0]: (s.o[e+16*i+4:e+16*i+8].decode(), u(s.o, e+16*i+8)[0]) for i in range(n)}
        cnt, n, at = u(s.p, 0, 3); s.pk = [u(s.p, at+8*i, 2) for i in range(n)]; s.rec = {u(s.p, 12+40*i)[0]: (f(s.p, 16+40*i, 8), u(s.p, 48+40*i)[0]) for i in range(cnt)}; s.sheets = {}
    def picture(s, name):
        uv, p = s.rec[name]
        if p not in s.sheets:
            o, z = s.pk[p]; d = s.p[o:o+z]; hh, w = u(d, 12, 2)
            s.sheets[p] = (dxt(d[128:], w, hh, d[84:88]) if d[84:87] == b'DXT' else np.frombuffer(d[128:128+w*hh*4], np.uint8).reshape(hh, w, 4)[..., [2, 1, 0, 3]]).astype(float)
        a = s.sheets[p]; hh, w = a.shape[:2]; return a[round(min(uv[1::2])*hh):round(max(uv[1::2])*hh), round(min(uv[0::2])*w):round(max(uv[0::2])*w)]
def dxt(d, w, hh, kind):
    n = w*hh//16; r = np.frombuffer(d[:n*16], np.uint8).reshape(n, 16).astype(np.int64); a0, a1 = r[:, 0], r[:, 1]; t = np.zeros((n, 8), np.int64); t[:, 0], t[:, 1] = a0, a1
    for i in range(6): t[:, i+2] = np.where(a0 > a1, ((6-i)*a0+(i+1)*a1)//7, ((4-i)*a0+(i+1)*a1)//5 if i < 4 else (0 if i == 4 else 255))
    b = sum(r[:, 2+i] << (8*i) for i in range(6)); al = np.take_along_axis(t, np.stack([(b >> (3*i)) & 7 for i in range(16)], 1), 1)
    if kind == b'DXT3': al = np.stack([(r[:, i//2] >> (4*(i & 1)) & 15)*17 for i in range(16)], 1)
    c0, c1 = r[:, 8] | r[:, 9] << 8, r[:, 10] | r[:, 11] << 8; e = lambda c: np.stack([(c >> 11)*255//31, (c >> 5 & 63)*255//63, (c & 31)*255//31], -1); p0, p1 = e(c0), e(c1)
    P = np.stack([p0, p1, (2*p0+p1)//3, (p0+2*p1)//3], 1); ci = sum(r[:, 12+i] << (8*i) for i in range(4)); ix = np.stack([(ci >> (2*i)) & 3 for i in range(16)], 1)
    return np.concatenate([np.take_along_axis(P, ix[..., None].repeat(3, 2), 1), al[..., None]], -1).reshape(hh//4, w//4, 4, 4, 4).transpose(0, 2, 1, 3, 4).reshape(hh, w, 4)

def fonts(b):   # name -> (glyph records, line height, scale x y, its place in the file)
    r = {}; n, _, pp = u(b, 8, 3)
    for q in u(b, pp, n):
        c, k = struct.unpack_from('<HH', b, q+4); d, kd, g, kp = u(b, q+8, 4)
        r[u(b, q)[0]] = dict(glyphs=[list(struct.unpack_from('<IiiiihhHhhhH', b, g+0x24*i)) for i in range(c)], disp=u(b, d, c), kdisp=u(b, kd, k) if k else (), pairs=u(b, kp, 2*k) if k else (), unknown=u(b, q+0x18)[0], line=struct.unpack_from('<i', b, q+0x1c)[0])
    return r
def twice(a):   # a premultiplied picture at twice its size (Catmull-Rom)
    def up(a):
        n = a.shape[0]; x = (np.arange(2*n)+.5)/2-.5; i = np.floor(x).astype(int); t = (x-i)[:, None, None]; g = lambda k: a[(i+k).clip(0, n-1)]
        return g(-1)*(-.5*t+t*t-.5*t**3)+g(0)*(1-2.5*t*t+1.5*t**3)+g(1)*(.5*t+2*t*t-1.5*t**3)+g(2)*(-.5*t*t+.5*t**3)
    a = up(up(a).swapaxes(0, 1)).swapaxes(0, 1).clip(0, 255); a[..., :3] = np.minimum(a[..., :3], a[..., 3:4]); return a
def tag_parts():   # the names of a name tag's parts, without the tag's number
    import re; s = (HERE.parent/'Re-Transformed/recon/Libraries/Race/Source/HUDHashMap.cpp').read_text(encoding='latin1'); n = set(re.findall(r'm_name = "([A-Z0-9_]+)"', s))
    return sorted(m[:-2] for m in n if m.endswith('_8') and 'OPP0' in m or m == 'FLARE_ALL_START_DROPLET_8')
TAG_PARTS = tag_parts()
def two_level(names):   # the games' hash table without collisions: (first level, order of the names)
    n = len(names); B = [[] for _ in range(n)]; [B[k % n].append(k) for k in names]; disp = [0]*n; slot = [None]*n
    for b in sorted(range(n), key=lambda b: -len(B[b])):
        if not B[b]: continue
        d = 0
        while True:
            S = [(d ^ k) % n for k in B[b]]
            if len(set(S)) == len(S) and all(slot[x] is None for x in S): break
            d += 1
        disp[b] = d
        for x, k in zip(S, B[b]): slot[x] = k
    return disp, slot

class Blob:   # the file: data with places in it, which the game turns into addresses
    def __init__(s): s.b = bytearray(64); s.fix = []
    def add(s, d, align=4): s.b += bytes(-len(s.b) % align); o = len(s.b); s.b += d; return o
    def link(s, at, to): struct.pack_into('<I', s.b, at, to); s.fix.append(at)

def fit(G, S, Q, ppic):   # the scale (of the iOS version's scene) at which the Windows letters Q are as large as the iOS version's G
    def ink(G, pic, ch):   # a letter's own height
        g = next(q for q in G if q[7] == ord(ch)); a = pic(g); r = np.where(a.max(1) > 127)[0]; return r[-1]-r[0]+1
    def ipic(g): a = S.picture(g[0])[g[2]:g[2]+g[4], g[1]:g[1]+g[3]]; return a[..., :3].max(-1)
    width = lambda G, t: sum(next(q for q in G if q[7] == ord(c))[9] for c in t); have = {q[7] for q in G}; ch, t = ('L', 'LAP 2ND') if ord('L') in have else ('T', 'TAP TO')
    sy = ink(G, ipic, ch)/ink(Q, ppic, ch)/768; sx = width(G, t)/width(Q, t)/768; return min(max(sx, sy*.94), sy*1.06), sy

def build(S, h, pics, letters=None, strings=()):   # S: touch_ios.Scene; pics gets the pictures and letter pages (premultiplied); letters: the race screen's, which the introduction uses
    intro = letters is not None; SCENE = INTRO if intro else 'HUD_1PLAYER_P1\\'; KF = INTRO_KF if intro else FIRST
    I = lambda n: int(n, 16) if n[0].isdigit() else h(SCENE+n); P = Pc('track_intro/track_intro_en') if intro else Pc(); B = Blob(); kfs = []; objs = {}; roots = []; used = {}; report = []
    def frames(s, o, g):   # an object's key frames: [name, frame, colour, x y sx sy, layer.., rotation z, corner colours]
        pp, n, w, hh = s.kf[o]; z = 0x38 if g else 0x28; return w, hh, [[*u(s.k, pp+z*i, 2), s.k[pp+z*i+8:pp+z*i+12], *f(s.k, pp+z*i+12, 4), s.k[pp+z*i+28:pp+z*i+32], *f(s.k, pp+z*i+32, 2), s.k[pp+z*i+40:pp+z*i+56] if g else b''] for i in range(n)]
    KEY = {'TXTR': 8, 'TEXT': 8, 'GROP': 0, 'GORD': 0}; ORG = {'TXTR': 0x34, 'TEXT': 0x3c, 'GROP': 0x14, 'GORD': 0x20}; SIZE = {'TXTR': 0x3c, 'TEXT': 0x44, 'GROP': 0x24, 'GORD': 0x28}
    def left_out(q):   # False for a tag's place for a Facebook picture and its small arrow (iOS never shows them, and the game does not know their names)
        ty, d = S.obj[q]; n, p = u(S.o, d+0x1c, 2) if ty == 'GROP' else (0, 0); return not (ty == 'TXTR' and u(S.o, d)[0] == 0x18f68c40 or n and all(S.obj.get(k, ('',))[0] == 'TXTR' and u(S.o, S.obj[k][1])[0] == 0x472ae564 for k in u(S.o, p, n)))
    # the time attack panel's running time and the difference that pops out: each has the other's name in the iOS version (its HUDHashMap::Initialise)
    OTHER = {} if intro else {I('TIME_CENTRAL_LAP_WT'): I('TIME_CENTRAL_TOTAL_WT'), I('TIME_CENTRAL_TOTAL_WT'): I('TIME_CENTRAL_LAP_WT')}
    # the parts of the name tags 1 to 9 end in _1 to _9 in the iOS version and in _0 to _8 in the Windows one (tag 0's have no number in either)
    if not intro: OTHER.update({h(SCENE+m+'_%d' % (k+1)): h(SCENE+m+'_%d' % k) for m in TAG_PARTS for k in range(9)}); OTHER[0x906cd363] = h(SCENE+'FLARE_ALL_START_DROPLET_4')   # (tag 5's own has a name of its own there)
    def convert(i, root):   # root: (anchor's x y) for a part of the screen, None inside one
        ty, d = S.obj[i]; i = OTHER.get(i, i); g = ty == 'GORD'; w, hh, F = frames(S, u(S.o, d+KEY[ty])[0], g); ox, oy = f(S.o, d+ORG[ty], 2); D = bytearray(S.o[d:d+SIZE[ty]])
        # what the Windows version's object can be told and this one cannot: the same names at the same times
        if i in P.obj and P.obj[i][0] in KEY:
            pt, pd = P.obj[i]; have = {q[0] for q in F}
            for q in frames(P, u(P.o, pd+KEY[pt])[0], pt == 'GORD')[2]:
                if q[0] in have: continue
                a = [x for x in F if x[1] <= q[1]][-1:] or F[:1]; a = a[0]; b = next((x for x in F if x[1] > q[1]), a); t = (q[1]-a[1])/(b[1]-a[1]) if b is not a and q[1] > a[1] else 0
                n = list(a); n[0], n[1] = q[0], q[1]; n[2] = bytes(round(x+(y-x)*t) for x, y in zip(a[2], b[2]))
                for k in (3, 4, 5, 6, 8, 9): n[k] = a[k]+(b[k]-a[k])*t
                F.insert(sum(x[1] <= q[1] for x in F), n)
        if i == 0x2e4b3786:   # the finish band: over the whole of a wider screen too
            for q in F: q[3] -= .5; q[5] *= 1.8
        if i == I('SCORING_GROUP_MAIN'):
            for q in F: q[3] = F[0][3]
        if ty == 'TXTR' and len({(q[5], q[6]) for q in F}) == 1 and root is None and 'ARROW_LARGE' in NAMES.get(i, ''):   # the game sets this one's scale: made at its size
            sx, sy = F[0][5], F[0][6]; w, hh = w*sx, hh*sy; nx, ny = ox*sx, oy*sy
            for q in F: q[3] += ox-nx; q[4] += oy-ny; q[5] = q[6] = 1.
            ox, oy = nx, ny
        for q in F:
            if root is not None:
                q[3] = (LEFT+SCALE*(root[0]+q[3])*AR+(SCALE-1)*ox*AR)/W; q[4] = TOP+SCALE*(root[1]+q[4])+(SCALE-1)*oy; q[5] *= SCALE; q[6] *= SCALE
            else: q[3] *= AR/W
        if intro and root is not None and ANCHOR == 'slide':
            q = F[-1]; far = 1.465*SCALE*AR/W; F = []
            for n, t, dx in (('ANIM_ON_START' if ty == 'GROP' else 'AMIN_ON_START', 0, -far), ('ANIM_ON_END', 22, 0), ('ANIM_OFF_START', 23, 0), ('ANIM_OFF_END', 33, far)): r = list(q); r[0], r[1] = h(n), t; r[3] += dx; F.append(r)
        if intro and ty == 'TEXT':
            n = u(D, 0)[0]; sx, sy = fit(S.fonts[n]['glyphs'], S, *letters[0]); struct.pack_into('<f', D, 0x2c, f(D, 0x2c)[0]*AR/W)
            for q in F: q[5] *= sx/letters[1][1]; q[6] *= sy/letters[1][2]
            struct.pack_into('<I', D, 0, letters[1][0])
        if i == BAND: band.append(len(kfs))
        k = KF+len(kfs); kfs.append((w*AR/W, hh, g, F)); struct.pack_into('<I', D, KEY[ty], k); struct.pack_into('<2f', D, ORG[ty], ox*AR/W, oy)
        if ty == 'TXTR':
            for o in (0, 4):
                t = u(D, o)[0]
                if t and t not in P.rec and t not in S.rec: struct.pack_into('<I', D, o, 0); continue   # in neither version
                if t and (t not in P.rec or t in WHITE): used.setdefault(t, PICS+len(used)); struct.pack_into('<I', D, o, used[t])
        kids = ()
        if ty == 'TEXT' and not intro: struct.pack_into('<I', D, 0, FONTS+list(S.fonts).index(u(D, 0)[0])); struct.pack_into('<f', D, 0x2c, f(D, 0x2c)[0]*AR/W)
        if ty == 'GROP':
            n, p = u(S.o, d+0x1c, 2); kids = [q for q in (u(S.o, p, n) if n else ()) if S.obj.get(q, ('',))[0] in KEY and left_out(q)]
        for o in {'TXTR': (0x14, 0x18, 0x1c, 0x20, 0x24), 'TEXT': (0x14, 0x18, 0x1c, 0x20, 0x24), 'GROP': (8, 12), 'GORD': (12, 16, 20)}[ty]: struct.pack_into('<I', D, o, 0)
        objs[i] = (ty, D, [OTHER.get(q, q) for q in kids])
        for q in kids: convert(q, None)
    src = (HERE.parent/'Re-Transformed/recon/Libraries/Race/Source/HUDHashMap.cpp').read_text(encoding='latin1'); import re
    band = []; NAMES = {h(SCENE+m): m for m in re.findall(r'm_name = "([A-Z0-9_]+)"', src)}
    for anchor, (at, side, names) in (INTRO_PARTS if intro else PARTS).items():
        ANCHOR = anchor
        a = (0, 0)
        if anchor and anchor.startswith('ANCHOR'): a = S.at(h('HUD_1PLAYER_P1\\'+anchor), at)[3][:2]
        for n in names.split():
            assert P.obj[I(n)][0] == 'GROP' or intro, n; convert(I(n), None if anchor == 'tags' else a)
            if side: roots.append((I(n), 5 if n == 'TRACK_LOGO' else side))
    if intro: assert not used, used; roots.extend(((BAND, 3), (I('TEXT_BUTTON_1'), 1)))
    # pictures only the iOS version has, twice as large
    for t, name in used.items(): pics[name] = twice(S.picture(t))
    # letters: the same two typefaces as in the Windows version, whose letters are larger; white as on iOS
    pcf = fonts(P.fo); pages = {}; white = {}
    for j, base in enumerate(() if intro else (BOLD_PC, DIN_PC)):
        G = pcf[base]['glyphs']; x = y = row = 0; at = {}; PW = 1000
        for i, g in sorted(enumerate(G), key=lambda q: -q[1][4]):
            if not g[11] or g[3] <= 0: continue
            if x+g[3]+2 > PW: x = 0; y += row+2; row = 0
            at[i] = (x, y); x += g[3]+2; row = max(row, g[4])
        page = np.zeros((y+row, PW, 4))
        for i, (x, y) in at.items():
            g = G[i]; a = P.picture(g[0])[g[2]:g[2]+g[4], g[1]:g[1]+g[3]]; c = a[..., 3]*((a[..., :3].max(-1)-90)/110).clip(0, 1); page[y:y+a.shape[0], x:x+a.shape[1]] = c[..., None]   # without the shade and the shadow
        pics[GLYPHS+j] = page; pages[base] = (GLYPHS+j, at); white[base] = page
    iosf = {} if intro else {n: q['glyphs'] for n, q in S.fonts.items()}; made = []
    for n, G in iosf.items():
        base = DIN_PC if n in DIN else BOLD_PC; q = pcf[base]; name, at = pages[base]
        def ppic(g, at=at, q=q, base=base): x, y = at[q['glyphs'].index(g)]; return white[base][y:y+g[4], x:x+g[3], 3]
        sx, sy = fit(G, S, q['glyphs'], ppic)
        report.append('%08x %.2f/%.2f' % (n, sx*768, sy*768)); made.append((q, name, at, sx/W, sy)); 
        if base == BOLD_PC and not letters: letters = ((q['glyphs'], ppic), (FONTS+len(made)-1, sx, sy))
    # a notice (SCORING_MOVE_TEXT) slides in as far as its text is wide in the iOS version's own letters: their width to these
    notice = 0 if intro else made[u(objs[I('SCORING_MOVE_TEXT')][1], 0)[0]-FONTS][3]*W*768
    # the file
    fr = []
    for w, hh, g, F in kfs: fr.append(B.add(b''.join(struct.pack('<II4s4f4s2f', *q[:10])+q[10] for q in F)))
    ktab = B.add(b''.join(struct.pack('<IIHHff', KF+i, 0, len(k[3]), 0, k[0], k[1]) for i, k in enumerate(kfs)))
    for i, o in enumerate(fr): B.link(ktab+20*i+4, o)
    disp, order = two_level(list(objs)); data = {}
    for i, (ty, D, kids) in objs.items():
        o = data[i] = B.add(bytes(D))
        if ty == 'GROP': struct.pack_into('<II', B.b, o+0x1c, len(kids), 0); kids and B.link(o+0x20, B.add(struct.pack('<%dI' % len(kids), *kids)))
    tab = B.add(b''.join(struct.pack('<I4sII', i, objs[i][0].encode(), 0, 0) for i in order)); [B.link(tab+16*j+8, data[i]) for j, i in enumerate(order)]
    lib = B.add(struct.pack('<5I', 0, 0, len(order), 0, 0)); B.link(lib+12, B.add(struct.pack('<%dI' % len(disp), *disp))); B.link(lib+16, tab)
    fo = []
    for i, (q, name, at, sx, sy) in enumerate(made):
        G = [[name if j in at else 0, *(at.get(j, (0, 0))), *g[3:11], 1 if j in at else 0] for j, g in enumerate(q['glyphs'])]
        d = B.add(struct.pack('<%dI' % len(q['disp']), *q['disp'])); gl = B.add(b''.join(struct.pack('<IiiiihhHhhhHH', *g, 0) for g in G)); k = len(q['kdisp'])
        o = B.add(struct.pack('<IHH4IIiff', FONTS+i, len(G), k, 0, 0, 0, 0, q['unknown'], q['line'], sx, sy)); B.link(o+8, d); B.link(o+16, gl)
        if k: B.link(o+12, B.add(struct.pack('<%dI' % k, *q['kdisp']))); B.link(o+20, B.add(struct.pack('<%dI' % (2*k), *q['pairs'])))
        fo.append(o)
    disp, order = two_level([FONTS+i for i in range(len(fo))]) if fo else ([0], []); l = B.add(bytes(4*len(fo))); [B.link(l+4*j, fo[k-FONTS]) for j, k in enumerate(order)]
    fh = B.add(struct.pack('<5I', 0, 0, len(fo), 0, 0)); B.link(fh+12, B.add(struct.pack('<%dI' % len(disp), *disp))); B.link(fh+16, l)
    st = B.add(bytes(8*len(strings)))
    for i, q in enumerate(strings):
        for k in (0, 1): B.link(st+8*i+4*k, B.add(q[k]+b'\0'))
    ro = B.add(b''.join(struct.pack('<IiI', i, side, u(objs[i][1], KEY[objs[i][0]])[0]-KF) for i, side in roots)); fx = B.add(struct.pack('<%dI' % len(B.fix), *B.fix))
    struct.pack_into('<fIII', B.b, 44, notice, KF, st, len(strings)); struct.pack_into('<4s10I', B.b, 0, b'HIOS', len(B.b), fx, len(B.fix), lib, ktab, len(kfs), fh, ro, len(roots), I('TRACK_LOGO' if intro else 'POS_GROUP')); out = INTRO_OUT if intro else OUT; out.write_bytes(B.b)
    print(len(objs), 'objects,', len(kfs), 'key frame lists,', len(used), 'pictures, letters', ', '.join(report), '->', out, len(B.b) >> 10, 'KB'); return letters
