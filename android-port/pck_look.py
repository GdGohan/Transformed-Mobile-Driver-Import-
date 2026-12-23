"""Reads Wwise file packages and sound banks of the user's own game.  usage: pck_look.py <folder with .pck>"""
import struct, sys, pathlib, collections
def u32(b, o): return struct.unpack_from('<I', b, o)[0]
def package(p):
    f = open(p, 'rb'); h = f.read(28); assert h[:4] == b'AKPK', h[:4]
    size, ver, lang, banks, streams = struct.unpack_from('<5I', h, 4); f.seek(0); head = f.read(size + 8); extern = 0; at = 24
    if lang + banks + streams + 16 < size: extern = u32(head, 24); at = 28
    L = head[at:at + lang]; langs = {}
    for i in range(u32(L, 0)):
        o, n = struct.unpack_from('<II', L, 4 + i*8); s = L[o:]; langs[n] = (s.split(b'\0')[0].decode() if s[1] else s[:64].decode('utf-16le', 'replace').split('\0')[0])
    def table(b, wide=False):
        n = u32(b, 0) if b else 0; out = []
        for i in range(n): out.append(struct.unpack_from('<IIIII', b, 4 + i*20))
        return out
    at += lang; B = table(head[at:at + banks]); at += banks; S = table(head[at:at + streams])
    return f, langs, B, S, ver
def chunks(b):
    o = 0
    while o + 8 <= len(b):
        yield b[o:o + 4], b[o + 8:o + 8 + u32(b, o + 4)]; o += 8 + u32(b, o + 4)
if __name__ == '__main__':
    for p in sorted(pathlib.Path(sys.argv[1]).glob('*.pck')):
        f, langs, B, S, ver = package(p); print(p.name, 'version', ver, langs, len(B), 'banks', len(S), 'streams')
        kinds = collections.Counter(); secs = 0; hirc = collections.Counter(); vers = collections.Counter(); media = 0
        def wave(b):
            global secs
            i = b.find(b'fmt ')
            if b[:4] in (b'RIFF', b'RIFX') and i > 0:
                fmt, ch, rate, avg, al, bits, extra = struct.unpack_from('<HHIIHHH', b, i + 8); kinds['%04x' % fmt, ch, rate, extra] += 1
            else: kinds[b[:4]] += 1
        for i, mul, size, off, lang in S: f.seek(off*mul if mul else off); wave(f.read(256))
        for i, mul, size, off, lang in B:
            f.seek(off*mul if mul else off); b = f.read(size); D = dict(chunks(b)); vers[u32(D[b'BKHD'], 0)] += 1; media += len(D.get(b'DIDX', b''))//12
            if b'DIDX' in D:
                for k in range(0, len(D[b'DIDX']), 12): m, o, n = struct.unpack_from('<III', D[b'DIDX'], k); wave(D[b'DATA'][o:o + 256])
            if b'HIRC' in D:
                h = D[b'HIRC']; o = 4
                for k in range(u32(h, 0)): hirc[h[o]] += 1; o += 5 + u32(h, o + 1)
            hirc.update({c.decode('latin1'): 1 for c in D})
        print('  bank version', dict(vers), 'media in banks', media); print('  objects', dict(hirc)); print('  waves', kinds.most_common(12))
