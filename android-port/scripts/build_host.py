"""Builds the Android side of the port (host/): the library of the app, and a program that runs the game without the app.

usage: python scripts/build_host.py
"""
import concurrent.futures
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

ONLY_IN_THE_APP = {'app.cpp', 'archive.cpp', 'tilt.cpp'}  # and everything in host/art
ONLY_IN_THE_PROGRAM = {'main.cpp'}
PART_OF_DXVK = {'vk_compat.cpp', 'wsi_android.cpp'}  # build_dxvk.py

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


def main():
    art_names.main()
    gen_d3d9.main()
    OUT.mkdir(parents=True, exist_ok=True)
    art = sorted((HOST / 'art').glob('*.cpp'))
    own = [source for source in sorted(HOST.glob('*.cpp')) if source.name not in PART_OF_DXVK] + art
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
    sys.exit(0 if program_linked and app_linked else 1)


if __name__ == '__main__':
    main()
