"""Builds the whole port: build/apk/sasrt.apk. The builder's own iOS version (.ipa) and PC version of the game are required:
to leave out of the app what is the same in the PC version's program (take_out.py), and to make sure that nothing of either is in it (check_apk.py).
usage: python build.py --ipa <file.ipa> --pc <the PC version's folder>     (the first time; later: python build.py)
       python build.py check     only looks whether everything needed is there
       python build.py install   also puts it on the connected phone"""
import argparse, os, pathlib, shutil, subprocess, sys, time
import paths
HERE = pathlib.Path(__file__).resolve().parent; RE = HERE.parent/'Re-Transformed'; PATCH = HERE/'patches'
SDK = pathlib.Path(os.environ.get('LOCALAPPDATA', ''))/'Android/Sdk'; NDK = SDK/'ndk/29.0.14206865'
a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); a.add_argument('--ipa'); a.add_argument('--pc'); a.add_argument('what', nargs='?', choices=['check', 'install']); a = a.parse_args()
paths.remember(a.ipa, a.pc); ipa, pc = paths.check(); print('iOS version:', ipa); print('PC version: ', pc, flush=True)
missing = [t for t, there in (('Windows (the pictures and shaders are made with its own libraries)', os.name == 'nt'), ("Python's numpy (pip install numpy)", __import__('importlib.util').util.find_spec('numpy')), ('git', shutil.which('git')), ('a Java JDK, 17 or newer (javac)', shutil.which('javac')),
    (f'the Android NDK 29.0.14206865 in {SDK}', NDK.exists()), ('Android SDK build-tools', (SDK/'build-tools').exists()), ('an Android SDK platform', (SDK/'platforms').exists())) if not there]
if missing: sys.exit('STOPPED: these programs are needed too:\n  ' + '\n  '.join(missing))
def run(title, *c, cwd=HERE):
    t = time.time(); r = subprocess.run([str(x) for x in c], cwd=cwd, stdin=subprocess.DEVNULL, capture_output=True, text=True, encoding='utf-8', errors='replace', env={**os.environ, 'PYTHONIOENCODING': 'utf-8'})
    if r.returncode: sys.exit(f'STOPPED at: {title}\n{(r.stdout + r.stderr)[-4000:]}')
    print(f'{title}: ok, {time.time()-t:.0f} s', flush=True); return r.stdout
def py(title, script, *c): return run(title, sys.executable, HERE/script, *c)
def wants(title, out, text):
    if text not in out: sys.exit(f'STOPPED at: {title}\n{out[-4000:]}')
if a.what == 'check': sys.exit(print('everything needed is there'))
if not RE.exists():
    commit = (PATCH/'re-transformed.commit').read_text().strip()
    run('Re-Transformed fetched', 'git', 'clone', '-q', '-c', 'core.autocrlf=false', os.environ.get('SASRT_RETRANSFORMED', 'https://github.com/Tyaap/Re-Transformed.git'), RE); run('Re-Transformed at the right version', 'git', 'checkout', '-q', commit, cwd=RE)
    run('Re-Transformed changed for Android', 'git', 'apply', '--whitespace=nowarn', PATCH/'re-transformed.patch', cwd=RE)
DX = HERE/'third_party/dxvk'
if not DX.exists():
    (HERE/'third_party/_dl').mkdir(parents=True, exist_ok=True); py('DXVK fetched', 'fetch_dxvk.py')
    # (as a repository of its own, so that git finds the files whether or not this folder is in one)
    run('DXVK prepared', 'git', 'init', '-q', cwd=DX); run('DXVK changed for Android', 'git', '-c', 'core.autocrlf=false', 'apply', '--whitespace=nowarn', PATCH/'dxvk.patch', cwd=DX)
(HERE/'build').mkdir(exist_ok=True)
wants('the game', py('the game', 'build_guest.py', '-v'), ' 0 failed'); wants('the game linked', py('the game linked', 'link_guest.py'), '0 errors')
for f in (HERE/'build/shaders').glob('*'): f.unlink()   # (only the present ones go in)
py('shaders listed', 'shader_variants.py'); py('shaders made', 'make_shaders.py', 'local')
py('graphics layer (DXVK)', 'build_dxvk.py', '-i'); py('Android side', 'build_host.py')
print(py('the app', 'build_apk.py').strip()); print(py('nothing of the game in it', 'check_apk.py').splitlines()[0])   # (it has to be fit to pass on)
if a.what == 'install': print(py('installed', 'build_apk.py', 'install').strip().splitlines()[-1])
