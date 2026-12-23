"""Takes out of build/game.macho every stretch that is, byte for byte, also in the PC version's program (its ready-made shaders, tables and texts, which Re-Transformed's source has too):
the app puts them back out of the player's own program (app/java/nl/sasrt/Image.java).  -> build/share_image/game.macho, holes.bin
holes.bin: how many (int32), the sha256 of the stretches one after the other, the sha256 of the whole image, and for each its place in the image, in the program and its length (int32).
usage: python take_out.py"""
import hashlib, pathlib, struct
import numpy as np
import paths
HERE = pathlib.Path(__file__).resolve().parent; OUT = HERE/'build/share_image'; K = 32; LEAST = 40
def main():
    raw = (HERE/'build/game.macho').read_bytes(); exe = (paths.pc().parent/'ASN_App_PcDx9_Final.exe').read_bytes(); g = np.frombuffer(raw, np.uint8); e = np.frombuffer(exe, np.uint8)
    M = np.random.default_rng(1).integers(1, 1 << 63, K//8, dtype=np.uint64)*2+1; win = np.lib.stride_tricks.sliding_window_view; h = lambda b: (np.ascontiguousarray(win(b, K)).view(np.uint64)*M).sum(1, dtype=np.uint64)
    E = h(e); order = np.argsort(E, kind='stable'); E = E[order]; G = h(g); at = np.minimum(np.searchsorted(E, G), len(E)-1); hit = E[at] == G
    k = np.flatnonzero(hit); rich = np.concatenate([(win(g, K)[p, 1:] != win(g, K)[p, :-1]).sum(1) >= 8 for p in np.array_split(k, max(1, len(k) >> 18))]); k = k[rich]
    out = bytearray(raw); holes = []; end = 0
    for a in k:
        if a < end: continue
        b = int(order[at[a]]); a = int(a); n = K
        if raw[a:a+n] != exe[b:b+n]: continue
        while a > end and b and raw[a-1] == exe[b-1]: a -= 1; b -= 1; n += 1
        while True:
            m = min(4096, len(raw)-a-n, len(exe)-b-n)
            if m <= 0: break
            d = np.flatnonzero(g[a+n:a+n+m] != e[b+n:b+n+m]); n += int(d[0]) if len(d) else m
            if len(d): break
        if n >= LEAST: holes.append((a, b, n)); out[a:a+n] = bytes(n); end = a+n
    back = bytearray(out)
    for a, b, n in holes: back[a:a+n] = exe[b:b+n]
    assert bytes(back) == raw
    OUT.mkdir(parents=True, exist_ok=True); (OUT/'game.macho').write_bytes(out)
    (OUT/'holes.bin').write_bytes(struct.pack('<i', len(holes))+hashlib.sha256(b''.join(exe[b:b+n] for a, b, n in holes)).digest()+hashlib.sha256(raw).digest()+b''.join(struct.pack('<3i', *x) for x in holes))
    print(f'taken out of the image: {sum(n for _, _, n in holes)} bytes in {len(holes)} stretches')
if __name__ == '__main__': main()
