"""Writes build/gen/d3d9_thunks.inl: one host function per Direct3D 9 method, taking the game's arguments (32-bit pointers, those
beyond the eighth packed 4 bytes each on the stack) and calling DXVK's object. host/d3d9.cpp defines the ones listed in CUSTOM."""
import pathlib, re
PORT = pathlib.Path(__file__).resolve().parent; h = (PORT/'third_party/dxvk/include/native/directx/d3d9.h').read_text(encoding='utf-8', errors='replace')
CUSTOM = {'QueryInterface', 'AddRef', 'Release', 'Lock', 'Unlock', 'LockRect', 'UnlockRect', 'LockBox', 'UnlockBox', 'CreateDevice', 'Reset', 'CreateAdditionalSwapChain', 'GetPresentParameters', 'GetCreationParameters', 'Present',
          'CheckDeviceFormat', 'CreateTexture', 'CreateCubeTexture', 'CreateVolumeTexture', 'GetLevelDesc', 'GetSurfaceLevel', 'GetCubeMapSurface', 'GetVolumeLevel', 'Surface9.GetDesc', 'Volume9.GetDesc'}
LEFT_OUT = {'GetDC', 'ReleaseDC', 'GetContainer', 'RegisterSoftwareDevice', 'GetAdapterMonitor'}  # not used by the game: reported when called
out = []; kinds = []
for m in re.finditer(r'DECLARE_INTERFACE_\((\w+),\s*(\w+)\)\s*\{(.*?)\n\};', h, re.S):
    name = m[1]
    if name.endswith('Ex'): continue
    short = name[9:] if name.startswith('IDirect3D') and name != 'IDirect3D9' else 'Interface9'; kinds.append((name, short)); table = []
    for x in re.finditer(r'STDMETHOD(?:_\(([^,]+),\s*(\w+)\)|\((\w+)\))\s*\((.*?)\)\s*PURE', m[3], re.S):
        ret = (x[1] or 'HRESULT').strip(); fn = x[2] or x[3]; ps = []
        for p in re.sub(r'\bTHIS_?\b', '', x[4]).replace('\n', ' ').split(','):
            p = re.sub(r'\s+', ' ', p).strip().replace('struct ', '')
            if p: q = re.sub(r'(?<=[\s*])\w+$', '', p).strip(); ps.append((q or p).replace(' *', '*').replace('* ', '*'))
        if fn in CUSTOM or f'{short}.{fn}' in CUSTOM: table.append(f'(void*)&Custom_{fn}<{name}>' if fn in ('QueryInterface', 'AddRef', 'Release') else f'(void*)&{short}_{fn}'); continue
        if fn in LEFT_OUT or ret == 'HMONITOR': table.append(f'(void*)&NotUsed<{len(kinds)*1000+len(table)}>'); continue
        args = ['u32 self']; call = []; pre = post = ''; gpr = 1; stack = 0
        for i, t in enumerate(ps):
            if t in ('float', 'FLOAT'): args.append(f'float a{i}'); call.append(f'a{i}'); continue
            if gpr < 8: args.append(f'u32 a{i}'); gpr += 1; v = f'a{i}'
            else:
                if stack % 2 == 0: args.append(f'u64 s{stack//2}')
                v = f'u32(s{stack//2}{" >> 32" if stack % 2 else ""})'; stack += 1
            if t == 'HANDLE*': call.append('nullptr')
            elif t == 'HWND': call.append(f'Window({v})')
            elif re.fullmatch(r'IDirect3D\w+\*\*', t): pre += f' {t[:-1]} r{i} = nullptr;'; call.append(f'{v} ? &r{i} : nullptr'); post += f' if ({v}) *H<u32>({v}) = Wrap(r{i}{", true" if fn.startswith("Create") else ""});'
            elif re.fullmatch(r'IDirect3D\w+\*', t): call.append(f'Host<{t[:-1]}>({v})')
            elif t in ('REFGUID', 'REFIID'): call.append(f'*H<const GUID>({v})')
            elif t.endswith('*'): call.append(f'({t})H<void>({v})')
            else: call.append(f'({t}){v}')
        c = f'Host<{name}>(self)->{fn}({", ".join(call)})'; r = 'void' if ret == 'void' else 'u64' if ret.endswith('*') else 'u32'
        out.append(f'{r} {short}_{fn}({", ".join(args)}) {{ static Stat stat("{short}.{fn}"); Timer timer(stat);{pre} ' + (f'{c};{post} }}' if ret == 'void' else f'const u32 result = u32({c});{post} return result; }}')); table.append(f'(void*)&{short}_{fn}')
    out.append(f'void* const {short}_table[] = {{ {", ".join(table)} }};')
enum = 'enum InterfaceKind { ' + ', '.join('k' + s for _, s in kinds) + ', kKinds };\n' + '\n'.join(f'template <> struct KindOf<{n}> {{ enum {{ value = k{s} }}; }};' for n, s in kinds)
(PORT/'build/gen').mkdir(parents=True, exist_ok=True); (PORT/'build/gen/d3d9_kinds.inl').write_text(enum + '\n')
(PORT/'build/gen/d3d9_thunks.inl').write_text('\n'.join(out) + '\nstruct Table { void* const* functions; int count; const char* name; };\nconst Table kTables[kKinds] = { ' + ', '.join(f'{{ {s}_table, int(sizeof({s}_table) / sizeof(void*)), "{s}" }}' for _, s in kinds) + ' };\n')
print(len(kinds), 'interfaces,', sum(1 for l in out if '_table[]' not in l), 'methods generated')
