"""Fetches the pictures of the last run and puts them on one sheet, build/shots/sheet.png.  usage: shots.py [columns] [first] [last]"""
import os, pathlib, struct, subprocess, sys, zlib
os.environ.setdefault('ANDROID_SERIAL', 'emulator-5554'); PORT = pathlib.Path(__file__).resolve().parent; ADB = os.environ['LOCALAPPDATA'] + '/Android/Sdk/platform-tools/adb.exe'; OUT = PORT/'build/shots'; OUT.mkdir(parents=True, exist_ok=True)
def ppm(p):
    d = p.read_bytes(); h, _, body = d.partition(b'\n'); _, w, h, _ = h.split(); return int(w), int(h), body
def png(path, w, h, rows):
    c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d)); path.write_bytes(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(b''.join(b'\0' + bytes(r) for r in rows), 3)) + c(b'IEND', b''))
def shrink(w, h, b, k): return [b''.join(b[(y*w + x)*3:(y*w + x)*3 + 3] for x in range(0, w - w % k, k)) for y in range(0, h - h % k, k)]
if __name__ == '__main__':
    for f in OUT.glob('shot_*'): f.unlink()
    subprocess.run([ADB, 'pull', '/data/local/tmp/game/save/.', str(OUT)], capture_output=True); f = sorted(OUT.glob('shot_*.ppm')); a = [int(x) for x in sys.argv[1:]] + [None]*3
    c = a[0] or 3; f = f[a[1] or 0:a[2]]; k = max(1, c - (c > 2)); rows = []
    for i in range(0, len(f), c):
        g = [shrink(*ppm(p), k) for p in f[i:i + c]]; blank = [bytes(len(g[0][0]))]*len(g[0]); g += [blank]*(c - len(g)); rows += [b''.join(r) for r in zip(*g)]
    if rows: png(OUT/'sheet.png', len(rows[0])//3, len(rows), rows)
    print(len(f), 'pictures')
