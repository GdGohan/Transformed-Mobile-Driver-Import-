"""Compiles the game's own source (Re-Transformed) to ARM64 code with 32-bit pointers, as the original program has them.

usage: python scripts/build_guest.py [filter] [-v] [-i]
  filter   a regular expression: only the files whose path matches it
  -v       names the files that failed
  -i       only files that are newer than what was made of them (headers aren't looked at)
"""
import collections
import concurrent.futures
import pathlib
import re
import sys
import time
import xml.etree.ElementTree as ElementTree

from common import BUILD, CLANGXX, PORT, RE_TRANSFORMED, TOOLCHAIN, WORKERS, include, run

RECON = RE_TRANSFORMED / 'recon'
OUT = BUILD / 'guest'
PROJECT_NAMESPACE = '{http://schemas.microsoft.com/developer/msbuild/2003}'

# Diagnostics for Windows, XAudio2, the x86 video decoder and what is for 64-bit builds: replaced in guest/src or left out.
LEFT_OUT = re.compile(r'SlRenderProbe\.cpp|SlCallStack\.cpp|CriSmpMvSoundPc|/dct/|m2vamc|m2vaprd|DataLayouts|/DataConvert/|'
                      r'SlDisplayVrr\.cpp|SlFrameLatency\.cpp')

HEADERS = include(PORT / 'guest/include', RECON, RECON / 'ATG/SumoLibraries/Sdk', RECON / 'ATG/SumoEngine/Sdk')
SYSTEM_HEADERS = include(
    PORT / 'third_party/dxvk/include/native/directx',
    TOOLCHAIN / 'sysroot/usr/include/c++/v1',
    TOOLCHAIN / 'lib/clang/21/include',
    TOOLCHAIN / 'sysroot/usr/include/aarch64-linux-android',
    TOOLCHAIN / 'sysroot/usr/include',
    option='-isystem')
FLAGS = [
    # The one target of clang that gives ARM64 code with 4-byte pointers; the game's data and save files count on those.
    '--target=arm64_32-apple-watchos9', '-mcpu=generic+lse', '-mno-outline',
    '-std=c++17', '-O2', '-g0', '-DNDEBUG',
    # as Microsoft's compiler does it
    '-fms-extensions', '-fms-volatile', '-fshort-wchar', '-fdelayed-template-parsing', '-fno-exceptions',
    '-fno-strict-aliasing', '-fno-threadsafe-statics', '-fno-sized-deallocation', '-fwrapv', '-ffp-contract=off', '-frtti',
    # Android's own headers and not Apple's
    '-nostdinc', '-U__APPLE__', '-U__MACH__', '-D__ANDROID__', '-D__BIONIC__', '-D__linux__', '-D__ANDROID_API__=30',
    '-D__ANDROID_MIN_SDK_VERSION__=30', '-DNO_GZIP',
    '-w', '-Wno-c++11-narrowing', '-Wno-address-of-temporary', '-ferror-limit=0',
    '-include', str(PORT / 'guest/include/guest_prefix.h'),
    '-include', str(RECON / 'ATG/SumoLibraries/Sdk/SlCore/Common/SlCompat.h'),
]


def sources(name_filter=''):
    """The files of Re-Transformed's Visual Studio projects, and those of the port itself."""
    with_data_layouts = 'DataLayouts' in name_filter
    found = {}
    for project in RECON.rglob('*.vcxproj'):
        if 'dxvk' in project.name.lower() or 'zlib' in str(project).lower():
            continue
        for entry in ElementTree.parse(project).iter(PROJECT_NAMESPACE + 'ClCompile'):
            name = (entry.get('Include') or '').replace('$(SartRecon)', str(RECON) + '/')
            if not name or '$(' in name or '*' in name:
                continue
            path = pathlib.Path(project.parent / name.replace('\\', '/')).resolve()
            if path.exists() and (with_data_layouts or not LEFT_OUT.search(path.as_posix())):
                found[path] = True
    for path in (PORT / 'guest/src').rglob('*.cpp'):
        found[path] = True
    return list(found)


def relative_name(source):
    return source.relative_to(PORT.parent if PORT in source.parents else RE_TRANSFORMED)


def object_file(source):
    return OUT / relative_name(source).with_suffix('.o')


def compile_one(source):
    """Returns the file's name and what the compiler had against it (None: nothing)."""
    name = relative_name(source).as_posix()
    target = object_file(source)
    if '-i' in sys.argv and target.exists() and target.stat().st_mtime > source.stat().st_mtime:
        return name, None
    target.parent.mkdir(parents=True, exist_ok=True)
    result = run(CLANGXX, *FLAGS, *HEADERS, *SYSTEM_HEADERS, '-c', source, '-o', target, encoding='utf-8')
    if result.returncode == 0:
        return name, None
    target.unlink(missing_ok=True)
    return name, result.stderr


def summary(failed):
    """The errors, the most common first, each with the first place it was met."""
    counts, places = collections.Counter(), {}
    for text in failed.values():
        in_this_file = {}
        for path, line, message in re.findall(r'^(.*?):(\d+):\d+: (?:fatal )?error: (.*)$', text, re.M):
            in_this_file.setdefault(message, f'{pathlib.Path(path).name}:{line}')
        counts.update(in_this_file.keys())
        for message, place in in_this_file.items():
            places.setdefault(message, place)
    return [f'{count:5} {message[:170]}   [{places[message]}]' for message, count in counts.most_common(45)]


def main():
    filters = [argument for argument in sys.argv[1:] if not argument.startswith('-')]
    name_filter = filters[0] if filters else ''
    jobs = [source for source in sources(name_filter) if re.search(name_filter, source.as_posix())]

    started = time.time()
    with concurrent.futures.ThreadPoolExecutor(WORKERS) as pool:
        failed = {name: errors for name, errors in pool.map(compile_one, jobs) if errors is not None}

    OUT.mkdir(parents=True, exist_ok=True)
    log = '\n'.join(f'##### {name}\n{errors}' for name, errors in failed.items())
    (OUT / 'errors.log').write_text(log, encoding='utf-8')
    print(f'{len(jobs) - len(failed)}/{len(jobs)} compiled, {len(failed)} failed, {time.time() - started:.0f}s')
    for line in summary(failed):
        print(line)
    if '-v' in sys.argv:
        print('\n'.join(list(failed)[:80]))


if __name__ == '__main__':
    main()
