"""Makes the port's source as it may be passed on with a release, without anything out of the game, and checks that:
build/share, and the same packed as build/release/transformed-mobile-<version>-source.zip.

In it are the README and the licence, and in android-port the port's own files, with the changes to Re-Transformed and DXVK
as patches; build.py fetches the originals.
Whoever builds it needs an own .ipa and PC version (paths.py).

usage: python scripts/make_source.py
"""
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

import paths
from common import BUILD, PORT, RE_TRANSFORMED

SHARE = BUILD / 'share/transformed-mobile'
OUT = SHARE / 'android-port'
FILES = ['BUILDING.md', 'NOTES.md', 'release.json', 'build.py', '.clang-format']
FOLDERS = ['app', 'dev', 'guest', 'host', 'scripts', 'test']
NOT_COPIED = shutil.ignore_patterns('*.jks', '__pycache__', '*.o')
TEXT_FILES = {'.py', '.sh', '.md', '.cpp', '.h', '.inl', '.c', '.java', '.xml', '.patch', '.txt', '.commit', '.json', '.0bsd',
              '.in', '.clang-format', '.gitignore', ''}
GIT_IGNORE = '/build/\n/third_party/\n/paths.json\n__pycache__/\n*.jks\n*.ipa\n*.apk\n'
AS_THEY_ARE = ('-c', 'core.autocrlf=false', '-c', 'core.safecrlf=false', '-c', 'user.name=x', '-c', 'user.email=x')


def git(*arguments, folder, index=None):
    environment = {**os.environ, 'GIT_INDEX_FILE': str(index)} if index else None
    return subprocess.run(['git', *map(str, arguments)], cwd=folder, check=True, capture_output=True, env=environment).stdout


def copy_own_files():
    for name in FILES:
        shutil.copy2(PORT / name, OUT / name)
    for name in FOLDERS:
        shutil.copytree(PORT / name, OUT / name, ignore=NOT_COPIED)
    shutil.copy2(PORT / 'README.md', SHARE / 'README.md')
    shutil.copy2(RE_TRANSFORMED / 'LICENSE.txt', SHARE / 'LICENSE.txt')
    (OUT / '.gitignore').write_text(GIT_IGNORE, newline='\n')


def patch_of_re_transformed(temporary):
    """The changes to the game's source since the last version of Re-Transformed that was taken over, and which that is."""
    index = temporary / 'index'  # a list of files of its own: the clone's stays as it is
    base = git('merge-base', 'HEAD', 'origin/enhanced', folder=RE_TRANSFORMED).decode().strip()
    git('read-tree', base, folder=RE_TRANSFORMED, index=index)
    git('add', '-A', 'recon', folder=RE_TRANSFORMED, index=index)
    patch = git('diff', '--cached', '--no-color', '--no-ext-diff', base, folder=RE_TRANSFORMED, index=index)
    (OUT / 'patches/re-transformed.patch').write_bytes(patch)
    (OUT / 'patches/re-transformed.commit').write_text(base + '\n', newline='\n')


def patch_of_dxvk(temporary):
    """The changes to DXVK, held against a fresh copy."""
    ours = PORT / 'third_party/dxvk'
    original = temporary / 'dxvk'
    original.mkdir()
    subprocess.run([sys.executable, PORT / 'scripts/fetch_dxvk.py', str(original)], check=True, stdin=subprocess.DEVNULL,
                   stdout=subprocess.DEVNULL)
    git(*AS_THEY_ARE, 'init', '-q', folder=original)
    git(*AS_THEY_ARE, 'add', '-A', '-f', folder=original)
    git(*AS_THEY_ARE, 'commit', '-q', '-m', 'x', folder=original)
    compare = (f'--git-dir={original / ".git"}', f'--work-tree={ours}', *AS_THEY_ARE)
    git(*compare, 'add', '-A', '-f', folder=ours)
    patch = git(*compare, 'diff', '--cached', '--no-color', '--no-ext-diff', 'HEAD', folder=ours)
    (OUT / 'patches/dxvk.patch').write_bytes(patch)


def private_words():
    """What nobody else has to know: the builder's name, and that of the .ipa file."""
    words = {os.environ.get('USERNAME', ''), pathlib.Path.home().name, paths.ipa().name}
    return [word.lower().encode() for word in words if len(word) > 3]


def problems_of(path, words):
    name, data = path.relative_to(SHARE), path.read_bytes()
    if path.suffix.lower() not in TEXT_FILES or b'\0' in data:
        yield f'{name}: not a text file'
    if path.suffix == '.patch' and (b'\nGIT binary patch' in data or b'\nBinary files ' in data):
        yield f'{name}: has a file that is not text in it'
    for word in words:
        if re.search(rb'(?<![a-z])' + re.escape(word) + rb'(?![a-z])', data.lower()):
            yield f'{name}: names "{word.decode()}"'


def pack(files):
    version = json.loads((PORT / 'release.json').read_text(encoding='utf-8'))['version']
    target = BUILD / f'release/transformed-mobile-{version}-source.zip'
    target.parent.mkdir(exist_ok=True)
    with zipfile.ZipFile(target, 'w', zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(files):
            archive.write(path, path.relative_to(SHARE.parent))
    return target


def main():
    if SHARE.exists():
        shutil.rmtree(SHARE)
    (OUT / 'patches').mkdir(parents=True)
    copy_own_files()
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as temporary:
        patch_of_re_transformed(pathlib.Path(temporary))
        patch_of_dxvk(pathlib.Path(temporary))

    files = [path for path in SHARE.rglob('*') if path.is_file()]
    words = private_words()
    problems = [problem for path in files for problem in problems_of(path, words)]
    print(len(files), 'files,', sum(path.stat().st_size for path in files) >> 10, 'KB ->', SHARE)
    if problems:
        sys.exit('NOT FIT TO SHARE:\n  ' + '\n  '.join(problems))
    print('packed:', pack(files))


if __name__ == '__main__':
    main()
