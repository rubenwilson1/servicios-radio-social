from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
import hashlib, json, sys

asset = Path(sys.argv[1]).read_bytes()
tag, name = 'v0.2.1', 'ServiciosRadioSocial_Setup.exe'
feed = '/repos/rubenwilson1/ServiciosRadioSocial-Updates/releases/latest'
route = f'/rubenwilson1/ServiciosRadioSocial-Updates/releases/download/{tag}/{name}'
body = json.dumps(dict(tag_name=tag, draft=False, prerelease=False, assets=[dict(
    name=name, digest='sha256:' + hashlib.sha256(asset).hexdigest(), state='uploaded',
    size=len(asset), browser_download_url='https://github.com' + route)])).encode()

class Feed(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == feed:
            data = body
        elif self.path == route:
            data = asset
        else:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)

HTTPServer(('127.0.0.1', 38543), Feed).serve_forever()
