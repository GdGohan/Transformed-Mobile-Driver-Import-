"""Reads Direct3D 9 shader programs: how many instructions, half precision marks, texture reads; or lists one.  usage: sm3_look.py <folder> [name start to list]"""
import ctypes as C, pathlib, struct, sys, collections
d = pathlib.Path(sys.argv[1]); dll = C.WinDLL('d3dcompiler_47.dll')
def method(p, i, r): return C.WINFUNCTYPE(r, C.c_void_p)(C.cast(C.cast(p, C.POINTER(C.c_void_p))[0], C.POINTER(C.c_void_p))[i])
def listing(b):
    p = C.c_void_p(); dll.D3DDisassemble.restype = C.c_long
    if dll.D3DDisassemble(b, C.c_size_t(len(b)), 0, None, C.byref(p)): return ''
    return C.string_at(method(p, 3, C.c_void_p)(p), method(p, 4, C.c_size_t)(p)).decode(errors='replace')
if len(sys.argv) > 2:
    for f in d.glob(sys.argv[2] + '*.sm3_dxbc'): print(f.name); print(listing(f.read_bytes()))
    sys.exit()
n = pp = tex = kill = 0; tot = collections.Counter()
for f in d.glob('fs.*.sm3_dxbc'):
    L = [l.split()[0] for l in listing(f.read_bytes()).splitlines() if l.strip() and not l.strip().startswith(('//', 'ps_', 'dcl', 'def'))]; tot['shaders'] += 1; tot['ops'] += len(L); tot['half'] += sum('_pp' in x for x in L); tot['tex'] += sum(x.startswith('tex') and x != 'texkill' for x in L); tot['with kill'] += 'texkill' in L; tot['with half'] += any('_pp' in x for x in L)
print(dict(tot))
