"""Compares the frames SART_ONEPASS=2 saved (build/lit): how far the one lighting pass is from the separate ones; build/lit/sheet<n>.png = both and the difference x8."""
import pathlib, sys, zlib, struct
import numpy as np
D = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parent/'build/lit'
def png(path, a):
    h, w, _ = a.shape; c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(b''.join(b'\0' + r.tobytes() for r in a), 3)) + c(b'IEND', b''))
def load(p): b = p.read_bytes(); w, h = struct.unpack('<II', b[:8]); return np.frombuffer(b, np.uint8, offset=8).reshape(h, w, 4)[:, :, 2::-1].astype(int)
for one in sorted(D.glob('*_one.raw')):
    a, b = load(one), load(one.with_name(one.name.replace('_one', '_apart'))); d = np.abs(a - b); m = d.max(2)
    print(one.stem, 'mean', round(d.mean(), 4), 'most', m.max(), *(f'>{k}: {(m > k).mean()*100:.3f}%' for k in (1, 2, 4, 8, 16, 32)))
    png(D/f'sheet{one.stem[3:-4]}.png', np.concatenate([a, b, np.minimum(d*8, 255)]).astype(np.uint8))
