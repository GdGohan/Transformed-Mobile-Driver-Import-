"""Puts what was just changed in the own app on the device (rooted: the emulator), without choosing the game's files again.

usage: python dev/put_app.py [filter]     (filter: which of the game's source files to compile first, see build_guest.py)
"""
import sys

from device import BUILD, OWN_APP, adb, run, shell
from common import PORT, SDK

NEW = '/data/local/tmp/sasrt_new'
KEY = f'/data/data/{OWN_APP}/files/own.key'


def script(name, *arguments, must_say=''):
    result = run(sys.executable, PORT / 'scripts' / name, *arguments)
    if result.returncode or must_say not in result.stdout:
        sys.exit(result.stdout + result.stderr)
    print(result.stdout.strip().splitlines()[-1])


def compile_remake():
    """remake/Remake.java for the device; it uses the app's own classes, which it finds in the apk."""
    folder = BUILD / 'remake'
    classes = folder / 'classes'
    classes.mkdir(parents=True, exist_ok=True)
    android = sorted((SDK / 'platforms').iterdir())[-1] / 'android.jar'
    d8 = sorted((SDK / 'build-tools').iterdir())[-1] / 'd8.bat'
    for command in (['javac', '-encoding', 'UTF-8', '--release', '17', '-Xlint:-options', '-cp', android, '-sourcepath',
                     PORT / 'app/java', '-d', classes, PORT / 'dev/remake/Remake.java'],
                    [d8, '--min-api', '30', '--lib', android, '--classpath', classes, '--output', folder / 'remake.jar',
                     classes / 'nl/sasrt/Remake.class']):
        result = run(*command)
        if result.returncode:
            sys.exit(result.stdout + result.stderr)
    return folder / 'remake.jar'


def main():
    if len(sys.argv) > 1:
        script('build_guest.py', sys.argv[1], '-v', must_say=' 0 failed')
        script('link_guest.py', must_say='0 errors')
    script('build_apk.py')
    shell(f'mkdir -p {NEW}')
    adb('push', BUILD / 'apk/sasrt.apk', compile_remake(), f'{NEW}/')
    installed = shell(f'pm path {OWN_APP}').splitlines()[0].removeprefix('package:')
    shell(f"su 0 sh -c 'CLASSPATH={NEW}/sasrt.apk:{NEW}/remake.jar app_process /system/bin nl.sasrt.Remake "
          f"{NEW}/sasrt.apk {installed} {KEY} {NEW}/own.apk && chmod 644 {NEW}/own.apk'")
    print(shell(f'pm install -r -d {NEW}/own.apk; rm -r {NEW}'))


if __name__ == '__main__':
    main()
