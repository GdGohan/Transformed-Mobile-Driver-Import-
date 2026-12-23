"""Downloads the DXVK 3.2.1 source, its pinned submodules and the Direct3D headers (GitHub), checks the SHA-256 and unpacks them."""
import concurrent.futures as cf, hashlib, pathlib, re, sys, tarfile, urllib.request
port = pathlib.Path(__file__).resolve().parent
text = (port.parent / 'Re-Transformed/tools/setup.ps1').read_text(encoding='utf-8-sig')
block = text[text.index('DXVK_PARTS'):text.index('GLSLANG_URL')]
parts = re.findall(r"Name = '([^']+)'; Path = '([^']*)'\s*;?\s*Url = '([^']+)'\s*;?\s*Sha256 = '([0-9a-f]{64})'", block)
assert len(parts) >= 5, len(parts)
# the Direct3D headers for other compilers than Microsoft's (Windows has its own, so Re-Transformed's list leaves them out)
parts.append(('dxheaders', 'include/native/directx', 'https://github.com/Joshua-Ashton/mingw-directx-headers/archive/9df86f2341616ef1888ae59919feaa6d4fad693d.tar.gz', '9c1b8bbfd2d6c758fac4d93c2808a46bc1eee429fe656b4f21b29e02615aa8aa'))
dl, out = port / 'third_party/_dl', pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else port / 'third_party/dxvk'   # (another place: make_source.py)
def get(p):
    f = dl / (p[0] + '.tar.gz')
    if not f.exists() or hashlib.sha256(f.read_bytes()).hexdigest() != p[3]:
        f.write_bytes(urllib.request.urlopen(p[2], timeout=60).read())
    h = hashlib.sha256(f.read_bytes()).hexdigest()
    if h != p[3]: sys.exit(f'hash mismatch: {p[0]} {h}')
    return f
with cf.ThreadPoolExecutor(5) as ex: files = list(ex.map(get, parts))
for p, f in sorted(zip(parts, files), key=lambda x: len(x[0][1])):
    dest = out / p[1].replace('\\', '/')
    dest.mkdir(parents=True, exist_ok=True)
    with tarfile.open(f) as t:
        members = []
        for m in t.getmembers():
            if '/' in m.name:
                m.name = m.name.split('/', 1)[1]; members.append(m)
        t.extractall(dest, members, filter='data')
    print('ok', p[0], f.stat().st_size)
