# python perf_names.py <simpleperf report by comm,tid,dso,vaddr> : the hottest functions of the game for each thread (names from build/game.macho.map)
import bisect, re, subprocess, sys, collections
import shutil; FILT = shutil.which('c++filt') or shutil.which('llvm-cxxfilt')
syms = []
for l in open('build/game.macho.map', encoding='utf-8', errors='replace'):
    m = re.match(r'0x([0-9A-F]+)\t0x([0-9A-F]+)\t\[\s*\d+\] (.*)', l)
    if m: syms.append((int(m[1], 16), int(m[2], 16), m[3]))
syms.sort(); at = [s[0] for s in syms]; per = collections.defaultdict(collections.Counter); total = collections.Counter()
for l in open(sys.argv[1], encoding='utf-8', errors='replace'):
    m = re.match(r'([\d.]+)%\s+(\d+)\s+(\S+)\s+(\d+)\s+(.*?)\s+0x([0-9a-f]+)\s*$', l)
    if not m: continue
    n, tid, dso, v = int(m[2]), m[4], m[5], int(m[6], 16); total[tid] += n
    if dso == 'unknown' and 0x82000000 <= v < 0x83000000:
        i = bisect.bisect_right(at, v - 0x82000000) - 1; name = syms[i][2] if i >= 0 else '?'
    else: name = '[' + dso.split('/')[-1] + ']'
    per[tid][name] += n
want = [t for t, n in total.most_common(int(sys.argv[2]) if len(sys.argv) > 2 else 5)]
names = {n for t in want for n, c in per[t].most_common(22) if n.startswith('_')}
r = subprocess.run([FILT] , input='\n'.join(n[1:] for n in names), capture_output=True, text=True) if names else None
nice = dict(zip(names, r.stdout.splitlines())) if r and r.returncode == 0 else {}
for t in want:
    print(f'== thread {t}: {total[t]} samples')
    for n, c in per[t].most_common(22): print(f'  {100*c/total[t]:5.1f}%  {nice.get(n, n)[:130]}')
