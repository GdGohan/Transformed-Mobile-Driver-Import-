# python perf_calls.py <report-sample text> <what the innermost file name holds>: who calls it, per thread
import bisect, re, sys, collections
syms = []
for l in open('build/game.macho.map', encoding='utf-8', errors='replace'):
    m = re.match(r'0x([0-9A-F]+)\t0x([0-9A-F]+)\t\[\s*\d+\] (.*)', l)
    if m: syms.append((int(m[1], 16), m[3]))
syms.sort(); at = [s[0] for s in syms]
def name(v, f, s):
    if f == 'unknown' and 0x82000000 <= v < 0x83000000: return syms[bisect.bisect_right(at, v - 0x82000000) - 1][1][:70]
    return '[' + f.split('/')[-1] + ']' + ('' if s == 'unknown' or s.startswith(f.split('/')[-1]) else s[:40])
c = collections.Counter(); n = collections.Counter()
for block in open(sys.argv[1], encoding='utf-8', errors='replace').read().split('\nsample:')[1:]:
    t = re.search(r'thread_id: (\d+)', block); v = re.findall(r'vaddr_in_file: ([0-9a-f]+)\s+file: (.*)\s+symbol: (.*)', block)
    if not t or not v: continue
    chain = [name(int(a, 16), f, s) for a, f, s in v]; n[t[1]] += 1
    if sys.argv[2] in chain[0]: c[t[1], ' < '.join(chain[1:7])] += 1
for (t, k), x in c.most_common(14): print(f'{t} {100*x/n[t]:5.1f}%  {k}')
