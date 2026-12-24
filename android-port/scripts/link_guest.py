"""Links the ARM64 game objects to one image, build/game.macho, and lists what the host still has to provide.

Also made: build/game.macho.map, the names of the functions for crash reports, and build/undefined.txt.

usage: python scripts/link_guest.py
"""
import re

from build_guest import OUT, object_file, sources
from common import BUILD, TOOLCHAIN, run

IMAGE = BUILD / 'game.macho'
FULL_MAP = BUILD / 'game.map'
END_OF_CODE = 0x588000  # what comes after it in the image is data


def link():
    objects = [path for path in map(object_file, sources()) if path.exists()]
    object_list = OUT / 'link.rsp'
    object_list.write_text('\n'.join(f'"{path.as_posix()}"' for path in objects))
    result = run(TOOLCHAIN / 'bin/ld.lld.exe', '-flavor', 'darwin', '-arch', 'arm64_32', '-platform_version', 'watchos', '9', '9',
                 '-dylib', '-install_name', 'game.macho', '-undefined', 'dynamic_lookup', '-dead_strip',
                 '-exported_symbol', '__Z7WinMainP11HINSTANCE__S0_Pci', '-map', FULL_MAP, f'@{object_list}', '-o', IMAGE)
    (BUILD / 'link.log').write_text(result.stdout + result.stderr)
    errors = re.findall(r'error: (.*)', result.stderr)
    print('link exit', result.returncode, '-', len(objects), 'objects')
    print(len(errors), 'errors')
    print('\n'.join(errors[:25]))
    return result.returncode == 0


def write_function_names():
    lines = re.findall(r'^0x\w+\s+0x\w+\s+\[\s*\d+\] _.*$', FULL_MAP.read_text(errors='replace'), re.M)
    functions = [line[:300] for line in lines if int(line[:10], 16) < END_OF_CODE]
    (BUILD / 'game.macho.map').write_text('\n'.join(functions), newline='\n')


def write_wanted_functions():
    listed = run(TOOLCHAIN / 'bin/llvm-nm.exe', '-u', IMAGE).stdout.split()
    wanted = sorted({name for name in listed if name.startswith(('_', 'dyld'))})
    (BUILD / 'undefined.txt').write_text('\n'.join(wanted))
    return len(wanted)


if __name__ == '__main__':
    if link():
        write_function_names()
        print(f'{IMAGE.stat().st_size / 1e6:.1f} MB image, {write_wanted_functions()} functions wanted from the host')
