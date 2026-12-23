"""Compiles the game's own source (Re-Transformed) to ARM64 with 32-bit pointers.  usage: build_guest.py [filter] [-v]"""
import collections, concurrent.futures as cf, os, pathlib, re, subprocess, sys, time, xml.etree.ElementTree as ET
PORT = pathlib.Path(__file__).resolve().parent; ROOT = PORT.parent / 'Re-Transformed'; RECON = ROOT / 'recon'
NDK = pathlib.Path(os.environ['LOCALAPPDATA']) / 'Android/Sdk/ndk/29.0.14206865/toolchains/llvm/prebuilt/windows-x86_64'
OUT = PORT / 'build/guest'; NS = '{http://schemas.microsoft.com/developer/msbuild/2003}'
INC = [PORT/'guest/include', RECON, RECON/'ATG/SumoLibraries/Sdk', RECON/'ATG/SumoEngine/Sdk']
SYS = [PORT/'third_party/dxvk/include/native/directx', NDK/'sysroot/usr/include/c++/v1', NDK/'lib/clang/21/include', NDK/'sysroot/usr/include/aarch64-linux-android', NDK/'sysroot/usr/include']
FLAGS = ['--target=arm64_32-apple-watchos9', '-std=c++17', '-O2', '-g0', '-fshort-wchar', '-fms-extensions', '-fno-exceptions', '-fno-strict-aliasing', '-fms-volatile', '-mcpu=generic+lse', '-fwrapv', '-ffp-contract=off', '-fno-threadsafe-statics',
  '-fno-sized-deallocation', '-fdelayed-template-parsing', '-mno-outline', '-nostdinc', '-U__APPLE__', '-U__MACH__', '-D__ANDROID__', '-D__BIONIC__', '-D__linux__', '-D__ANDROID_API__=30', '-D__ANDROID_MIN_SDK_VERSION__=30',
  '-DNO_GZIP', '-DNDEBUG', '-w', '-Wno-c++11-narrowing', '-Wno-address-of-temporary', '-ferror-limit=0', '-include', str(PORT/'guest/include/guest_prefix.h'), '-include', str(RECON/'ATG/SumoLibraries/Sdk/SlCore/Common/SlCompat.h')]
# diagnostics for Windows, XAudio2, the x86 video decoder and what is for 64-bit builds: replaced in guest/src or left out
EXCLUDE = re.compile(r'SlRenderProbe\.cpp|SlCallStack\.cpp|CriSmpMvSoundPc|/dct/|m2vamc|m2vaprd|DataLayouts|/DataConvert/|SlDisplayVrr\.cpp|SlFrameLatency\.cpp')
def sources():
    seen = {}
    for proj in RECON.rglob('*.vcxproj'):
        if 'dxvk' in proj.name.lower() or 'zlib' in str(proj).lower(): continue
        text = proj.read_text(encoding='utf-8-sig'); rtti = '<RuntimeTypeInfo>true' in text
        for e in ET.fromstring(text).iter(NS + 'ClCompile'):
            i = (e.get('Include') or '').replace('$(SartRecon)', str(RECON) + '/')
            if i and '$(' not in i and '*' not in i:
                p = pathlib.Path(proj.parent / i.replace('\\', '/')).resolve()
                if p.exists() and (len(sys.argv) > 1 and 'DataLayouts' in sys.argv[1] or not EXCLUDE.search(p.as_posix())): seen[p] = rtti
    for p in (PORT/"guest/src").glob("*.cpp"): seen[p] = False
    return seen
def compile_one(job):
    src, rtti = job; rel = src.relative_to(PORT.parent if PORT in src.parents else ROOT); obj = OUT / rel.with_suffix('.o'); obj.parent.mkdir(parents=True, exist_ok=True)
    if '-i' in sys.argv and obj.exists() and obj.stat().st_mtime > src.stat().st_mtime: return rel.as_posix(), 0, ''
    cmd = [str(NDK/'bin/clang++.exe'), *FLAGS, '-frtti']
    for i in INC: cmd += ['-I', str(i)]
    for i in SYS: cmd += ['-isystem', str(i)]
    r = subprocess.run(cmd + ['-c', str(src), '-o', str(obj)], capture_output=True, text=True, encoding='utf-8', errors='replace')
    if r.returncode and obj.exists(): obj.unlink()
    return rel.as_posix(), r.returncode, r.stderr
if __name__ == '__main__':
    flt = [a for a in sys.argv[1:] if not a.startswith('-')]; jobs = [(s, r) for s, r in sources().items() if not flt or re.search(flt[0], s.as_posix())]
    t = time.time(); ok = 0; bad = {}; hist = collections.Counter(); where = {}
    with cf.ThreadPoolExecutor(max(1, (os.cpu_count() or 4) - 2)) as ex:
        for rel, rc, err in ex.map(compile_one, jobs):
            if rc == 0: ok += 1; continue
            bad[rel] = err; seen = set()
            for m in re.finditer(r'^(.*?):(\d+):\d+: (?:fatal )?error: (.*)$', err, re.M):
                if m.group(3) not in seen: seen.add(m.group(3)); hist[m.group(3)] += 1; where.setdefault(m.group(3), f'{pathlib.Path(m.group(1)).name}:{m.group(2)}')
    OUT.mkdir(parents=True, exist_ok=True); (OUT/'errors.log').write_text('\n'.join(f'##### {k}\n{v}' for k, v in bad.items()), encoding='utf-8')
    print(f'{ok}/{len(jobs)} compiled, {len(bad)} failed, {time.time()-t:.0f}s')
    for msg, n in hist.most_common(45): print(f'{n:5} {msg[:170]}   [{where[msg]}]')
    if '-v' in sys.argv: print('\n'.join(list(bad)[:80]))
