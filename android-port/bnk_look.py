"""Takes the sound banks (version 72) of the user's own game apart; every object must come out at exactly its size.  usage: bnk_look.py [object id to show ...]"""
import struct, sys, pathlib, collections
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent)); from pck_look import package, chunks, u32
SOUND = 'C:/Program Files (x86)/Steam/steamapps/common/Sonic & All-Stars Racing Transformed/Data/sound'
class R:
    def __init__(s, b): s.b, s.o = b, 0
    def g(s, f):
        v = struct.unpack_from('<' + f, s.b, s.o); s.o += struct.calcsize('<' + f); return v if len(v) > 1 else v[0]
    def left(s): return len(s.b) - s.o
def bundle(r, ranged=False):
    n = r.g('B'); ids = [r.g('B') for _ in range(n)]
    return {i: (r.g('ff') if ranged else r.g('4s')) for i in ids}
def value(raw): i = struct.unpack('<i', raw)[0]; f = struct.unpack('<f', raw)[0]; return i if i == 0 or not 1e-6 < abs(f) < 1e7 else round(f, 4)
def points(r, n): return [r.g('ffI') for _ in range(n)]
def rtpcs(r): return [dict(rtpc=r.g('I'), param=r.g('I'), curve=r.g('I'), scaling=r.g('B'), points=points(r, r.g('H'))) for _ in range(r.g('H'))]
def source(r):
    d = dict(plugin=r.g('I'), stream=r.g('I'), source=r.g('I'), file=r.g('I'))
    if d['stream'] != 1: d['offset'], d['size'] = r.g('II')
    d['bits'] = r.g('B')
    if d['plugin'] & 15 == 2: d['param'] = r.g('%ds' % r.g('I'))
    return d
def base(r):
    d = {}; d['fxover'] = r.g('B'); n = r.g('B'); d['fx'] = []
    if n: d['bypass'] = r.g('B'); d['fx'] = [r.g('BIBB') for _ in range(n)]
    d['bus'], d['parent'], d['prio_over'], d['prio_dist'] = r.g('IIBB')
    d['props'] = {k: value(v) for k, v in bundle(r).items()}; d['ranges'] = bundle(r, True)
    d['pos_over'] = r.g('B')
    if d['pos_over']:
        d['is3d'] = r.g('B')
        if not d['is3d']: d['panner'] = r.g('B')
        else:
            d['postype'], d['atten'], d['spatial'] = r.g('IIB')
            if d['postype'] == 2:
                d['path'] = r.g('IBIB'); d['vertices'] = [r.g('fffI') for _ in range(r.g('I'))]; n = r.g('I'); d['paths'] = [r.g('II') for _ in range(n)]; d['spread'] = [r.g('ff') for _ in range(n)]
            elif d['postype'] == 3: d['dynamic'] = r.g('B')
    d['aux'] = r.g('BBBB')
    if d['aux'][3]: d['auxes'] = r.g('IIII')
    d['adv'] = r.g('BBBHBBBB')
    d['states'] = []
    for _ in range(r.g('I')):
        g, sync = r.g('IB'); d['states'].append((g, sync, [r.g('II') for _ in range(r.g('H'))]))
    d['rtpcs'] = rtpcs(r); d['feedback'] = r.g('I')
    return d
def children(r): return [r.g('I') for _ in range(r.g('I'))]
def music(r):
    d = base(r); d['children'] = children(r); d['meter'] = r.g('ddfBB'); d['meterflag'] = r.g('B'); d['stingers'] = [r.g('IIIIII') for _ in range(r.g('I'))]; return d
def rules(r):
    out = []
    for _ in range(r.g('I')):
        t = dict(src=r.g('i'), dst=r.g('i')); t['out'] = r.g('iIiIIB'); t['into'] = r.g('iIiIIHB'); t['has'] = r.g('BB'); t['trans'] = r.g('IiIiiIiBB') ; out.append(t)
    return out
def exceptions(r): return [r.g('IB') for _ in range(r.g('I'))]
def obj(t, b):
    r = R(b); d = dict(type=t, id=r.g('I'))
    if t == 1: d['props'] = {k: value(v) for k, v in bundle(r).items()}
    elif t == 2: d['src'] = source(r); d.update(base(r))
    elif t == 3:
        d['action'], d['target'], d['isbus'] = r.g('HIB'); d['props'] = {k: value(v) for k, v in bundle(r).items()}; d['ranges'] = bundle(r, True); k = d['action'] >> 8
        if k == 4: d['fade'], d['bank'] = r.g('BI')
        elif k in (1, 2, 3): d['fade'] = r.g('B'); d['extra'] = r.g('B') if k in (2, 3) else 0; d['except'] = exceptions(r)
        elif k in (6, 7, 8, 9, 0xa, 0xb, 0xc, 0xd, 0xe, 0xf, 0x20, 0x30): d['fade'] = r.g('B'); d['val'] = (r.g('Bfff') if k not in (6, 7) else ()); d['except'] = exceptions(r)
        elif k in (0x13, 0x14): d['fade'] = r.g('B'); d['val'] = r.g('Bfff'); d['except'] = exceptions(r)
        elif k in (0x12, 0x19): d['val'] = r.g('II')
        elif k in (0x1a, 0x1b): d['val'] = r.g('BB'); d['except'] = exceptions(r)
        elif k == 0x1e: d['val'] = r.g('BfffB'); d['except'] = exceptions(r)
    elif t == 4: d['actions'] = children(r)
    elif t == 5: d.update(base(r)); d['how'] = r.g('HfffHBBBBBBBB'); d['children'] = children(r); d['list'] = [r.g('II') for _ in range(r.g('H'))]
    elif t == 6:
        d.update(base(r)); d['group'] = r.g('IIIB'); d['children'] = children(r); d['switches'] = [(r.g('I'), children(r)) for _ in range(r.g('I'))]; d['how'] = [r.g('IBBIii') for _ in range(r.g('I'))]
    elif t == 7: d.update(base(r)); d['children'] = children(r)
    elif t == 9:
        d.update(base(r)); d['children'] = children(r); d['layers'] = []
        for _ in range(r.g('I')): l = dict(id=r.g('I'), rtpcs=rtpcs(r), rtpc=r.g('I')); l['children'] = [(r.g('I'), points(r, r.g('I'))) for _ in range(r.g('I'))]; d['layers'].append(l)
    elif t == 10: d.update(music(r)); d['duration'] = r.g('d'); d['markers'] = [(r.g('Id'), r.g('%ds' % r.g('I')) ) for _ in range(r.g('I'))]
    elif t == 11:
        d['srcs'] = [source(r) for _ in range(r.g('I'))]; n = r.g('I'); d['clips'] = [r.g('IIdddd') for _ in range(n)]
        if n: d['subtracks'] = r.g('I')
        d['auto'] = [(r.g('II'), points(r, r.g('I'))) for _ in range(r.g('I'))]; d.update(base(r)); d['tracktype'], d['look'] = r.g('Ii')
    elif t == 12: d.update(music(r)); d['rules'] = rules(r); d['group'] = r.g('IIIB'); d['assoc'] = [r.g('II') for _ in range(r.g('I'))]
    elif t == 13:
        d.update(music(r)); d['rules'] = rules(r); d['list'] = [r.g('IIIIhIHBB') for _ in range(r.g('I'))]
    elif t == 14:
        d['cone'] = r.g('ffff') if r.g('B') else None; d['use'] = r.g('bbbb'); d['curves'] = [(r.g('B'), points(r, r.g('H'))) for _ in range(r.g('B'))]; d['rtpcs'] = rtpcs(r)
    else: return d, 0
    return d, r.left()
def banks():
    for p in sorted(pathlib.Path(SOUND).glob('*.pck')):
        if p.name in ('StreamsFra.pck', 'StreamsGer.pck', 'StreamsIta.pck', 'StreamsSpa.pck'): continue
        f, langs, B, S, v = package(p)
        for i, mul, size, off, lang in B: f.seek(off*mul); yield p.name, i, dict(chunks(f.read(size)))
def objects(h):
    o = 4
    for k in range(u32(h, 0)): n = u32(h, o + 1); yield h[o], h[o + 5:o + 5 + n]; o += 5 + n
if __name__ == '__main__':
    want = {int(a) for a in sys.argv[1:]}; ok = collections.Counter(); bad = collections.Counter(); shown = collections.Counter(); seen = set()
    for p, i, D in banks():
        for t, b in objects(D.get(b'HIRC', b'\0\0\0\0')):
            if (t, u32(b, 0)) in seen: continue
            seen.add((t, u32(b, 0)))
            try: d, left = obj(t, b); e = left
            except Exception as x: d, e = {}, str(x)[:40]
            if e == 0: ok[t] += 1
            else:
                key = (t, d.get('action', 0) >> 8); bad[key] += 1; shown[key] += 1
                if shown[key] <= 2 and not want: print('TYPE', key, 'len', len(b), 'left', e, {k: v for k, v in d.items() if k != 'rtpcs'} if d else b[:160].hex())
            if u32(b, 0) in want: print(d)
    print('good', dict(ok)); print('bad', dict(bad))
