"""Leest de spelpakketten (<naam>.toc + .M00...) van de pc-versie en van de iOS-IPA. Schrijft er nooit in.
   python packs.py list <pc|ios> <pakket> [zoekterm]      python packs.py get <pc|ios> <pakket> <pad> <uit>"""
import re, struct, sys, zipfile, pathlib
import paths
HERE = pathlib.Path(__file__).resolve().parent
APP = 'Payload/SegaSonicTransformed.app/data/pack/data/'

def _key():
    s = (HERE.parent / 'Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlFile/Common/SlFileSystemPackFile.cpp').read_text(encoding='latin1')
    k = bytes(int(x) for x in re.findall(r'\d+', s[s.index('g_random[1024] =') + 16:].split('{', 1)[1].split('}', 1)[0]))
    assert len(k) == 1024
    return bytes((x << 4 & 255) | x >> 4 for x in k)

class Pack:
    def __init__(self, where, name):
        self.where, self.name = where, name
        self.zip = zipfile.ZipFile(paths.ipa()) if where == 'ios' else None
        self.pc = paths.pc() if where != 'ios' else None
        k = _key(); t = bytearray(self._open('.toc').read())
        for i in range(len(t)): t[i] ^= k[i & 1023]
        self.count, ent, nam = struct.unpack_from('<III', t, 16)
        E = lambda i: struct.unpack_from('<IIIIII', t, ent + 24 * i)
        self.files = {}
        def walk(i, path):
            h, fl, pk, off, size, no = E(i)
            if nam:
                e = t.index(0, nam + no); n = t[nam + no:e].decode('latin1')
            else: n = '%08x' % h
            p = (path + '/' + n).strip('/') if i else ''
            if fl & 1:
                for c in range(off, off + size): walk(c, p)
            else: self.files[p] = (pk, off, size)
        walk(0, '')
    def _open(self, ext):
        return self.zip.open(APP + self.name + ext) if self.zip else open(self.pc / (self.name + ext), 'rb')
    def get(self, path):
        pk, off, size = self.files[path]
        with self._open('.M%02d' % pk) as f: f.seek(off); return f.read(size)

if __name__ == '__main__':
    cmd, where, name = sys.argv[1:4]; P = Pack(where, name)
    if cmd == 'list':
        q = (sys.argv[4] if len(sys.argv) > 4 else '').lower(); L = [(p, v) for p, v in P.files.items() if q in p.lower()]
        print(name, len(P.files), 'files', P.count, 'packs,', len(L), 'match')
        for p, v in L[:60]: print(v, p)
    else: pathlib.Path(sys.argv[5]).write_bytes(P.get(sys.argv[4]))
