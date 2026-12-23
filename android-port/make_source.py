"""Makes build/share: the port's source as it may be passed on, without anything out of the game, and checks that.  usage: python make_source.py
In it are the build's own files, and the changes to Re-Transformed and DXVK as patches; whoever builds it needs an own .ipa and PC version (paths.py)."""
import os, pathlib, re, shutil, subprocess, sys, tarfile, tempfile
import paths
HERE = pathlib.Path(__file__).resolve().parent; RE = HERE.parent/'Re-Transformed'; OUT = HERE/'build/share/android-port'
FILES = ['README.md', 'release.json', 'build.py', 'paths.py', 'art_names.py', 'take_out.py', 'check_apk.py', 'update_test.py', 'build_guest.py', 'link_guest.py', 'gen_d3d9.py', 'build_host.py', 'fetch_dxvk.py', 'build_dxvk.py', 'shader_variants.py', 'make_shaders.py', 'build_apk.py', 'make_source.py']
DIRS = ['guest', 'host', 'app']; TEXT = {'.py', '.md', '.cpp', '.h', '.inl', '.c', '.java', '.xml', '.patch', '.txt', '.commit', '.json', '.0bsd', '.in', ''}
def git(*a, cwd, env=None): return subprocess.run(['git', *map(str, a)], cwd=cwd, check=True, capture_output=True, env={**os.environ, **(env or {})}).stdout
if OUT.parent.exists(): shutil.rmtree(OUT.parent)
(OUT/'patches').mkdir(parents=True)
for f in FILES: shutil.copy2(HERE/f, OUT/f)
for d in DIRS: shutil.copytree(HERE/d, OUT/d, ignore=shutil.ignore_patterns('*.jks', '__pycache__', '*.o'))
shutil.copy2(RE/'LICENSE.txt', OUT/'LICENSE.txt'); (OUT/'.gitignore').write_text('/build/\n/third_party/\n/paths.json\n__pycache__/\n*.jks\n*.ipa\n*.apk\n', newline='\n')
with tempfile.TemporaryDirectory() as t:
    e = {'GIT_INDEX_FILE': str(pathlib.Path(t)/'index')}   # (a list of its own: the clone's stays as it is)
    base = git('merge-base', 'HEAD', 'origin/enhanced', cwd=RE).decode().strip()   # (the original; the port's own changes are committed on top of it)
    git('read-tree', base, cwd=RE, env=e); git('add', '-A', 'recon', cwd=RE, env=e); (OUT/'patches/re-transformed.patch').write_bytes(git('diff', '--cached', '--no-color', '--no-ext-diff', base, cwd=RE, env=e))
    (OUT/'patches/re-transformed.commit').write_text(base + '\n', newline='\n')
    D = pathlib.Path(t)/'dxvk'; D.mkdir(); subprocess.run([sys.executable, HERE/'fetch_dxvk.py', str(D)], check=True, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL)
    c = ('-c', 'core.autocrlf=false', '-c', 'core.safecrlf=false', '-c', 'user.name=x', '-c', 'user.email=x'); git(*c, 'init', '-q', cwd=D); git(*c, 'add', '-A', '-f', cwd=D); git(*c, 'commit', '-q', '-m', 'x', cwd=D)
    G = [f'--git-dir={D/".git"}', f'--work-tree={HERE/"third_party/dxvk"}', *c]; git(*G, 'add', '-A', '-f', cwd=HERE/'third_party/dxvk'); (OUT/'patches/dxvk.patch').write_bytes(git(*G, 'diff', '--cached', '--no-color', '--no-ext-diff', 'HEAD', cwd=HERE/'third_party/dxvk'))
# nothing out of the game, and nothing of the one who made it
me = [x for x in {os.environ.get('USERNAME', ''), pathlib.Path.home().name, paths.ipa().name} if len(x) > 3]; bad = []; n = size = 0
for f in OUT.rglob('*'):
    if not f.is_file(): continue
    b = f.read_bytes(); n += 1; size += len(b)
    if f.suffix.lower() not in TEXT and f.name not in ('.gitignore',) or b'\0' in b: bad.append(f'{f.relative_to(OUT)}: not a text file')
    if f.suffix == '.patch' and (b'\nGIT binary patch' in b or b'\nBinary files ' in b): bad.append(f'{f.relative_to(OUT)}: has a file that is not text in it')
    for w in me:
        if re.search(rb'(?<![a-z])' + re.escape(w.lower().encode()) + rb'(?![a-z])', b.lower()): bad.append(f'{f.relative_to(OUT)}: names "{w}"')
print(n, 'files,', size >> 10, 'KB ->', OUT); sys.exit('NOT FIT TO SHARE:\n  ' + '\n  '.join(bad) if bad else 0)
