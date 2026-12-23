"""Makes the other kinds of a shader the game asked for (it stops at the first missing one).  usage: shader_kinds.py <name of a build/shaders file> KIND=0 KIND=1 ...   then: make_shaders.py"""
import pathlib, re, sys
d = pathlib.Path(__file__).resolve().parent/'build/shaders'; b = (d/(sys.argv[1] + '.hlsl')).read_bytes()
for m in sys.argv[2:]:
    k = m.split('=')[0].encode(); t = re.sub(rb'(?m)^' + k + rb'=.*$', m.encode(), b, count=1); h = 14695981039346656037
    for c in t: h = ((h ^ c) * 1099511628211) & (1 << 64) - 1
    (d/f'{h:016x}.hlsl').write_bytes(t); print(f'{h:016x}', m)
