"""Makes build/gen/art_names.h for host/art, out of Re-Transformed's source: the key of the game's packs, and the names
of the race screen's parts.

usage: python scripts/art_names.py
"""
import re

from common import BUILD, RE_TRANSFORMED, write_if_changed

PACK_READER = RE_TRANSFORMED / 'recon/ATG/SumoLibraries/Sdk/SlFile/Common/SlFileSystemPackFile.cpp'
HUD_NAMES = RE_TRANSFORMED / 'recon/Libraries/Race/Source/HUDHashMap.cpp'
OUT = BUILD / 'gen/art_names.h'


def pack_key():
    """The 1024 bytes the lists of the game's packs are scrambled with."""
    source = PACK_READER.read_text(encoding='latin1')
    table = source[source.index('g_random[1024] ='):].split('{', 1)[1].split('}', 1)[0]
    key = re.findall(r'\d+', table)
    assert len(key) == 1024
    return key


def hud_names():
    source = HUD_NAMES.read_text(encoding='latin1')
    names = sorted(set(re.findall(r'm_name = "([A-Z0-9_]+)"', source)))
    assert len(names) > 100
    return names


def main():
    key = ', '.join(pack_key())
    names = ', '.join(f'"{name}"' for name in hud_names())
    write_if_changed(OUT, '// made by art_names.py\n'
                          f'const unsigned char kPackKey[1024] = {{ {key} }};\n'
                          f'const char* const kHudNames[] = {{ {names} }};\n')


if __name__ == '__main__':
    main()
