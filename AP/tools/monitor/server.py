"""Passive PC-only dashboard for recorded S3 telemetry. No traffic generator."""
import argparse
import datetime
import json
import math
import time
import uuid
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parent


def read_history(path):
    try:
        with path.open('rb') as stream:
            stream.seek(0, 2)
            size = stream.tell()
            offset = max(0, size - 512 * 1024)
            stream.seek(offset)
            if offset:
                stream.readline()
            lines = stream.read().decode('utf-8', errors='replace').splitlines()[-1500:]
        samples = []
        details = {}
        for line in lines:
            parts = line.split()
            if len(parts) < 2 or not any(p.startswith(('temp_c=', 'diag=')) for p in parts):
                continue
            try:
                stamp = datetime.datetime.fromisoformat(parts[0])
                values = {'timestamp': parts[0], 'time': stamp.timestamp()}
                for token in parts[1:]:
                    key, value = token.split('=', 1)
                    if value.startswith(('0x', '-0x')):
                        values[key] = value
                    else:
                        number = float(value)
                        values[key] = number if math.isfinite(number) else None
                if 'ms' in values and values.get('diag') in (1, 2, 3):
                    details[str(int(values['diag']))] = values
                elif 'ms' in values and 'temp_c' in values:
                    samples.append(values)
            except (ValueError, TypeError):
                continue
        age = max(0, time.time() - samples[-1]['time']) if samples else None
        return {'samples': samples[-300:], 'details': details, 'age_s': age, 'log': str(path)}
    except FileNotFoundError:
        return {'samples': [], 'details': {}, 'age_s': None, 'log': str(path)}


class Handler(BaseHTTPRequestHandler):
    def do_POST(self):
        if self.path != '/clock':
            self.send_error(404)
            return
        origin = self.headers.get('Origin')
        expected = f'http://127.0.0.1:{self.server.server_port}'
        if origin and origin != expected:
            self.send_error(403)
            return
        if self.headers.get('Content-Type', '').split(';')[0] != 'application/json':
            self.send_error(415)
            return
        try:
            length = int(self.headers.get('Content-Length', '-1'))
            if not 0 < length <= 128:
                raise ValueError()
            data = json.loads(self.rfile.read(length))
            if data.get('mhz') not in (80, 160, 240):
                raise ValueError()
        except (ValueError, TypeError, AttributeError):
            self.send_error(400)
            return
        history = read_history(self.server.log_path)
        if not history['samples'] or history['age_s'] > 4 or 'cpu_mhz' not in history['samples'][-1]:
            self.send_error(409, 'No fresh clock-capable firmware telemetry')
            return
        command_path = self.server.log_path.with_suffix('.command.json')
        command = {'id': uuid.uuid4().hex, 'mhz': data['mhz'], 'time': time.time()}
        temp_path = command_path.with_suffix('.tmp')
        with self.server.command_lock:
            temp_path.write_text(json.dumps(command), encoding='utf-8')
            temp_path.replace(command_path)
        body = json.dumps({'queued_mhz': data['mhz']}).encode()
        self.send_response(202)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path.split('?', 1)[0] == '/api':
            history = read_history(self.server.log_path)
            history['name'] = self.server.monitor_name
            if self.server.monitor_name == 'S3-Ethernet-Lab':
                try:
                    history['sharing'] = json.loads((ROOT.parents[1] / 'evidence' / 'lab-sharing-state.json').read_text(encoding='utf-8-sig'))
                except (OSError, ValueError):
                    history['sharing'] = None
            data = json.dumps(history, allow_nan=False).encode()
            kind = 'application/json'
        elif self.path == '/':
            data = (ROOT / 'index.html').read_bytes()
            kind = 'text/html; charset=utf-8'
        else:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header('Content-Type', kind)
        self.send_header('Content-Length', str(len(data)))
        self.send_header('Cache-Control', 'no-store')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.end_headers()
        try:
            self.wfile.write(data)
        except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
            pass

    def log_message(self, *args):
        pass


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--log', type=Path, default=ROOT.parents[1] / 'evidence' / 'firmware-diagnostics-stable-metrics.log')
    parser.add_argument('--port', type=int, default=8766)
    parser.add_argument('--name', default='S3')
    args = parser.parse_args()
    server = ThreadingHTTPServer(('127.0.0.1', args.port), Handler)
    server.daemon_threads = True
    server.log_path = args.log
    server.monitor_name = args.name
    server.command_lock = threading.Lock()
    print(f'S3 monitor: http://127.0.0.1:{args.port}', flush=True)
    server.serve_forever()
