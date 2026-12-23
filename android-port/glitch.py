"""Counts pictures of the last run with flat, fully saturated colour patches (broken triangles).  usage: glitch.py [first picture]"""
import pathlib, sys, importlib.util
import shots, subprocess
for f in shots.OUT.glob('shot_*'): f.unlink()
subprocess.run([shots.ADB, 'pull', '/data/local/tmp/game/save/.', str(shots.OUT)], capture_output=True)
first = int(sys.argv[1]) if len(sys.argv) > 1 else 0; out = []
for f in sorted(shots.OUT.glob('shot_*.ppm'))[first:]:
    w, h, b = shots.ppm(f); n = t = 0
    for y in range(int(h*.02), int(h*.6), 6):
        for x in range(0, w, 6):
            r, g, bl = b[(y*w + x)*3:(y*w + x)*3 + 3]; t += 1; n += (g > 150 and g > r*1.6 and g > bl*1.3) or (r > 90 and bl > 150 and g < 60) or (bl > 230 and r < 40 and g < 40)
    out.append(round(100*n/t, 1))
print(sum(v > .4 for v in out), 'of', len(out), 'broken:', out)
