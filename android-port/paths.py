"""Where the builder's own two copies of the game are. Both are required: nothing of either comes with this source.
Taken from (the first that is there): SASRT_IPA and SASRT_PC in the environment, or paths.json, which build.py --ipa ... --pc ... writes.  usage: python paths.py   (checks both)"""
import json, os, pathlib, struct, sys, zipfile
HERE = pathlib.Path(__file__).resolve().parent; FILE = HERE/'paths.json'
APP = 'Payload/SegaSonicTransformed.app/data/pack/data/'
NEEDED_IPA = [APP+'common.toc']
NEEDED_PC = ['Frontend.toc', 'Frontend.M00', 'GameAssets.toc', 'GameData.toc', 'sound/SoundBanks.pck', 'sound/StreamsMulti.pck', '../ASN_App_PcDx9_Final.exe']
HOW = '''
This builds only with your own copies of the game:
  1. the iOS version of Sonic & All-Stars Racing Transformed, as an .ipa file (touch buttons and race screen)
  2. the PC version from Steam, its installed folder (letters here, and everything else on the phone)
Point to them once:
  python build.py --ipa "C:\\path\\to\\game.ipa" --pc "C:\\...\\steamapps\\common\\Sonic & All-Stars Racing Transformed"
'''
def stop(why): sys.exit('STOPPED: ' + why + '\n' + HOW)
def saved(): return json.loads(FILE.read_text(encoding='utf-8')) if FILE.exists() else {}
def ipa():
    p = os.environ.get('SASRT_IPA') or saved().get('ipa')
    if not p: stop('no iOS version (.ipa) given.')
    p = pathlib.Path(p)
    if not p.is_file(): stop(f'the iOS version is not there: {p}')
    if not zipfile.is_zipfile(p): stop(f'this is not an .ipa file: {p}')
    with zipfile.ZipFile(p) as z: names = set(z.namelist())
    if missing := [n for n in NEEDED_IPA if n not in names]: stop(f'this .ipa is not Sonic & All-Stars Racing Transformed, or not a whole one ({missing[0]} is missing): {p}')
    return p
def pc():   # its Data folder
    p = os.environ.get('SASRT_PC') or saved().get('pc')
    if not p: stop('no PC version given.')
    p = pathlib.Path(p); p = p if p.name.lower() == 'data' else p/'Data'
    if not p.is_dir(): stop(f'the PC version is not there: {p}')
    if missing := [n for n in NEEDED_PC if not (p/n).is_file()]: stop(f'the PC version is not complete ({missing[0]} is missing): {p}')
    return p
def remember(ipa_=None, pc_=None):
    s = saved()
    if ipa_: s['ipa'] = str(pathlib.Path(ipa_).resolve())
    if pc_: s['pc'] = str(pathlib.Path(pc_).resolve())
    if ipa_ or pc_: FILE.write_text(json.dumps(s, indent=1, ensure_ascii=False), encoding='utf-8')
def check(): return ipa(), pc()
if __name__ == '__main__': print('iOS version: %s\nPC version:  %s' % check())
