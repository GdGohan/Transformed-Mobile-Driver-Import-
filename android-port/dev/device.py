"""What the test tools share: the connected device (the emulator, unless ANDROID_SERIAL names another) and its pictures."""
import os
import pathlib
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / 'scripts'))
from common import ADB, BUILD, run  # noqa: E402  (in scripts/)

SERIAL = os.environ.get('ANDROID_SERIAL', 'emulator-5554')
GAME_FOLDER = '/data/local/tmp/game'  # Data (the PC version's), bin, save and shaders, for runs without the app
OWN_APP = 'nl.sasrt.mijn'  # the app made on the device
SHARED_APP = 'nl.sasrt.app'  # the one that is passed on
OWN_OPTIONS = f'/sdcard/Android/data/{OWN_APP}/files/options.txt'  # read at every start of the game


def adb(*arguments):
    result = run(ADB, '-s', SERIAL, *arguments)
    if result.returncode:
        sys.exit(f'adb {arguments[0]}: {result.stdout}{result.stderr}')
    return result.stdout.strip()


def shell(command):
    return adb('shell', command)


def screen_size():
    """Lying: the long side first."""
    width, height = shell('wm size').split()[-1].split('x')
    return max(int(width), int(height)), min(int(width), int(height))


def take_picture(path):
    picture = subprocess.run([str(ADB), '-s', SERIAL, 'exec-out', 'screencap', '-p'], capture_output=True, check=True)
    path.write_bytes(picture.stdout)


def make_sheet(folder, pattern, columns, target, width=680):
    """All the pictures of a folder on one, numbered from 1 on in their names (pattern: "%02d.png")."""
    count = len(list(folder.glob('*' + pathlib.Path(pattern).suffix)))
    columns = min(columns, count)
    rows = -(-count // columns)
    layout = f'scale={width}:-1,tile={columns}x{rows}:padding=4'
    result = run('ffmpeg', '-v', 'error', '-y', '-start_number', '0', '-i', folder / pattern, '-vf', layout, '-frames:v', '1', target)
    print(result.stderr or f'{count} pictures -> {target.relative_to(BUILD.parent)}')
