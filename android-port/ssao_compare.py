"""How far the quick occlusion program is from the original's (SART_SSAODUMP=save writes save/ssao<n>_raw.raw and _old.raw).  usage: python ssao_compare.py <folder>"""
import pathlib, struct, sys
import numpy as np
def load(p):
    b = p.read_bytes(); w, h, pitch = struct.unpack('<III', b[:12]); return np.frombuffer(b, np.uint8, offset=12).reshape(h, pitch)[:, :w*2].copy().view(np.float16).astype(float)
for p in sorted(pathlib.Path(sys.argv[1]).glob('*_raw.raw')):
    a, b = load(p), load(p.with_name(p.name.replace('_raw.', '_old.'))); d = np.abs(a - b)*255
    print(p.stem, a.shape, 'means %.4f %.4f' % (a.mean(), b.mean()), 'apart (of 255) mean %.4f most %.1f' % (d.mean(), d.max()), *(f'>{k}: {(d > k).mean()*100:.3f}%' for k in (1, 4, 16, 64)))
