"""Makes build/res: the app's icon, the iOS version's own. The big picture for iTunes when the .ipa has it, else the largest icon of the app itself.
Only for the player who builds it: not to be passed on or published.  usage: python app_icon.py"""
import pathlib, struct, zipfile, zlib
import paths
OUT = pathlib.Path(__file__).resolve().parent/'build/res/drawable-nodpi'
def plain(b):  # Apple's own kind of PNG (CgBI: no zlib header, blue first) as an ordinary one; the picture is opaque
    p, data, size = 8, b'', None
    while p < len(b):
        n, t = struct.unpack('>I4s', b[p:p+8]); d = b[p+8:p+8+n]; p += 12+n
        if t == b'IHDR': size = struct.unpack('>IIBB', d[:10])
        if t == b'IDAT': data += d
    w, h, _, kind = size; c = 4 if kind == 6 else 3; raw = zlib.decompress(data, -15); before = bytearray(w*c); out = b''
    for y in range(h):
        f = raw[y*(w*c+1)]; l = bytearray(raw[y*(w*c+1)+1:(y+1)*(w*c+1)])
        for i in range(w*c):
            a, u, q = l[i-c] if i >= c else 0, before[i], before[i-c] if i >= c else 0
            if f == 4: e = a+u-q; near = min((abs(e-a), 0, a), (abs(e-u), 1, u), (abs(e-q), 2, q))[2]
            l[i] = (l[i] + (0 if f == 0 else a if f == 1 else u if f == 2 else (a+u)//2 if f == 3 else near)) & 255
        before = l; out += b'\0' + b''.join(bytes((l[x+2], l[x+1], l[x])) for x in range(0, w*c, c))
    k = lambda t, d: struct.pack('>I', len(d))+t+d+struct.pack('>I', zlib.crc32(t+d))
    return b'\x89PNG\r\n\x1a\n'+k(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))+k(b'IDAT', zlib.compress(out, 9))+k(b'IEND', b'')
def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for f in OUT.glob('icon_ios.*'): f.unlink()
    with zipfile.ZipFile(paths.ipa()) as z:
        big = z.read('iTunesArtwork') if 'iTunesArtwork' in z.namelist() else b''; name = 'iTunesArtwork'
        if big[:3] != b'\xff\xd8\xff' and (big[:8] != b'\x89PNG\r\n\x1a\n' or big[12:16] == b'CgBI'):
            name = next(n for n in z.namelist() if n.endswith('.app/AppIcon76x76@2x.png')); big = z.read(name)
            if big[12:16] == b'CgBI': big = plain(big)
    f = OUT/('icon_ios.jpg' if big[:2] == b'\xff\xd8' else 'icon_ios.png'); f.write_bytes(big); print('icon:', name, len(big) >> 10, 'KB ->', f)
if __name__ == '__main__': main()
