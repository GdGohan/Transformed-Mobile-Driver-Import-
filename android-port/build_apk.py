"""Makes build/apk/sasrt.apk from the built libraries, the game's image and app/. Nothing out of either version of the game goes in: the app takes what it needs
from the player's own copies, on the phone (host/art.cpp). check_apk.py looks whether that is so.
The version and the page where new versions are come from release.json. It is signed with the key in ../release-key when that is there, else with one made here.
usage: build_apk.py [install]     (install: on the phone; a real device is chosen before the emulator)"""
import os, pathlib, shutil, subprocess, sys, zipfile
import hashlib, json, re, struct, zlib
import take_out
take_out.main()
PORT = pathlib.Path(__file__).resolve().parent; SDK = pathlib.Path(os.environ['LOCALAPPDATA'])/'Android/Sdk'; TOOLS = sorted((SDK/'build-tools').iterdir())[-1]; JAR = sorted((SDK/'platforms').iterdir())[-1]/'android.jar'
OUT = PORT/'build/apk'; NDK = SDK/'ndk/29.0.14206865/toolchains/llvm/prebuilt/windows-x86_64/bin'
def run(*a, **k):
    r = subprocess.run([str(x) for x in a], capture_output=True, text=True, **k)
    if r.returncode: sys.exit(f'{pathlib.Path(str(a[0])).name}: {r.stdout[-3000:]}{r.stderr[-3000:]}')
    return r.stdout
def licenses():   # what is in the app and by whose leave
    A = PORT/'host/archive'; parts = [('The game: Re-Transformed (https://github.com/Tyaap/Re-Transformed), changed for Android; and the rest of this app. The source comes with every release.', PORT.parent/'Re-Transformed/LICENSE.txt'), ('DXVK', PORT/'third_party/dxvk/LICENSE'), ('jxrlib', PORT/'host/jxr/LICENSE'), ('libarchive', A/'libarchive/COPYING'), ('liblzma', A/'liblzma/COPYING.0BSD')]
    return '\n\n'.join(f'{"="*20} {n}\n\n{p.read_text(encoding="utf-8", errors="replace").strip()}' for n, p in parts)+'\n'
shutil.rmtree(OUT/'work', ignore_errors=True); (OUT/'work/classes').mkdir(parents=True); W = OUT/'work'; bat = lambda n: TOOLS/(n + '.bat')
REL = json.loads((PORT/'release.json').read_text(encoding='utf-8')); VERSION = os.environ.get('SASRT_VERSION', REL['version']); N = [int(x) for x in VERSION.split('.')]; CODE = sum(n*k for n, k in zip(N, (10000, 100, 1))); assert len(N) < 4 and all(0 <= n < 100 for n in N)
page = os.environ.get('SASRT_UPDATES', f"https://api.github.com/repos/{REL['github']}/releases/latest" if REL['github'] else '')   # (another one only for a test)
(W/'values').mkdir(); man = (PORT/'app/AndroidManifest.xml').read_text(encoding='utf-8')
if page.startswith('http:'): man = man.replace('<application ', '<application android:usesCleartextTraffic="true" ', 1); print('A TEST: looks for updates at', page)
key, word = PORT.parent/'release-key/sasrt.jks', PORT.parent/'release-key/password.txt'; own = key.exists(); print('signed with', 'the release key' if own else 'a key of this folder: such an app cannot update one that was signed with another')
if not own: key = PORT/'app/key.jks'
if not key.exists(): run('keytool', '-genkeypair', '-keystore', key, '-storepass', 'android', '-keypass', 'android', '-alias', 'port', '-keyalg', 'RSA', '-keysize', '3072', '-validity', '20000', '-dname', 'CN=port')
run('keytool', '-exportcert', '-keystore', key, *(('-storepass:file', word) if own else ('-storepass', 'android')), '-alias', 'sasrt' if own else 'port', '-file', W/'maker.der'); maker = hashlib.sha256((W/'maker.der').read_bytes()).hexdigest()
(W/'values/release.xml').write_text(f'<resources><string name="updates" translatable="false">{page}</string><string name="maker" translatable="false">{maker}</string></resources>')
(W/'AndroidManifest.xml').write_text(man, encoding='utf-8'); run(TOOLS/'aapt2.exe', 'compile', '--dir', PORT/'app/res', '-o', W/'res.zip'); run(TOOLS/'aapt2.exe', 'compile', W/'values/release.xml', '-o', W)
piece = lambda t, d: struct.pack('>I', len(d))+t+d+struct.pack('>I', zlib.crc32(t+d))   # an empty picture, that becomes the player's own icon on the phone (Own.java)
(W/'drawable-nodpi').mkdir(); (W/'drawable-nodpi/own_icon.png').write_bytes(b'\x89PNG\r\n\x1a\n'+piece(b'IHDR', struct.pack('>IIBBBBB', 4, 4, 8, 2, 0, 0, 0))+piece(b'IDAT', zlib.compress((b'\0'+b'\x14\x50\xb0'*4)*4, 9))+piece(b'IEND', b'')); run(TOOLS/'aapt2.exe', 'compile', W/'drawable-nodpi/own_icon.png', '-o', W)
run(TOOLS/'aapt2.exe', 'link', '-I', JAR, '--manifest', W/'AndroidManifest.xml', '--version-code', CODE, '--version-name', VERSION, '-o', W/'base.apk', W/'res.zip', W/'values_release.arsc.flat', W/'drawable-nodpi_own_icon.png.flat')
# the same app as the phone makes it for the player (Own.java): another name and icon, and without the piece that hands over the key
mine = re.sub(r'\s*<!-- shared -->.*?<!-- /shared -->', '', man, flags=re.S).replace('android:label="SASRT" android:icon="@mipmap/icon"', 'android:label="Sonic Racing" android:icon="@mipmap/own"'); assert 'mipmap/own' in mine and '<provider' in man and '<provider' not in mine
(W/'own').mkdir(); (W/'own/AndroidManifest.xml').write_text(mine, encoding='utf-8')
run(TOOLS/'aapt2.exe', 'link', '-I', JAR, '--manifest', W/'own/AndroidManifest.xml', '--rename-manifest-package', 'nl.sasrt.mijn', '--version-code', CODE, '--version-name', VERSION, '-o', W/'own.apk', W/'res.zip', W/'values_release.arsc.flat', W/'drawable-nodpi_own_icon.png.flat')
with zipfile.ZipFile(W/'base.apk') as a, zipfile.ZipFile(W/'own.apk') as b: assert a.read('resources.arsc') == b.read('resources.arsc'); OWN = b.read('AndroidManifest.xml')
run('javac', '-encoding', 'UTF-8', '--release', '17', '-Xlint:-options', '-cp', JAR, '-d', W/'classes', *(PORT/'app/java').rglob('*.java'))
run(bat('d8'), '--min-api', '30', '--lib', JAR, '--output', W, *(W/'classes').rglob('*.class'))
with zipfile.ZipFile(W/'base.apk', 'a') as z:
    z.write(W/'classes.dex', 'classes.dex', zipfile.ZIP_DEFLATED)
    for f in (PORT/'build/host/libsasrt.so', PORT/'build/dxvk/libdxvk_d3d9.so'): run(NDK/'llvm-strip.exe', '--strip-unneeded', '-o', W/f.name, f); z.write(W/f.name, f'lib/arm64-v8a/{f.name}', zipfile.ZIP_STORED)
    z.writestr('assets/own_manifest.bin', OWN, zipfile.ZIP_DEFLATED)
    z.write(PORT/'app/assets/credits.txt', 'assets/credits.txt', zipfile.ZIP_DEFLATED)
    z.writestr('assets/licenses.txt', licenses(), zipfile.ZIP_DEFLATED)
    for f in sorted((PORT/'build/shaders').glob('*.cso')): z.write(f, f'assets/own/shaders/{f.name}', zipfile.ZIP_DEFLATED)  # (make_shaders.py)
    for f in (PORT/'build/share_image/game.macho', PORT/'build/share_image/holes.bin', PORT/'build/game.macho.map'): z.write(f, f'assets/{f.name}', zipfile.ZIP_DEFLATED)  # (take_out.py)
apk = OUT/'sasrt.apk'; apk.unlink(missing_ok=True); run(TOOLS/'zipalign.exe', '-P', '16', '4', W/'base.apk', apk); run(bat('apksigner'), 'sign', '--ks', key, '--ks-pass', f'file:{word}' if own else 'pass:android', '--ks-key-alias', 'sasrt' if own else 'port', apk); print(apk, 'version', VERSION, f'{apk.stat().st_size/1e6:.1f} MB')
if 'install' in sys.argv:
    adb = SDK/'platform-tools/adb.exe'; d = [l.split()[0] for l in run(adb, 'devices').splitlines()[1:] if l.endswith('device')]; d = os.environ.get('ANDROID_SERIAL') or sorted(d, key=lambda x: x.startswith('emulator'))[0]; print(run(adb, '-s', d, 'install', '-r', apk).strip(), 'on', d)
