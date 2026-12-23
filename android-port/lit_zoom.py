"""lit_zoom.py <folder> <n> <out.png>: the part of sheet n where the one-step light (left) and the original (right) differ most, x3"""
import sys, pathlib, numpy as np
f, n, out = sys.argv[1:4]
sys.argv = ['x', 'build/none']
import lit_compare as l
D = pathlib.Path(f); a = l.load(D/f'lit{n}_one.raw'); b = l.load(D/f'lit{n}_apart.raw'); m = np.abs(a-b).max(2)
h = m[:480, :1100].reshape(8, 60, 11, 100).mean((1, 3)); y, x = np.unravel_index(h.argmax(), h.shape)
y = min(max(y*60-60, 0), 508-200); x = min(max(x*100-100, 0), 1108-300)
print(x, y, 'signed', (a-b).mean())
l.png(pathlib.Path(out), np.concatenate([a[y:y+200, x:x+300], b[y:y+200, x:x+300]], 1).repeat(3, 0).repeat(3, 1).astype(np.uint8))
