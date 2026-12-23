"""Builds DXVK's Direct3D 9 for Android arm64 (libdxvk_d3d9.so) from its meson lists.  usage: build_dxvk.py [-i]"""
import collections, concurrent.futures as cf, os, pathlib, re, subprocess, sys, time
PORT = pathlib.Path(__file__).resolve().parent; DX = PORT/'third_party/dxvk'; SUB = DX/'subprojects/dxbc-spirv'; OUT = PORT/'build/dxvk'; GEN = OUT/'gen'
NDKR = pathlib.Path(os.environ['LOCALAPPDATA'])/'Android/Sdk/ndk/29.0.14206865'; NDK = NDKR/'toolchains/llvm/prebuilt/windows-x86_64'; GLSLC = NDKR/'shader-tools/windows-x86_64/glslc.exe'
WORK = max(1, (os.cpu_count() or 4) - 2); INCR = '-i' in sys.argv
def meson(d, pat):
    t = re.sub(r"if platform == 'windows'.*?endif", '', (d/'meson.build').read_text(), flags=re.S)
    return [d/m for m in re.findall(r"'([\w/]+\.(?:%s))'" % pat, t)]
shaders = [s for d in ('dxvk', 'd3d9') for s in meson(DX/'src'/d, 'vert|frag|comp')]
srcs = [s for d in ('util', 'spirv', 'vulkan', 'dxvk', 'd3d9') for s in meson(DX/'src'/d, 'cpp|c')] + [DX/'src/wsi/wsi_platform.cpp', PORT/'host/wsi_android.cpp', PORT/'host/vk_compat.cpp']
srcs += [s for s in meson(SUB, 'cpp') if 'dxbc' != s.parent.name]
GEN.mkdir(parents=True, exist_ok=True)
# (the version holds a sum of the translator's sources: the phone throws its stored programs away when the translation changes)
import zlib as _z; _s = 0
for _f in sorted([DX/'src/d3d9/d3d9_shader.cpp', *(SUB/'sm3').glob('*.cpp'), *(SUB/'ir/passes').glob('*.cpp')]): _s = _z.crc32(_f.read_bytes(), _s)
_v = f'#pragma once\n#define DXVK_VERSION "v3.2.1-android-{_s:08x}"\n'
if not (GEN/'version.h').exists() or (GEN/'version.h').read_text() != _v: (GEN/'version.h').write_text(_v); [o.unlink() for o in (PORT/'build/dxvk/obj').glob('*') if any(k in o.name for k in ('dxvk_shader_cache', 'dxvk_instance', 'hud_item'))]
(GEN/'buildenv.h').write_text('#pragma once\n#define DXVK_TARGET "aarch64"\n#define DXVK_COMPILER "clang"\n#define DXVK_COMPILER_VERSION "21"\n')
def shader(s):
    out = GEN/(s.stem + '.h')
    if INCR and out.exists(): return ''
    r = subprocess.run([str(GLSLC), '--target-env=vulkan1.3', '-mfmt=num', str(s), '-o', '-'], capture_output=True, text=True)
    if r.returncode: return f'{s.name}: {r.stderr[:400]}'
    out.write_text('#pragma once\n#include <cstdint>\nconst uint32_t %s[] = {%s};\n' % (s.stem, r.stdout.strip()))
    return ''
INC = [GEN, PORT/'host', DX/'include', DX/'include/vulkan/include', DX/'include/spirv/include', DX/'include/native', DX/'include/native/windows', DX/'include/native/directx', DX/'src', DX/'src/d3d9', DX/'src/dxvk', DX/'src/dxvk/hud', SUB, SUB/'submodules/spirv_headers/include']
FL = ['--target=aarch64-linux-android30', '-O2', '-fPIC', '-ffunction-sections', '-fvisibility=hidden', '-DNDEBUG', '-DDXVK_WSI_ANDROID', '-DNOMINMAX', '-DDXBC_SPV_ENABLE_SM3', '-DDXBC_SPV_ENABLE_SPIRV', '-w', '-ferror-limit=15']
def comp(s):
    o = OUT/'obj'/(re.sub(r'[\\/:]', '_', os.path.relpath(s, PORT)) + '.o'); o.parent.mkdir(parents=True, exist_ok=True)
    d = o.with_suffix('.d')   # (what it was made from, headers too)
    if INCR and o.exists() and d.exists() and all(pathlib.Path(f).exists() and pathlib.Path(f).stat().st_mtime <= o.stat().st_mtime for f in re.findall(r'(?:\\ |[^\s\\]|\\(?=[^\s]))+', d.read_text().split(': ', 1)[1].replace('\\\n', ' ')) for f in [f.replace('\\ ', ' ')]): return s, o, 0, ''
    cpp = s.suffix == '.cpp'
    r = subprocess.run([str(NDK/'bin'/('clang++.exe' if cpp else 'clang.exe')), *FL, *(['-std=c++17'] if cpp else []), *sum((['-I', str(i)] for i in INC), []), '-MMD', '-MF', str(o.with_suffix('.d')), '-c', str(s), '-o', str(o)], capture_output=True, text=True, errors='replace')
    if r.returncode and o.exists(): o.unlink()
    return s, o, r.returncode, r.stderr
t = time.time()
with cf.ThreadPoolExecutor(WORK) as ex:
    bad = [e for e in ex.map(shader, shaders) if e]; print(f'{len(shaders)-len(bad)}/{len(shaders)} shaders'); print('\n'.join(bad))
    res = list(ex.map(comp, srcs))
fails = [r for r in res if r[2]]; (OUT/'errors.log').write_text('\n'.join(f'##### {r[0]}\n{r[3]}' for r in fails), encoding='utf-8')
print(f'{len(res)-len(fails)}/{len(res)} sources, {time.time()-t:.0f}s')
h = collections.Counter(m for r in fails for m in set(re.findall(r'(?:fatal )?error: (.*)', r[3])))
for m, n in h.most_common(20): print(n, m[:170])
if fails or bad: sys.exit(1)
rsp = OUT/'link.rsp'; rsp.write_text('\n'.join('"%s"' % r[1].as_posix() for r in res)); so = OUT/'libdxvk_d3d9.so'
r = subprocess.run([str(NDK/'bin/clang++.exe'), '--target=aarch64-linux-android30', '-shared', '-static-libstdc++', '-Wl,--gc-sections', '-Wl,--no-undefined', '-Wl,-z,max-page-size=16384', '-Wl,--version-script=' + str(DX/'src/d3d9/d3d9.sym'), '-Wl,--undefined-version', '@' + str(rsp), '-landroid', '-llog', '-ldl', '-o', str(so)], capture_output=True, text=True, errors='replace')
print('link', r.returncode, r.stderr[:3000]); print(f'{so.stat().st_size/1e6:.1f} MB' if so.exists() else '')
