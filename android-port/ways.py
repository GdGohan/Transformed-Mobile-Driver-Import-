"""python ways.py <log> [least ms]: the times of the passes for each way drawn in turn (SART_LAMPTEST=0123 with SASRT_PASSTIMES=1), weighed over the race"""
import re, sys, collections
S = collections.defaultdict(lambda: collections.defaultdict(lambda: [0.0, 0.0])); n = 0
for l in open(sys.argv[1], errors='replace'):
    if 'PASSTIMES frame' in l: n += 1
    m = re.search(r'PASS ([\d.]+) ms  x([\d.]+) each [\d.]+  (.*) \[(.)\]', l)
    if m and n > int(sys.argv[3] if len(sys.argv) > 3 else 12):
        name = re.sub(r' fs\.\w+| none', '', m[3]).replace('VK_FORMAT_', '').replace('_UNORM', '').replace('_SFLOAT', 'F').replace('_UFLOAT_PACK32', ''); s = S[name][m[4]]; s[0] += float(m[1]); s[1] += float(m[2])
ways = sorted({w for v in S.values() for w in v}); frames = {w: max([v[w][1] for k, v in S.items() if 'R32F' in k and '1386' in k] or [1]) or 1 for w in ways}
print(n, 'lists; ms a frame for way', *ways); T = dict.fromkeys(ways, 0)
for k, v in S.items():
    r = {w: v[w][0]/frames[w] for w in ways}
    for w in ways: T[w] += r[w]
    if max(r.values()) >= float(sys.argv[2] if len(sys.argv) > 2 else 0.3): print(*('%6.2f' % r[w] for w in ways), k)
print(*('%6.2f' % T[w] for w in ways), 'together')
