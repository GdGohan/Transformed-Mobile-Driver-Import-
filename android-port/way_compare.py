"""python way_compare.py <folder> [more folders]: the frames SART_ONEPASS=5 saved (lit<n>_<way>.raw), each way against R (every pixel for itself): the share of pixels further off than some steps of 255, and where it is worst (<n>_<way>.png: R, the way, the difference x8)"""
import pathlib, struct, sys, zlib
import numpy as np
def png(path, a):
    h, w, _ = a.shape; c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(b''.join(b'\0' + r.tobytes() for r in a), 3)) + c(b'IEND', b''))
def load(p): b = p.read_bytes(); w, h = struct.unpack('<II', b[:8]); return np.frombuffer(b, np.uint8, offset=8).reshape(h, w, 4)[:, :, 2::-1].astype(int)
for D in map(pathlib.Path, sys.argv[1:]):
    S = {}
    for f in sorted(D.glob('lit*_R.raw')):
        if f.stat().st_size < 9: continue
        a = load(f)
        for g in sorted(D.glob(f.name.replace('_R', '_[!R]'))):
            if g.stat().st_size != f.stat().st_size: continue   # (stopped while writing)
            b = load(g); d = np.abs(a - b); m = d.max(2); w = g.stem[-1]; S.setdefault(w, []).append([d.mean()] + [(m > k).mean()*100 for k in (2, 4, 8, 16, 32)])
            k = 212; t = m[:m.shape[0]//k*k, :m.shape[1]//k*k].reshape(m.shape[0]//k, k, -1, k).astype(float); s = (t**2).mean((1, 3)); y, x = np.unravel_index(s.argmax(), s.shape); y *= k; x *= k
            cut = lambda q: np.repeat(np.repeat(q[y:y+k, x:x+k], 3, 0), 3, 1); png(D/f'{f.stem[3:-2]}_{w}.png', np.concatenate([cut(a), cut(b), np.minimum(cut(d)*8, 255)], 1).astype(np.uint8))
    print(D.name, len(next(iter(S.values()), [])), 'frames'); [print('  way', w, 'mean %.4f' % np.mean([q[0] for q in v]), *('>%d: %.3f%%' % (k, np.mean([q[i+1] for q in v])) for i, k in enumerate((2, 4, 8, 16, 32)))) for w, v in S.items()]
