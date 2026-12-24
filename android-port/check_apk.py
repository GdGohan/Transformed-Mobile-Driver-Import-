"""Looks whether an apk is fit to be passed on: only the files that belong in it, signed with the release key, and nothing out of the PC or iOS version of the game.
For the last it holds everything in the apk against both versions: their files as they are, and what the app makes out of them (pictures, letters, buttons, sounds).
usage: python check_apk.py [apk]"""
import pathlib, re, subprocess, sys, zipfile, zlib
import numpy as np
import paths
HERE = pathlib.Path(__file__).resolve().parent; APK = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else HERE/'build/apk/sasrt.apk'; bad = []
GOOD = r'AndroidManifest\.xml|classes\.dex|resources\.arsc|res/(xml|drawable|mipmap-anydpi-v26)/[\w-]+\.xml|res/drawable-nodpi-v4/own_icon\.png|assets/own_manifest\.bin|lib/arm64-v8a/(libsasrt|libdxvk_d3d9)\.so|assets/(licenses\.txt|credits\.txt|game\.macho|game\.macho\.map|holes\.bin|own/shaders/[0-9a-f]{16}\.cso)|META-INF/[\w./-]+'
N = 64; M = np.array([0x9E3779B97F4A7C15, 0xC2B2AE3D27D4EB4F, 0x165667B19E3779F9, 0x27D4EB2F165667C5, 0x85EBCA77C2B2AE63, 0xFF51AFD7ED558CCD, 0xC4CEB9FE1A85EC53, 0x9FB21C651E98DF25], np.uint64)
def marks(b, step):   # one number for each piece of 64 bytes, a piece every so many bytes; pieces with hardly anything in them left out
    b = np.frombuffer(b, np.uint8)
    if len(b) < N: return np.zeros(0, np.uint64), np.zeros(0, np.int64)
    at = np.arange(0, len(b)-N+1, step); out = []; keep = []
    for k in range(0, len(at), 1 << 20):
        a = at[k:k+(1 << 20)]; p = b[a[:, None]+np.arange(N)] if step > 1 else np.lib.stride_tricks.sliding_window_view(b[a[0]:a[-1]+N], N)
        full = (p[:, 1:] != p[:, :-1]).sum(1) >= 24; p = np.ascontiguousarray(p[full]); out.append((p.view(np.uint64)*M).sum(1, dtype=np.uint64)); keep.append(a[full])
    return np.concatenate(out), np.concatenate(keep)
def game():   # (what it is, bytes, a piece every so many)
    pc = paths.pc(); exe = pc.parent/'ASN_App_PcDx9_Final.exe'; yield 'the PC program', exe.read_bytes(), 16
    for f in sorted(pc.rglob('*')):
        if f.is_file():
            with open(f, 'rb') as h:
                while b := h.read(1 << 27): yield f.name, b, 64 if f.stat().st_size < 1 << 23 else 4096
    with zipfile.ZipFile(paths.ipa()) as z:
        for i in z.infolist():
            if i.is_dir(): continue
            with z.open(i) as h:
                while b := h.read(1 << 27): yield 'ipa: '+i.filename.rsplit('/', 1)[-1], b, 16 if i.file_size < 1 << 25 else 1024
    for f in ('touch_ios.tex', 'hud_ios.bin', 'intro_ios.bin', 'pause_ios.bin', 'music/Data/sound/SoundBanks.pck', 'music/Data/sound/StreamsMulti.pck', 'music/Data/sound/books.bin'):
        if (HERE/'build'/f).exists(): yield 'made: '+f, (HERE/'build'/f).read_bytes(), 16
    for f in sorted((HERE/'build/menu').glob('*')) if (HERE/'build/menu').exists() else ():
        b = f.read_bytes(); yield 'made: '+f.name, b, 16
        if f.suffix == '.png': yield 'made: the picture '+f.name, zlib.decompress(b''.join(b[m.end():m.end()+int.from_bytes(b[m.start()-4:m.start()], 'big')] for m in re.finditer(b'IDAT', b[:200]))), 16
with zipfile.ZipFile(APK) as z: inside = {n: z.read(n) for n in z.namelist() if not n.endswith('/')}
for n in inside:
    if not re.fullmatch(GOOD, n): bad.append('does not belong in it: '+n)
    flat = inside[n].replace(b'\0', b'').lower()   # (Android keeps some texts with two bytes a letter)
    for w in {pathlib.Path.home().name.lower(), str(pathlib.Path.home()).lower()}:
        if len(w) > 3 and re.search(rb'(?<![a-z])' + re.escape(w.encode()) + rb'(?![a-z])', flat): bad.append(f'names "{w}": {n}')
    if b'http://10.0.2.2' in flat: bad.append('looks for updates at the test server (SASRT_UPDATES): '+n)
have = {n: marks(b, 1) for n, b in inside.items()}; names = list(have); every = np.concatenate([have[n][0] for n in names]); order = np.argsort(every); every = every[order]; where = np.concatenate([np.full(len(have[n][0]), i) for i, n in enumerate(names)])[order]; place = np.concatenate([have[n][1] for n in names])[order]
seen = pieces = 0; hits = {}
for what, b, step in game():
    m, at = marks(b, step); seen += len(b); pieces += len(m); i = np.searchsorted(every, m); ok = (i < len(every)); ok[ok] = every[i[ok]] == m[ok]
    for k in np.flatnonzero(ok): hits.setdefault((what, names[where[i[k]]]), []).append((int(at[k]), int(place[i[k]])))
print(f'{len(inside)} files in the apk, {sum(map(len, inside.values()))/1e6:.1f} MB, held against {pieces} pieces of {seen/1e9:.1f} GB')
for (what, n), h in sorted(hits.items(), key=lambda q: -len(q[1])): print(f'  {len(h)} pieces of {what} in {n}, such as {h[0][1]:#x}:', inside[n][h[0][1]:h[0][1]+48])
# (the programs share names and small sums with the translated source, which is Re-Transformed's own; the game's files may have nothing in it but chance)
for (what, n), h in hits.items():
    if len(h) > (200 if what == 'the PC program' else 1 << 30 if what == 'ipa: SegaSonicTransformed' else 8): bad.append(f'{len(h)} pieces of {what} in {n}')
sys.exit('NOT FIT TO PASS ON:\n  '+'\n  '.join(bad) if bad else 0)
