"""Compiles the shaders the game asked for while it ran (it does that with Windows' d3dcompiler_47.dll, which Android lacks) and
puts them back on the emulator.  usage: make_shaders.py [local]     (local: only what shader_variants.py wrote, without a phone)"""
import ctypes as C, os, pathlib, subprocess, sys
PORT = pathlib.Path(__file__).resolve().parent; ADB = pathlib.Path(os.environ['LOCALAPPDATA'])/'Android/Sdk/platform-tools/adb.exe'; OUT = PORT/'build/shaders'; OUT.mkdir(parents=True, exist_ok=True); T = '/data/local/tmp/game/shaders'
LOCAL = 'local' in sys.argv; adb = lambda *a: '' if LOCAL else subprocess.run([str(ADB), *a], capture_output=True, text=True, stdin=subprocess.DEVNULL).stdout
for n in adb('shell', f'ls {T}').split():
    if n.endswith('.hlsl') and not (OUT/n).exists(): adb('pull', f'{T}/{n}', str(OUT/n))
class Macro(C.Structure): _fields_ = [('name', C.c_char_p), ('value', C.c_char_p)]
dll = C.WinDLL('d3dcompiler_47.dll'); fn = dll.D3DCompile; fn.restype = C.c_long
def method(p, i, restype): return C.WINFUNCTYPE(restype, C.c_void_p)(C.cast(C.cast(p, C.POINTER(C.c_void_p))[0], C.POINTER(C.c_void_p))[i])
def data(p): return C.string_at(method(p, 3, C.c_void_p)(p), method(p, 4, C.c_size_t)(p))
for f in sorted(OUT.glob('*.hlsl')):
    head, _, source = f.read_bytes().partition(b'\n\n'); lines = head.split(b'\n'); macros = [l.split(b'=', 1) for l in lines[2:] if l]; m = (Macro*(len(macros) + 1))(*[Macro(a, b) for a, b in macros]); code = C.c_void_p(); err = C.c_void_p()
    r = fn(C.c_char_p(source), C.c_size_t(len(source)), None, m if macros else None, None, C.c_char_p(lines[0]), C.c_char_p(lines[1]), C.c_uint(0), C.c_uint(0), C.byref(code), C.byref(err))
    print(f.stem, lines[1].decode(), [b'='.join(x).decode() for x in macros], 'ok' if r == 0 else data(err).decode(errors='replace')[:300] if err else hex(r & 0xffffffff))
    if r == 0: f.with_suffix('.cso').write_bytes(data(code)); adb('push', str(f.with_suffix('.cso')), f'{T}/')
    elif LOCAL: sys.exit(1)
