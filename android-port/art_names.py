"""Makes build/gen/art_names.h for host/art.cpp, out of Re-Transformed's source: the key of the game's packs and the names of the race screen's parts.  usage: python art_names.py"""
import pathlib, re
HERE = pathlib.Path(__file__).resolve().parent; RE = HERE.parent/'Re-Transformed/recon'; OUT = HERE/'build/gen/art_names.h'
def main():
    s = (RE/'ATG/SumoLibraries/Sdk/SlFile/Common/SlFileSystemPackFile.cpp').read_text(encoding='latin1'); k = re.findall(r'\d+', s[s.index('g_random[1024] =') + 16:].split('{', 1)[1].split('}', 1)[0]); assert len(k) == 1024
    n = sorted(set(re.findall(r'm_name = "([A-Z0-9_]+)"', (RE/'Libraries/Race/Source/HUDHashMap.cpp').read_text(encoding='latin1')))); assert len(n) > 100
    OUT.parent.mkdir(parents=True, exist_ok=True); t = '// made by art_names.py\nconst unsigned char kPackKey[1024] = { %s };\nconst char* const kHudNames[] = { %s };\n' % (', '.join(k), ', '.join('"%s"' % x for x in n))
    if not OUT.exists() or OUT.read_text() != t: OUT.write_text(t, newline='\n')
if __name__ == '__main__': main()
