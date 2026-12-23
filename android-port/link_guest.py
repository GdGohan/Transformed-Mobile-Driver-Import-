"""Links the ARM64 game objects to one image and lists what the host still has to provide.  usage: link_guest.py"""
import collections, os, pathlib, re, subprocess
from build_guest import PORT, ROOT, OUT, NDK, sources
BIN = NDK/'bin'; objs = []
for s in sources():
    o = OUT / s.relative_to(PORT.parent if PORT in s.parents else ROOT).with_suffix('.o')
    if o.exists(): objs.append(str(o))
rsp = OUT/'link.rsp'; rsp.write_text('\n'.join('"%s"' % o.replace('\\', '/') for o in objs))
img = PORT/'build/game.macho'
r = subprocess.run([str(BIN/'ld.lld.exe'), '-flavor', 'darwin', '-arch', 'arm64_32', '-platform_version', 'watchos', '9', '9', '-dylib', '-install_name', 'game.macho', '-undefined', 'dynamic_lookup', '-dead_strip',
  '-exported_symbol', '__Z7WinMainP11HINSTANCE__S0_Pci', '-map', str(PORT/'build/game.map'), '@' + str(rsp), '-o', str(img)], capture_output=True, text=True, errors='replace')
(PORT/'build/link.log').write_text(r.stdout + r.stderr)
print('link exit', r.returncode, '-', len(objs), 'objects'); errs = re.findall(r'error: (.*)', r.stderr); print(len(errs), 'errors'); print('\n'.join(errs[:25]))
if r.returncode == 0:
    names = re.findall(r'^0x\w+\s+0x\w+\s+\[\s*\d+\] _.*$', (PORT/'build/game.map').read_text(errors='replace'), re.M); (PORT/'build/game.macho.map').write_text('\n'.join(l[:300] for l in names if int(l[:10], 16) < 0x588000), newline='\n')  # the names for crash reports
    n = subprocess.run([str(BIN/'llvm-nm.exe'), '-u', str(img)], capture_output=True, text=True).stdout.split()
    n = sorted({x for x in n if x.startswith('_') or x.startswith('dyld')}); (PORT/'build/undefined.txt').write_text('\n'.join(n))
    print(f'{img.stat().st_size/1e6:.1f} MB image, {len(n)} functions wanted from the host')
