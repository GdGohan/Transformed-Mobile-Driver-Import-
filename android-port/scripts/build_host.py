"""Builds the Android side of the port (host/): the library of the app, and a program that runs the game without the app.

usage: python scripts/build_host.py
"""
import concurrent.futures
import re
import sys

import art_names
import gen_d3d9
from common import ANDROID_TARGET, BUILD, CLANG, CLANGXX, PORT, WORKERS, include, run

HOST = PORT / 'host'
OUT = BUILD / 'host'
DXVK_HEADERS = PORT / 'third_party/dxvk/include/native'
JXRLIB = HOST / 'jxr'
LIBARCHIVE = HOST / 'archive/libarchive'
LIBLZMA = HOST / 'archive/liblzma'

ONLY_IN_THE_APP = {'app.cpp', 'archive.cpp', 'frame_cost.cpp', 'performance_hints.cpp', 'speed_test.cpp',
                   'tilt.cpp'}  # and everything in host/art
ONLY_IN_THE_PROGRAM = {'main.cpp', 'test_input.cpp'}
# What the image asks for and nothing may give: the insides of the game's own movie player, which never runs (host/movie).
NOT_MADE = re.compile(r'_(DCT_|mpvcdec_|mpvidct_|mpvlib_|mpvmc_|mpvsl_)\w+')
PART_OF_DXVK = {'vk_compat.cpp', 'vk_empty_slots.cpp', 'wsi_android.cpp'}  # compiled by build_dxvk.py

NO_BUILD_PATHS = f'-ffile-prefix-map={PORT}=.'  # where it was built is nobody's business
OWN_FLAGS = ['-std=c++17', '-O2', '-g1', '-fPIC', NO_BUILD_PATHS, '-fno-strict-aliasing', '-Wall', '-Wno-return-type-c-linkage',
             '-Wno-unused-function', '-Wno-unknown-pragmas', '-Wno-switch',
             *include(DXVK_HEADERS / 'directx', DXVK_HEADERS / 'windows', option='-isystem')]
LIBRARY_FLAGS = ['-O2', '-w', '-fPIC', '-fvisibility=hidden', NO_BUILD_PATHS]
JXR_FLAGS = ['-D__ANSI__', '-DDISABLE_PERF_MEASUREMENT', *include(JXRLIB / 'image/sys', JXRLIB / 'common/include')]
ART_FLAGS = [*JXR_FLAGS, '-ffp-contract=off', *include(BUILD / 'gen')]  # the same pictures on every device


def jxrlib_sources():
    """JPEG XR pictures: only what reads them."""
    shared = ('adapthuff', 'image', 'strcodec', 'strPredQuant', 'strTransform')
    decoder = ('decode', 'postprocess', 'segdec', 'strdec', 'strInvTransform', 'strPredQuantDec')
    return [JXRLIB / f'image/sys/{name}.c' for name in shared] + [JXRLIB / f'image/decode/{name}.c' for name in decoder]


def library_flags(source):
    if JXRLIB in source.parents:
        return [*JXR_FLAGS, '-Wno-error=implicit-function-declaration', *include(JXRLIB / 'image/decode')]
    if LIBLZMA in source.parents:
        folders = ('.', 'sys', 'api', 'common', 'check', 'lz', 'lzma', 'delta', 'simple', 'rangecoder')
        return ['-DHAVE_CONFIG_H', *include(*(LIBLZMA / folder for folder in folders))]
    return ['-DHAVE_CONFIG_H', *include(LIBARCHIVE, LIBLZMA / 'api')]


def own_flags(source):
    if source.parent.name == 'art':
        return ART_FLAGS
    if source.name == 'archive.cpp':
        return include(LIBARCHIVE)
    return []


def object_file(source):
    return OUT / f'{"lib_" if source.suffix == ".c" else ""}{source.stem}.o'


def compile_own(source):
    result = run(CLANGXX, ANDROID_TARGET, *OWN_FLAGS, *own_flags(source), '-c', source, '-o', object_file(source))
    return source, result.returncode, result.stderr


def compile_library(source):
    """The libraries' sources hardly ever change: built again only when they or this script did."""
    target = object_file(source)
    newest = max(source.stat().st_mtime, (PORT / 'scripts/build_host.py').stat().st_mtime)
    if target.exists() and target.stat().st_mtime > newest:
        return source, 0, ''
    result = run(CLANG, ANDROID_TARGET, *LIBRARY_FLAGS, *library_flags(source), '-c', source, '-o', target)
    return source, result.returncode, result.stderr


def link(target, objects, *options):
    result = run(CLANGXX, ANDROID_TARGET, '-static-libstdc++', *options, *objects,
                 '-lz', '-ldl', '-lm', '-lmediandk', '-lnativewindow', '-laaudio', '-o', OUT / target)
    print(result.stderr or f'{target} linked')
    return result.returncode == 0


def missing_functions(library):
    """What the game asks for (link_guest.py lists it) and the host doesn't have; in the game such a call gives 0."""
    wanted = BUILD / 'undefined.txt'
    if not wanted.exists():
        return []
    names = set(re.findall(rb'(?<=\0)_\w+(?=\0)', library.read_bytes()))
    return [name for name in wanted.read_text().split() if name.encode() not in names and not NOT_MADE.fullmatch(name)]


def main():
    art_names.main()
    gen_d3d9.main()
    OUT.mkdir(parents=True, exist_ok=True)
    art = sorted((HOST / 'art').glob('*.cpp'))
    parts = sorted([*HOST.glob('*.cpp'), *HOST.glob('movie/*.cpp'), *HOST.glob('sound/*.cpp')])
    own = [source for source in parts if source.name not in PART_OF_DXVK] + art
    libraries = [*jxrlib_sources(), *sorted(LIBARCHIVE.glob('*.c')), *sorted(LIBLZMA.rglob('*.c'))]

    failed = False
    with concurrent.futures.ThreadPoolExecutor(WORKERS) as pool:
        results = [*pool.map(compile_own, own), *pool.map(compile_library, libraries)]
    for source, code, messages in results:
        failed = failed or code != 0
        if messages:
            print(f'--- {source.name}\n{messages[:6000]}')
    if failed:
        sys.exit(1)
    print(len(own), 'files of the port and', len(libraries), 'of the libraries ok')

    program = [object_file(source) for source in own if source not in art and source.name not in ONLY_IN_THE_APP]
    app = [object_file(source) for source in [*own, *libraries] if source.name not in ONLY_IN_THE_PROGRAM]
    program_linked = link('sasrt', program)
    app_linked = link('libsasrt.so', app, '-shared', '-Wl,-soname,libsasrt.so', '-Wl,-z,max-page-size=16384',
                      '-Wl,--no-undefined', '-Wl,--exclude-libs,ALL', '-llog', '-landroid')
    if not (program_linked and app_linked):
        sys.exit(1)
    if missing := missing_functions(OUT / 'libsasrt.so'):
        sys.exit('THE GAME ASKS FOR FUNCTIONS THAT THE HOST DOES NOT HAVE: ' + ' '.join(missing))


if __name__ == '__main__':
    main()
