"""Makes build/menu: the pictures and letters of the app's start screen, read from the builder's own PC version (its main menu and loading screen).
Only for the player who builds it: not to be passed on or published.  usage: python menu_art.py"""
import pathlib, struct, zlib
import numpy as np
import hud_ios as H
OUT = pathlib.Path(__file__).resolve().parent/'build/menu'; OUT.mkdir(parents=True, exist_ok=True)
ICONS = {'logo': 0xd60cd5ea, 'gear': 0xf68d755e, 'card': 0x1f83b825, 'globe': 0xbd91128f, 'clock': 0xd61a5084, 'flag': 0x8b6afcee, 'ribbon': 0x73ab7fda, 'medal0': 0x475b3fd5, 'medal1': 0x73f91d3a, 'medal2': 0xccebb2ad, 'medal3': 0xb90e2a8d, 'star': 0xfd404f79}
# the slot machine of the game's loading screen, and its saving icon with the diskette
SLOT = {'slot': 0x9e5084e4, 'slot_title': 0x9bc5c18b, 'slot_bar': 0xa23275f5, 'slot_slit': 0x57bf72f1, 'coin': 0x40287b81,
        'fruit1': 0x7d85101c, 'fruit2': 0x3249e662, 'fruit3': 0x7ed33ee9, 'fruit4': 0x5e3eec07, 'fruit5': 0x7eb72907, 'fruit6': 0x5e647c16, 'fruit7': 0xe3e9c731, 'fruit8': 0x5e2d4385}
SAVING = {'save_back': 0xd497634d, 'save_ring': 0xde409f5a, 'save_star': 0x6998d7e2, 'save_disk': 0x55c1e69b}
# the parts of the game's own windows, buttons and tabs (Parts.java)
MAIN = {'tab': 0x67f914ce, 'tab_lit': 0x4034614c, 'tab_gloss': 0xc88ca39a, 'tab_frame': 0xa0488927, 'ball': 0x30359781, 'ball_lit': 0x2848959f, 'left': 0x3a4c1ca5, 'right': 0xf96317e4, 'mark': 0x4fccf415, 'mark_in': 0x9620401b}
COMMON = {'back_ball': 0x1cc872a5, 'ball_shine': 0x6fbeebcc, 'back_arrow': 0x052d29a7, 'line': 0xc8376cb6, 'line_lit': 0x9937748a, 'knob': 0x95b7de27, 'value': 0x799d3eca, 'value_gloss': 0x1c5cb5a3, 'scroll': 0xeff51a47, 'scroll_pill': 0x802d13c4}
POPUP = {'bar': 0x605ec411, 'bar_lit': 0xd648fca5, 'bar_gloss': 0x292700b9, 'bar_frame': 0x8582db65, 'box': 0x9df136ab, 'box_lit': 0x0604d640, 'box_gloss': 0x46d54d6d, 'box_frame': 0xa5b6d47c, 'edge_square': 0xa0f4a7ab, 'edge_round': 0xfb3cf121, 'edge_side': 0xf32ccfcb, 'edge_low': 0xac31ee55, 'fill_round': 0x640100d6, 'stripes': 0xb4fd9616}
LETTERS = {'bold': ('hud_elements/hud_elements_en', 0xfcab1844), 'din': ('newfe/mainfe_en', 0x5704cd65)}
def png(name, a):
    h, w, c = a.shape; k = lambda t, d: struct.pack('>I', len(d))+t+d+struct.pack('>I', zlib.crc32(t+d))
    (OUT/name).write_bytes(b'\x89PNG\r\n\x1a\n'+k(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6 if c == 4 else 2, 0, 0, 0))+k(b'IDAT', zlib.compress(b''.join(b'\0'+r.tobytes() for r in a), 9))+k(b'IEND', b''))
def sheet(p, i):
    o, z = p.pk[i]; d = p.p[o:o+z]; h, w = H.u(d, 12, 2); b = d[128:]
    if d[84:88] == b'DXT1': q = np.frombuffer(b[:w*h//2], np.uint8).reshape(-1, 8); return H.dxt(np.concatenate([np.full_like(q, 255), q], 1).tobytes(), w, h, b'DXT3')
    return H.dxt(b, w, h, d[84:88])
def letters(name, p, font):
    F = H.fonts(p.fo)[font]; G = [g for g in F['glyphs'] if g[7] < 0x180 or g[7] in (0x20ac, 0x2122, 0x2019, 0x2026)]; W = 1024; x = y = 0; row = 0; at = []
    for g in sorted(G, key=lambda g: -g[4]):
        w, h = g[3], g[4]
        if x+w+4 > W: x = 0; y += row; row = 0
        at.append((g, x+2, y+2)); x += w+4; row = max(row, h+4)
    A = np.zeros((y+row, W, 4), np.uint8); lines = ['line %d' % F['line']]
    for g, x, y in at:
        if g[3] and g[4] and g[11]: A[y:y+g[4], x:x+g[3]] = p.picture(g[0])[g[2]:g[2]+g[4], g[1]:g[1]+g[3]]
        lines.append('g %d %d %d %d %d %d %d %d' % (g[7], x, y, g[3], g[4], g[8], g[10], g[9]))
    have = {g[7] for g in G}; P = F['pairs']
    for k, v in zip(P[0::2], P[1::2]):
        if k & 0xffff in have and k >> 16 in have and v: lines.append('k %d %d %d' % (k & 0xffff, k >> 16, v-(1 << 32) if v >> 31 else v))
    png(name+'.png', A); (OUT/(name+'.txt')).write_text('\n'.join(lines), newline='\n')
if __name__ == '__main__':
    P = {n: H.Pc(n) for n in {v[0] for v in LETTERS.values()}}
    for scene, pictures in (('newfe/mainfe_en', {**ICONS, **MAIN}), ('pop_ups/pop_ups_en', POPUP), ('fruitmachine/fruitmachine_en', SLOT), ('commonprojects/commonprojects_en', {**SAVING, **COMMON})):
        p = P.get(scene) or H.Pc(scene)
        for n, k in pictures.items(): png(n+'.png', p.picture(k).round().clip(0, 255).astype(np.uint8))
    png('back.png', sheet(H.Pc('loading_frontend/loading_frontend_en'), 1)[..., :3].astype(np.uint8))
    for n, (scene, font) in LETTERS.items(): letters(n, P[scene], font)
    print(len(list(OUT.iterdir())), 'files,', sum(f.stat().st_size for f in OUT.iterdir()) >> 10, 'KB ->', OUT)
