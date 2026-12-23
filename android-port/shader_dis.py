"""Direct3D's own reading of dumped programs (DXVK_SHADER_DUMP_PATH).  usage: dis.py <folder>: writes <name>.asm next to each"""
import ctypes as C, pathlib, sys
dll = C.WinDLL('d3dcompiler_47.dll'); fn = dll.D3DDisassemble; fn.restype = C.c_long
def m(p, i, r): return C.WINFUNCTYPE(r, C.c_void_p)(C.cast(C.cast(p, C.POINTER(C.c_void_p))[0], C.POINTER(C.c_void_p))[i])
n = bad = 0
for f in pathlib.Path(sys.argv[1]).glob('*.sm3_dxbc'):
    d = f.read_bytes(); out = C.c_void_p(); r = fn(d, C.c_size_t(len(d)), 0, None, C.byref(out))
    if r: bad += 1; continue
    f.with_suffix('.asm').write_bytes(C.string_at(m(out, 3, C.c_void_p)(out), m(out, 4, C.c_size_t)(out))); n += 1
print(n, 'read,', bad, 'not')
