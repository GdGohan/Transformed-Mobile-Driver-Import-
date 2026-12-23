"""Writes every variant the game can ask for of its own shaders (from the sources inside build/game.macho) to build/shaders, for make_shaders.py to compile.  usage: python shader_variants.py"""
import pathlib, re, sys
PORT = pathlib.Path(__file__).resolve().parent; OUT = PORT/'build/shaders'; OUT.mkdir(parents=True, exist_ok=True); b = (PORT/'build/game.macho').read_bytes()
def source(start):   # the whole text that starts so
    i = b.index(start); assert b.count(start) == 1, start; return b[i:b.index(b'\0', i)]
def name(key):
    h = 14695981039346656037
    for c in key: h = (h ^ c)*1099511628211 & 0xffffffffffffffff
    return '%016x' % h
def add(text, *macros, target='ps_3_0'):
    key = '\n'.join(['main', target, *macros, '', '']).encode()+text; p = OUT/(name(key)+'.hlsl'); new = not p.exists(); p.write_bytes(key); wanted.add(p.stem)
    if new: print('new', p.stem, target, *macros)
wanted = set()
shadow = source(b'float4 gSampleOffset : register(c7);\nfloat4 filterA[2]')
for kind in '012':
    for packed in '01':
        for points in '57': add(shadow, 'KIND='+kind, 'PACKED='+packed, 'POINTS='+points, *(['FOUR=1'] if packed+points == '05' else []))
for kind in '0123456': add(source(b'sampler2D colour : register(s13);\nsampler2D depth : register(s14);'), 'WATER='+kind)
grade = source(b'float4 grey : register(c37);'); [add(grade, 'QUICK='+q, *m) for q in '01' for m in ([], ['MOTION_BLUR=1'])]  # (0: SART_TONEQUICK=0)
add(source(b'sampler2D lum : register(s15);'), target='ps_2_0')
add(source(b'sampler2D rawDepth : register(s0);'))
light = source(b'#ifndef TEST\n#define TEST 0'); [add(light, 'VOLUMES='+v, 'BROAD='+w, 'HEIGHT='+x) for v in '01' for w in '0123' for x in '01']; add(light, 'VOLUMES=0', 'BROAD=3', 'HEIGHT=0', 'HALF=1')
for m in re.finditer(rb'(?<=\0)struct Vertex \{ float4 pos[^\0]+', b): add(m.group(), target='vs_3_0')
for m in re.finditer(rb'(?<=\0)struct Out\s*\{ float4 pos : POSITION[^\0]+', b): add(m.group(), target='vs_3_0')   # SlAntiAliasing.cpp's
if '-t' in sys.argv: [add(light, 'VOLUMES=1', 'BROAD='+b, 'HEIGHT=0', 'TEST='+t) for b, t in ('20', '36')]  # (SART_LIGHTWAYS, for measuring)
for m in re.finditer(rb'(?<=\0)struct In\n?[^\0]{300,}', b):
    if b'main(' in m.group(): [add(m.group(), 'REACH='+r) for r in '12']
print(len(wanted), 'variants;', 'others here:', *sorted(p.stem for p in OUT.glob('*.hlsl') if p.stem not in wanted))
