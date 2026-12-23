"""Makes build/music: the start screen's own small sound packages, with only its music and sounds in them, taken from the builder's own PC version.
With these it has its music from the first start on, before the player's files have been copied.
Only for the player who builds it: not to be passed on or published.  usage: python menu_music.py"""
import pathlib, struct, sys
import paths, sound_books
from bnk_look import obj, objects
from pck_look import package, chunks, u32
OUT = pathlib.Path(__file__).resolve().parent/'build/music'
EVENTS = ['Play_00_FE', 'Stop_00_FE', 'Play_Loading', 'Stop_Loading', 'Play_FE_Navigate', 'Play_FE_Select', 'Play_FE_Back', 'Play_Small_Pane_On', 'Play_Small_Pane_Off', 'Play_Blue_Box_Open', 'Play_Blue_Box_Close',
          'Play_HUD_Coin', 'Play_HUD_Fruitmachine_Spin', 'Stop_HUD_Fruitmachine_Spin', 'Play_HUD_Fruitmachine_stop01', 'Play_HUD_Fruitmachine_stop02', 'Play_HUD_Fruitmachine_stop03', 'Play_HUD_Fruitmachine_Win', 'Play_HUD_Fruitmachine_Lose']  # (as in Sound.java)
MUSIC = ['MainMenu', 'Options']
def name(s):
    h = 2166136261
    for c in s.lower().encode(): h = h*16777619 & 0xffffffff ^ c
    return h
def read(p):   # the banks and the places of the streams
    f, langs, B, S, _ = package(p); banks = []
    for i, mul, size, off, lang in B: f.seek(off*mul); banks.append((i, lang, list(chunks(f.read(size)))))
    return f, langs, banks, {i: (off*mul, size, lang) for i, mul, size, off, lang in S}
def wanted(O):
    """The objects and waves that the events reach, with the music only in the start screen's states."""
    need, waves, todo, states = set(), {}, [name(e) for e in EVENTS], {name(m) for m in MUSIC}
    if gone := [e for e in EVENTS if (4, name(e)) not in O]: sys.exit(f'these sounds are not in the PC version: {gone}')
    kinds = {4: 'events', 3: 'actions'}
    todo = [(4, i) for i in todo]
    def node(i): return next(((t, i) for t in (2, 5, 6, 7, 9, 10, 11, 12, 13) if (t, i) in O), None)
    while todo:
        k = todo.pop()
        if k is None or k in need or k not in O: continue
        need.add(k); d = O[k][0]; t = k[0]
        if t == 4: todo += [(3, a) for a in d['actions']]; continue
        if t == 3:
            if d['action'] >> 8 == 4: todo.append(node(d['target']))
            continue
        for s in ([d['src']] if t == 2 else d.get('srcs', [])): waves[s['source']] = s
        up = node(d['parent'])
        while up and up not in need: need.add(up); up = node(O[up][0]['parent'])   # (above it: only their volumes and buses count)
        if t == 12 and d['group'][1] == name('FE_Music'): todo += [node(c) for s, c in d['assoc'] if s in states]
        else: todo += [node(c) for c in d.get('children', [])]
        for r in d.get('rules', []): todo.append(node(r['trans'][0]))
    return need, waves
def objects_of(banks):
    O = {}
    for _, _, C in banks:
        for t, b in objects(dict(C).get(b'HIRC', b'\0\0\0\0')):
            if t in (2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13): O.setdefault((t, u32(b, 0)), obj(t, b))
    return O
def bank(chunks_, keep, waves):   # the same bank without what is not needed
    out = b''; D = dict(chunks_)
    index = [struct.unpack_from('<III', D.get(b'DIDX', b''), k) for k in range(0, len(D.get(b'DIDX', b'')), 12)]; index = [i for i in index if i[0] in waves and not waves[i[0]]['stream']]
    for tag, c in chunks_:
        if tag == b'HIRC':
            there = [(t, b) for t, b in objects(c) if keep(t, u32(b, 0))]
            c = struct.pack('<I', len(there)) + b''.join(struct.pack('<BI', t, len(b)) + b for t, b in there)
        elif tag == b'DIDX':
            at = 0; new = []; data = b''
            for i, o, n in index: new.append(struct.pack('<III', i, len(data), n)); data += D[b'DATA'][o:o + n]; data += b'\0'*(-len(data) % 16)
            if not new: continue
            c = b''.join(new)
        elif tag == b'DATA':
            if not index: continue
            c = data
        out += tag + struct.pack('<I', len(c)) + c
    return out, len(there) if b'HIRC' in D else 0, len(index)
def write(p, langs, banks, streams):   # (id, language, bytes) each
    text = b''; entries = []
    for i, n in langs.items(): entries.append((4 + 8*len(langs) + len(text), i)); text += n.encode('utf-16le') + b'\0\0'
    lang = struct.pack('<I', len(langs)) + b''.join(struct.pack('<II', *e) for e in entries) + text; lang += b'\0'*(-len(lang) % 4)
    sizes = len(lang), 4 + 20*len(banks), 4 + 20*len(streams); head = 24 + sum(sizes); at = head + -head % 16; tables = b''; data = b'\0'*(at - head)
    for part in banks, streams:
        tables += struct.pack('<I', len(part))
        for i, l, b in part: tables += struct.pack('<5I', i, 16, len(b), (head + len(data)) // 16, l); data += b + b'\0'*(-len(b) % 16)
    p.write_bytes(b'AKPK' + struct.pack('<5I', 16 + sum(sizes), 1, *sizes) + lang + tables + data)
if __name__ == '__main__':
    pc = paths.pc(); to = OUT/'Data/sound'; to.mkdir(parents=True, exist_ok=True)
    f, langs, banks, _ = read(pc/'sound/SoundBanks.pck'); g, glangs, _, streams = read(pc/'sound/StreamsMulti.pck')
    need, waves = wanted(objects_of(banks)); nodes = (2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13, 15)
    small = []
    for i, l, c in banks:
        b, n, m = bank(c, lambda t, k: t not in nodes or (t, k) in need, waves)
        if n or m: small.append((i, l, b))
    out = []
    for i, w in waves.items():
        if w['stream']: o, n, l = streams[i]; g.seek(o); out.append((i, l, g.read(n)))
    write(to/'SoundBanks.pck', langs, small, []); write(to/'StreamsMulti.pck', glangs, [], out)
    books = sound_books.books(pc.parent/'ASN_App_PcDx9_Final.exe')
    if not books: sys.exit("the PC version's program has no code books")
    (to/'books.bin').write_bytes(books)
    print(len(small), 'banks,', len(waves), 'waves,', sum(x.stat().st_size for x in to.iterdir()) >> 10, 'KB ->', OUT)
