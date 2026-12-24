"""Maakt build/pause_ios.bin: het pauzemenu van de iOS-versie, gelezen uit de eigen IPA. Alleen voor eigen gebruik, niet meesturen of publiceren.
   python -X utf8 pause_ios.py [plaatje.png]        (het plaatje laat het vel met de beeldjes zien)

Het spel laadt en tekent deze schermen met zijn eigen code (MobilePauseMenu.cpp): beide versies hebben dezelfde soort bestanden. Alles blijft dus zoals het in de
iOS-versie staat, op twee dingen na: de beeldjes staan samen op een vel dat Direct3D kan lezen, en de letters zijn de grotere van de Windows-versie
(hetzelfde lettertype, op dezelfde maat). host/art.cpp maakt op de telefoon precies hetzelfde bestand."""
import pathlib, struct, sys
import numpy as np
import hud_ios, touch_ios
from hud_ios import BOLD_PC, DIN_PC, fit, fonts, twice, two_level
from packs import Pack
from touch_ios import Scene, f, u

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE / 'build/pause_ios.bin'

MENU, OPTIONS = 'pausemenu/pausemenu_', 'ioscommonprojects/ioscommonprojects_'
SCENES = {
    MENU: (0x0849ce9d, 0x1aae6742, 0xc422ad70),                             # PAUSEMENU, PAUSE_BACKER, IN_GAME_MENUBAR
    OPTIONS: (0x64448f7d, 0x6c6c0e6c, 0x925435ad, 0xe3f99ef5, 0xb8339331),  # BUTTON_BAR, CONTROLS_OPTIONS, CONTROLS_TILT, CONTROLS_MENU, AUDIO_OPTIONS
}
# The Windows version has a BUTTON_BAR too, with parts of the same names, and it is there during a race. Of the iOS version's only the button to go back is
# taken, and it and its parts get names of their own: the old ones ^ OWN.
BUTTON_BAR, BACK_BUTTON = 0x64448f7d, touch_ios.h('BUTTON_BAR\\BACK_BUTTON')
OWN = 0x70580000
ICONS = (0xd8da74fa, 0x71101cb2, 0x194eb136)  # MenuIcon_Audio, MenuIcon_Tilt, MenuIcon_Touch (.tga): the game picks one of them
LANGUAGES = ('en', 'fr', 'ge', 'it', 'sp')

FIRST_FONT = 0x70571000                    # the names of these fonts, in the order they are met
LETTER_PAGES = {BOLD_PC: 0x70550b00, DIN_PC: 0x70550b01}
DIN_FONTS = (0x4002a581, 0xc248b6b9, 0xd0f78c6b)  # those of the iOS version's fonts that are DIN; the others are the bold one
SMALL = 100                                # pictures up to this size are made twice as large
SHEET_WIDTH, PAGE_WIDTH = 2048, 1000
SCENE_ASPECT = 4 / 3                       # these scenes are 1024 x 768
WHITE_HOLE = 0x10601bec                    # a picture that is in neither version

MAGIC = 0x44332211


class Part:
    """One file of the iOS version: its chunks, and per chunk the places of its addresses."""

    def __init__(self, name):
        packed = Pack('ios', 'common').get('ui/felores/%s.sta.sip' % name)
        streams = touch_ios.unsip(packed)
        data, pictures = packed[28], packed[36]
        self.chunks = dict(read_chunks(b''.join(streams[:data])))
        self.relocations = {}
        for (_, body) in read_chunks(b''.join(streams[data + pictures:])):
            self.relocations[body[:4].decode()] = body[4:]


def read_chunks(data):
    at = 0
    while at + 16 <= len(data) and u(data, at + 12)[0] == MAGIC:
        name, size, used = struct.unpack_from('<4sII', data, at)
        yield name.decode(), data[at + 16:at + 16 + used]
        at += size


def write_chunk(name, body):
    size = (16 + len(body) + 63) & ~63
    return (struct.pack('<4sIII', name.encode(), size, len(body), MAGIC) + body).ljust(size, b'\0')


def relocations(places):
    return b''.join(struct.pack('<II', 1, at) for at in places) + bytes(8)


def scenes(library, wanted):
    """The wanted scenes of a file: the name, the way it fits, the objects and the rest of the record."""
    for i in range(u(library, 0)[0]):
        name, count, fit_mode, first = u(library, 4 + 24 * i, 4)
        if name in wanted:
            objects = [BACK_BUTTON] if name == BUTTON_BAR else list(u(library, first, count))
            yield name, fit_mode, objects, library[4 + 24 * i + 16:4 + 24 * i + 24]


class Used:
    """What the wanted scenes of a file show: their pictures and fonts."""

    def __init__(self, scene, library, wanted):
        self.scene, self.seen = scene, set()
        self.pictures, self.fonts = [q for q in ICONS if q in scene.rec], []
        for name, _, objects, _ in scenes(library, wanted):
            for each in objects:
                self.walk(each)

    def walk(self, name):
        objects = self.scene.o
        if name in self.seen or name not in self.scene.obj:
            return
        self.seen.add(name)
        kind, at = self.scene.obj[name]
        if kind == 'TXTR':
            for picture in u(objects, at, 2):
                if picture in self.scene.rec and picture not in self.pictures:
                    self.pictures.append(picture)
        elif kind == 'TEXT':
            font = u(objects, at)[0]
            if font not in self.fonts:
                self.fonts.append(font)
        elif kind == 'GROP':
            count, children = u(objects, at + 0x1c, 2)
            for child in u(objects, children, count) if count else ():
                self.walk(child)


class Letters:
    """The two typefaces of the Windows version: white pages of letters, and where each letter is on them."""

    def __init__(self, pc):
        self.pages, self.fonts, self.at = {}, {}, {}
        packed = fonts(pc.fo)
        for base in (BOLD_PC, DIN_PC):
            glyphs = packed[base]['glyphs']
            place, height = {}, 0
            x = y = 0
            for i, g in sorted(enumerate(glyphs), key=lambda q: -q[1][4]):
                if not g[11] or g[3] <= 0:
                    continue
                if x + g[3] + 2 > PAGE_WIDTH:
                    x, y, height = 0, y + height + 2, 0
                place[i] = (x, y)
                x += g[3] + 2
                height = max(height, g[4])
            page = np.zeros((y + height, PAGE_WIDTH, 4))
            for i, (x, y) in place.items():
                g = glyphs[i]
                a = pc.picture(g[0])[g[2]:g[2] + g[4], g[1]:g[1] + g[3]]
                ink = a[..., 3] * ((a[..., :3].max(-1) - 90) / 110).clip(0, 1)  # without the shade and the shadow
                page[y:y + a.shape[0], x:x + a.shape[1]] = ink[..., None]
            self.pages[base], self.fonts[base], self.at[base] = page, packed[base], place

    def ink(self, base, glyph):
        x, y = self.at[base][self.fonts[base]['glyphs'].index(glyph)]
        return self.pages[base][y:y + glyph[4], x:x + glyph[3], 3]


def font_chunk(scene, names, letters, first):
    """The fonts of a file with the larger letters, each as large as the iOS version's own."""
    body, places = bytearray(20), []

    def add(data):
        at = len(body)
        body.extend(data)
        return at

    def link(at, to):
        struct.pack_into('<I', body, at, to)
        places.append(at)

    made = []
    for i, name in enumerate(names):
        base = DIN_PC if name in DIN_FONTS else BOLD_PC
        font, at = letters.fonts[base], letters.at[base]
        across, down = fit(scene.fonts[name]['glyphs'], scene, font['glyphs'], lambda g: letters.ink(base, g))
        glyphs = b''
        for j, g in enumerate(font['glyphs']):
            shown = j in at
            glyphs += struct.pack('<IiiiihhHhhhHH', LETTER_PAGES[base] if shown else 0, *at.get(j, (0, 0)), *g[3:11], shown, 0)
        table = add(struct.pack('<%dI' % len(font['disp']), *font['disp']))
        glyphs = add(glyphs)
        line = round(scene.fonts[name]['line'] / 768 / down)  # the distance between two lines as on iOS
        kerned = len(font['kdisp'])
        here = add(struct.pack('<IHH4IIiff', first + i, len(font['glyphs']), kerned, 0, 0, 0, 0, font['unknown'], line, across / SCENE_ASPECT, down))
        link(here + 8, table)
        link(here + 16, glyphs)
        if kerned:
            link(here + 12, add(struct.pack('<%dI' % kerned, *font['kdisp'])))
            link(here + 20, add(struct.pack('<%dI' % (2 * kerned), *font['pairs'])))
        made.append(here)
    displacements, order = two_level([first + i for i in range(len(names))])
    struct.pack_into('<I', body, 8, len(names))
    link(12, add(struct.pack('<%dI' % len(names), *displacements)))
    table = add(bytes(4 * len(names)))
    for i, name in enumerate(order):
        link(table + 4 * i, made[name - first])
    link(16, table)
    return bytes(body), relocations(places)


def make_sheet(pictures):
    """Puts the pictures side by side on one sheet: the sheet, and per picture its box."""
    boxes, x, y, height = {}, 1, 1, 0
    for name, a in sorted(pictures.items(), key=lambda q: (-q[1].shape[0], q[0])):
        h, w = a.shape[:2]
        if x + w + 1 > SHEET_WIDTH:
            x, y, height = 1, y + height + 2, 0
        boxes[name] = (x, y, w, h)
        x += w + 2
        height = max(height, h)
    sheet = np.zeros(((y + height + 64) & ~63, SHEET_WIDTH, 4))
    for name, (x, y, w, h) in boxes.items():
        sheet[y:y + h, x:x + w] = pictures[name]
    return sheet, boxes


def picture_chunk(sheet, boxes):
    """A texture pack of the game with one sheet (ST_TexturePack.h)."""
    h, w = sheet.shape[:2]
    alpha = sheet[..., 3:4]
    colour = np.where(alpha > .5, sheet[..., :3] * 255 / np.maximum(alpha, .5), 255).clip(0, 255)
    pixels = np.concatenate([colour[..., [2, 1, 0]], alpha], -1).round().clip(0, 255).astype(np.uint8).tobytes()
    dds = struct.pack('<4s7I44x8I5I', b'DDS ', 124, 0x100f, h, w, w * 4, 0, 0, 32, 0x41, 0, 32, 0xff0000, 0xff00, 0xff, 0xff000000, 0x1000, 0, 0, 0, 0) + pixels
    records = b''
    for name, (x, y, pw, ph) in boxes.items():
        corners = (x, y, x + pw, y, x + pw, y + ph, x, y + ph)
        records += struct.pack('<I8fI', name, *(v / (w, h)[k & 1] for k, v in enumerate(corners)), 0)
    package = 12 + len(records)
    body = struct.pack('<III', len(boxes), 1, package) + records + struct.pack('<II', package + 8, len(dds)) + dds
    return body, relocations((8, package))


def parts_of(scene, name):
    """An object and all that is in it."""
    kind, at = scene.obj[name]
    count, children = u(scene.o, at + 0x1c, 2) if kind == 'GROP' else (0, 0)
    return [name] + [q for child in (u(scene.o, children, count) if count else ()) for q in parts_of(scene, child)]


def rename(objects, scene, names):
    """Gives objects names of their own: in the table, and where others refer to them."""
    def renamed(at, count=1):
        for k in range(at, at + 4 * count, 4):
            name = u(objects, k)[0]
            struct.pack_into('<I', objects, k, name ^ OWN if name in names else name)

    for kind, at in scene.obj.values():
        if kind in ('TEXT', 'TXTR'):
            renamed(at + 0x0c, 2)
        elif kind in ('GORD', 'GNRC'):
            renamed(at + 4, 2)
        elif kind == 'GROP':
            renamed(at + 4)
            count, children = u(objects, at + 0x1c, 2)
            renamed(children, count)
    count, displacements, table = u(objects, 8, 3)
    entries = {}
    for i in range(count):
        renamed(table + 16 * i)
        entries[u(objects, table + 16 * i)[0]] = bytes(objects[table + 16 * i:table + 16 * i + 16])
    first_level, order = two_level(list(entries))
    struct.pack_into('<%dI' % count, objects, displacements, *first_level)
    objects[table:table + 16 * count] = b''.join(entries[name] for name in order)


def object_chunk(part, scene, names, first):
    """The objects, with the names that this file gives to the fonts."""
    objects = bytearray(part.chunks['OBJS'])
    for kind, at in scene.obj.values():
        font = u(objects, at)[0]
        if kind == 'TEXT' and font in names:
            struct.pack_into('<I', objects, at, first + names.index(font))
        if kind == 'TXTR' and font == WHITE_HOLE:
            struct.pack_into('<I', objects, at, 0)
    if BACK_BUTTON in scene.obj:
        rename(objects, scene, parts_of(scene, BACK_BUTTON))
    return bytes(objects), part.relocations['OBJS']


def scene_chunk(library, wanted):
    """Only the wanted scenes: the Windows version has some of the others too."""
    records, lists, places = b'', b'', []
    at = 4 + 24 * len(wanted)
    for name, fit_mode, objects, rest in scenes(library, wanted):
        own = OWN if name == BUTTON_BAR else 0
        places.append(4 + len(records) + 12)
        records += struct.pack('<4I', name ^ own, len(objects), fit_mode, at + len(lists)) + rest
        lists += struct.pack('<%dI' % len(objects), *(q ^ own for q in objects))
    return struct.pack('<I', len(wanted)) + records + lists, relocations(places)


def make():
    letters = Letters(hud_ios.Pc())
    files, first = [], FIRST_FONT
    for name, wanted in SCENES.items():
        part, scene = Part(name + 'en'), Scene(name + 'en')
        used = Used(scene, part.chunks['SCNE'], wanted)
        pictures = {}
        for picture in used.pictures:
            a = scene.picture(picture)
            if min(a.shape[:2]) > 0:
                pictures[picture] = twice(a) if max(a.shape[:2]) <= SMALL else a
        for base in {DIN_PC if q in DIN_FONTS else BOLD_PC for q in used.fonts}:
            pictures[LETTER_PAGES[base]] = letters.pages[base]
        sheet, boxes = make_sheet(pictures)
        chunks = [('PTEX', *picture_chunk(sheet, boxes)), ('KFRM', part.chunks['KFRM'], part.relocations['KFRM']), ('OBJS', *object_chunk(part, scene, used.fonts, first)),
                  ('SCNE', *scene_chunk(part.chunks['SCNE'], wanted)), ('FONT', *font_chunk(scene, used.fonts, letters, first))]
        files.append(chunks)
        first += len(used.fonts)
        print(name, len(used.seen), 'objects,', len(used.pictures), 'pictures, sheet', sheet.shape[1::-1], ', fonts', ['%08x' % q for q in used.fonts])
        if len(sys.argv) > 1:
            touch_ios.write_png(sys.argv[1].replace('.png', '_%d.png' % len(files)), sheet)
    for language in LANGUAGES:
        for name in SCENES:
            part = Part(name + language)
            files.append([('TEXT', part.chunks['TEXT'], part.relocations['TEXT'])])

    # the file: a mark, how many files, and of each its place and size, and those of its addresses
    out = bytearray((8 + 16 * len(files) + 63) & ~63)
    struct.pack_into('<4sI', out, 0, b'PIOS', len(files))
    for i, chunks in enumerate(files):
        data = b''.join(write_chunk(name, body) for name, body, _ in chunks)
        fixes = b''.join(write_chunk('RELO', name.encode() + places) for name, _, places in chunks)
        struct.pack_into('<4I', out, 8 + 16 * i, len(out), len(data), len(out) + len(data), len(fixes))
        out += data + fixes
    OUT.write_bytes(out)
    print(OUT, len(out) >> 10, 'KB')


if __name__ == '__main__':
    make()
