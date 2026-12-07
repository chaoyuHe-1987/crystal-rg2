#!/usr/bin/env python3
"""Local-only web application. Run python app.py and open the displayed address."""
from __future__ import annotations
import argparse
import json
import mimetypes
import os
import threading
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse

from core import ROOT, analyze, import_structure, union_project

SAVE_LOCK = threading.Lock()


def default_project():
    return {'version': 1, 'mode': 'coordination', 'sources': [], 'nextId': 1,
            'targets': {}, 'pairTargets': {}, 'extraRules': '',
            'search': {'dimension': 3, 'gid': '1-230', 'lcpara': '6-16 6-16 6-16 60-120 60-120 60-120', 'runlimit': 10000}}


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        if args and str(args[1] if len(args) > 1 else '').startswith('5'):
            super().log_message(fmt, *args)

    def send(self, data, status=200, content_type='application/json; charset=utf-8'):
        body = json.dumps(data, ensure_ascii=False, allow_nan=False).encode() if isinstance(data, (dict, list)) else data
        self.send_response(status)
        self.send_header('Content-Type', content_type)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.end_headers()
        self.wfile.write(body)

    def local_request(self):
        host = self.headers.get('Host', '').split(':')[0]
        origin = self.headers.get('Origin')
        return host in ('localhost', '127.0.0.1') and (not origin or origin in (
            f'http://127.0.0.1:{self.server.server_port}', f'http://localhost:{self.server.server_port}'))

    def do_GET(self):
        if not self.local_request():
            return self.send({'error': 'Local access only.'}, 403)
        path = urlparse(self.path).path
        if path == '/api/project':
            try:
                statefile = self.server.data_dir / 'last_project.json'
                project = json.loads(statefile.read_text('utf-8')) if statefile.exists() else default_project()
                return self.send({'project': project, 'version': '1.0',
                                  'examples': [{'name': p.name, 'title': p.stem} for p in sorted((ROOT/'examples').glob('*.vasp'))]})
            except Exception as exc:
                return self.send({'error': f'Could not read the autosaved project. The original has been kept. {exc}'}, 500)
        if path.startswith('/examples/'):
            p = ROOT / 'examples' / Path(path).name
            if p.exists() and p.suffix == '.vasp':
                return self.send(p.read_bytes(), content_type='text/plain; charset=utf-8')
        files = {'/workflow': 'workflow.html', '/': 'index.html', '/app.js': 'app.js', '/style.css': 'style.css', '/viewer.js': 'viewer.js'}
        if path in files:
            p = ROOT / 'static' / files[path]
            mime = mimetypes.guess_type(str(p))[0] or 'application/octet-stream'
            return self.send(p.read_bytes(), content_type=mime + '; charset=utf-8')
        self.send({'error': 'Not found.'}, 404)

    def do_POST(self):
        if not self.local_request():
            return self.send({'error': 'Local requests only.'}, 403)
        try:
            length = int(self.headers.get('Content-Length', '0'))
            if not 0 < length <= 32_000_000:
                raise ValueError('Request is empty or too large.')
            body = json.loads(self.rfile.read(length))
            path = urlparse(self.path).path
            if path == '/api/import':
                return self.send(import_structure(body['name'], body['text']))
            if path == '/api/analyze':
                return self.send(analyze(body['structure'], body.get('settings', {})))
            if path == '/api/union':
                return self.send(union_project(body))
            if path == '/api/project':
                if body.get('version') != 1 or not isinstance(body.get('sources'), list):
                    raise ValueError('Invalid project format.')
                if len(body['sources']) > 100:
                    raise ValueError('A project can contain at most 100 references.')
                self.server.data_dir.mkdir(parents=True, exist_ok=True)
                with SAVE_LOCK:
                    temp = self.server.data_dir / 'last_project.tmp'
                    temp.write_text(json.dumps(body, ensure_ascii=False, allow_nan=False), 'utf-8')
                    os.replace(temp, self.server.data_dir / 'last_project.json')
                return self.send({'saved': True})
            self.send({'error': 'Not found.'}, 404)
        except (ValueError, KeyError, TypeError, IndexError) as exc:
            self.send({'error': str(exc)}, 400)
        except Exception as exc:
            self.send({'error': f'Processing failed. {type(exc).__name__}: {exc}'}, 500)


def main():
    p = argparse.ArgumentParser(description='RG2 Bond Studio')
    p.add_argument('--port', type=int, default=18762)
    p.add_argument('--no-browser', action='store_true')
    p.add_argument('--data-dir', type=Path, default=ROOT/'data')
    args = p.parse_args()
    for port in range(args.port, args.port + 20):
        try:
            server = ThreadingHTTPServer(('127.0.0.1', port), Handler)
            break
        except OSError:
            continue
    else:
        raise SystemExit('No free ports. Choose another port with --port.')
    server.data_dir = args.data_dir
    url = f'http://127.0.0.1:{server.server_port}/'
    print(f'RG2 Bond Studio 1.0\n{url}\nKeep this window open. Ctrl+C to stop.', flush=True)
    if not args.no_browser:
        threading.Timer(.6, lambda: webbrowser.open(url)).start()
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == '__main__':
    main()
