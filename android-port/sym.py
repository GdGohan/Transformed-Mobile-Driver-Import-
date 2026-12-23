"""Names for the host frames in build/run.log's crash report, given that one of them lies in a function.  usage: sym.py <part of the function's name> <frame number> [program]"""
import re, subprocess, sys
from build_guest import NDK, PORT
exe = str(PORT/('build/host/' + (sys.argv[3] if len(sys.argv) > 3 else 'sasrt'))); t = open(PORT/'build/run.log', errors='replace').read(); fr = {int(n): int(a, 16) & 0xffffffffffff for n, a in re.findall(r'#(\d+) host 0x([0-9a-f]+)', t)}
fr = {n: a & 0x7fffffffff for n, a in fr.items()}
for l in subprocess.run([str(NDK/'bin/llvm-nm.exe'), '-S', '-C', exe], capture_output=True, text=True).stdout.splitlines():
    m = re.match(r'(\w+) (\w+) [tT] (.*)', l)
    if m and sys.argv[1] in m[3]:
        lo, n = int(m[1], 16), int(m[2], 16)
        for off in range(lo & ~3, lo + n, 4):
            if (fr[int(sys.argv[2])] - off) % 4096 == 0:
                base = fr[int(sys.argv[2])] - off; got = subprocess.run([str(NDK/'bin/llvm-symbolizer.exe'), '-e', exe, '-C', '-f', '-p', *[hex(a - base - 4) for a in fr.values() if 0 < a - base < 0x800000]], capture_output=True, text=True).stdout
                print('---', m[3], hex(off)); print('\n'.join(x[:260] for x in got.splitlines() if x.strip()))
