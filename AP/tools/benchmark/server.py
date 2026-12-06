"""Local-only S3 browser benchmark. Python standard library; no dependencies."""
import argparse
import json
import os
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parent
RESULTS = ROOT.parents[1] / 'evidence' / 'benchmark-results.jsonl'
PAYLOAD = os.urandom(256 * 1024)
LOCK = threading.Lock()


class Handler(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    disable_nagle_algorithm = True

    def reply(self, data, content_type='application/json'):
        if not isinstance(data, bytes):
            data = json.dumps(data).encode()
        self.send_response(200)
        self.send_header('Content-Type', content_type)
        self.send_header('Content-Length', str(len(data)))
        self.send_header('Cache-Control', 'no-store, no-transform')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        path = urlsplit(self.path).path
        try:
            if path == '/':
                self.reply((ROOT / 'index.html').read_bytes(), 'text/html; charset=utf-8')
            elif path == '/ping':
                self.reply({'ok': True})
            elif path == '/download':
                self.send_response(200)
                self.send_header('Content-Type', 'application/octet-stream')
                self.send_header('Content-Length', str(32 * 1024 * 1024))
                self.send_header('Cache-Control', 'no-store, no-transform')
                self.end_headers()
                for _ in range(128):
                    self.wfile.write(PAYLOAD)
            else:
                self.send_error(404)
        except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
            pass  # A timed download intentionally closes before the full body.

    def do_POST(self):
        path = urlsplit(self.path).path
        limit = {'/upload': 8 * 1024 * 1024, '/result': 8192}.get(path)
        if limit is None:
            self.send_error(404)
            return
        try:
            length = int(self.headers.get('Content-Length', '-1'))
        except ValueError:
            length = -1
        if not 0 <= length <= limit or self.headers.get('Transfer-Encoding'):
            self.close_connection = True
            self.send_error(413)
            return
        self.connection.settimeout(60)
        try:
            remaining = length
            chunks = []
            while remaining:
                chunk = self.rfile.read(min(65536, remaining))
                if not chunk:
                    self.close_connection = True
                    return
                remaining -= len(chunk)
                if path == '/result':
                    chunks.append(chunk)
            if path == '/upload':
                self.reply({'bytes': length})
            else:
                result = json.loads(b''.join(chunks))
                if not isinstance(result, dict):
                    raise ValueError('Expected object')
                record = {'time_utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
                          'client': self.client_address[0],
                          'user_agent': self.headers.get('User-Agent', '')[:512],
                          'result': result}
                RESULTS.parent.mkdir(parents=True, exist_ok=True)
                with LOCK, RESULTS.open('a', encoding='utf-8') as out:
                    out.write(json.dumps(record) + '\n')
                self.reply({'saved': True})
        except (ValueError, json.JSONDecodeError):
            self.send_error(400)
        except (OSError, TimeoutError):
            self.close_connection = True


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bind', default='192.168.137.1')
    parser.add_argument('--port', type=int, default=8765)
    args = parser.parse_args()
    server = ThreadingHTTPServer((args.bind, args.port), Handler)
    server.daemon_threads = True
    print(f'S3 benchmark: http://{args.bind}:{args.port}', flush=True)
    server.serve_forever()
