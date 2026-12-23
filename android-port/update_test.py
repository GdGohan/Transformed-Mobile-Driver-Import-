"""A page of releases on this computer, to try the app's updating in the emulator (which sees this computer as 10.0.2.2); only this computer can reach it.
First: SASRT_UPDATES=http://10.0.2.2:8123/latest python build_apk.py install, and the new version with SASRT_VERSION=1.1 as well, copied to build/update/sasrt.apk.
usage: python update_test.py <version> [bad]     (bad: with a wrong checksum)"""
import hashlib, http.server, json, pathlib, sys
APK = pathlib.Path(__file__).resolve().parent/'build/update/sasrt.apk'; d = APK.read_bytes(); sum = hashlib.sha256(d).hexdigest()
PAGE = json.dumps({'tag_name': 'v'+sys.argv[1], 'body': '## English\r\n\r\n- Better touch buttons\r\n- Faster start\r\n\r\n## Nederlands\r\n\r\n- Betere touchknoppen\r\n- Start sneller op\r\n\r\n## Deutsch\r\n\r\n* Bessere Touch-Tasten\r\n* Startet schneller\r\n', 'assets': [{'name': 'source.zip', 'size': 3, 'browser_download_url': 'http://10.0.2.2:8123/none'},
    {'name': 'sasrt.apk', 'size': len(d), 'digest': 'sha256:'+('0'*64 if 'bad' in sys.argv else sum), 'browser_download_url': 'http://10.0.2.2:8123/sasrt.apk'}]}).encode()
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(s):
        b = {'/latest': PAGE, '/sasrt.apk': d}.get(s.path); s.send_response(200 if b else 404); s.send_header('Content-Length', str(len(b or b''))); s.end_headers(); s.wfile.write(b or b'')
http.server.ThreadingHTTPServer(('127.0.0.1', 8123), H).serve_forever()
