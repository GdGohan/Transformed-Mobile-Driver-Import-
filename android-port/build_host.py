"""Builds the Android side of the port and a small map of the game's code for its crash reports.  usage: build_host.py"""
import concurrent.futures as cf, re, subprocess, sys
from build_guest import PORT, NDK
import art_names, gen_d3d9
art_names.main()
OUT = PORT/'build/host'; OUT.mkdir(parents=True, exist_ok=True); DX = PORT/'third_party/dxvk/include/native'
FILES = ['main', 'app', 'run', 'loader', 'lowmem', 'kernel', 'user', 'crt', 'd3d9', 'sound', 'art', 'archive', 'tilt']; APP = {'app', 'tilt', 'art', 'archive'}; CC = [str(NDK/'bin/clang++.exe'), '--target=aarch64-linux-android30']
JXR = PORT/'host/jxr'; ARC = PORT/'host/archive'; LZ = ARC/'liblzma'
MORE = {'art': ['-ffp-contract=off', '-D__ANSI__', '-DDISABLE_PERF_MEASUREMENT', '-I', str(JXR/'image/sys'), '-I', str(JXR/'common/include'), '-I', str(PORT/'build/gen')], 'archive': ['-I', str(ARC/'libarchive')]}
# the libraries that read the player's files: JPEG XR pictures (jxrlib) and .rar, .7z and .tar (libarchive, liblzma); only their reading parts
C = [*(JXR/f'image/sys/{n}.c' for n in ('adapthuff', 'image', 'strcodec', 'strPredQuant', 'strTransform')), *(JXR/f'image/decode/{n}.c' for n in ('decode', 'postprocess', 'segdec', 'strdec', 'strInvTransform', 'strPredQuantDec')), *sorted((ARC/'libarchive').glob('*.c')), *sorted(LZ.rglob('*.c'))]
HOME = f'-ffile-prefix-map={PORT}=.'   # (where it was built is nobody's business)
def old(c):
    o = OUT/f'lib_{c.stem}.o'; at = ['-D__ANSI__', '-DDISABLE_PERF_MEASUREMENT', '-Wno-error=implicit-function-declaration', '-I', JXR/'image/sys', '-I', JXR/'common/include', '-I', JXR/'image/decode'] if JXR in c.parents else ['-DHAVE_CONFIG_H', *(x for d in ('.', 'sys', 'api', 'common', 'check', 'lz', 'lzma', 'delta', 'simple', 'rangecoder') for x in ('-I', LZ/d))] if LZ in c.parents else ['-DHAVE_CONFIG_H', '-I', ARC/'libarchive', '-I', LZ/'api']
    if o.exists() and o.stat().st_mtime > max(c.stat().st_mtime, HERE_TIME): return f'lib {c.stem}', None
    return f'lib {c.stem}', subprocess.run([str(NDK/'bin/clang.exe'), '--target=aarch64-linux-android30', '-O2', '-w', '-fPIC', '-fvisibility=hidden', HOME, *map(str, at), '-c', str(c), '-o', str(o)], capture_output=True, text=True)
HERE_TIME = (PORT/'build_host.py').stat().st_mtime
def one(f): return f, subprocess.run([*CC, '-std=c++17', '-O2', '-g1', '-fPIC', HOME, '-fno-strict-aliasing', '-Wall', '-Wno-return-type-c-linkage', '-Wno-unused-function', '-Wno-unknown-pragmas', '-Wno-switch', '-Wno-misleading-indentation', '-isystem', str(DX/'directx'), '-isystem', str(DX/'windows'), *MORE.get(f, ()), '-c', str(PORT/f'host/{f}.cpp'), '-o', str(OUT/f'{f}.o')], capture_output=True, text=True)
bad = 0
with cf.ThreadPoolExecutor(7) as ex:
    for f, r in ex.map(one, FILES): bad += r.returncode != 0; print(f'--- {f}\n{r.stderr[:6000]}' if r.stderr else f'{f} ok')
    for f, r in ex.map(old, C):
        if r and r.returncode: bad += 1; print(f'--- {f}\n{r.stderr[:3000]}')
if bad: sys.exit(1)
r = subprocess.run([*CC, '-static-libstdc++', *[str(OUT/f'{f}.o') for f in FILES if f not in APP], '-lz', '-ldl', '-lm', '-lmediandk', '-lnativewindow', '-laaudio', '-o', str(OUT/'sasrt')], capture_output=True, text=True); print(r.stderr or 'linked')
q = subprocess.run([*CC, '-shared', '-static-libstdc++', '-Wl,-soname,libsasrt.so', '-Wl,-z,max-page-size=16384', '-Wl,--no-undefined', *[str(OUT/f'{f}.o') for f in FILES if f != 'main'], *[str(OUT/f'lib_{c.stem}.o') for c in C], '-Wl,--exclude-libs,ALL', '-lz', '-ldl', '-lm', '-llog', '-lmediandk', '-lnativewindow', '-landroid', '-laaudio', '-o', str(OUT/'libsasrt.so')], capture_output=True, text=True); print(q.stderr or 'app library linked')
text = (PORT/'build/game.map').read_text(errors='replace'); lines = re.findall(r'^0x\w+\s+0x\w+\s+\[\s*\d+\] _.*$', text, re.M)
(PORT/'build/game.macho.map').write_text('\n'.join(l[:300] for l in lines if int(l[:10], 16) < 0x588000), newline='\n'); sys.exit(r.returncode or q.returncode)
