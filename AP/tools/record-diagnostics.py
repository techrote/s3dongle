"""Record the S3 diagnostic CDC stream until interrupted."""
import argparse
import datetime
import csv
import re
import json
import time
from pathlib import Path
import serial
from serial.tools import list_ports

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--port')
parser.add_argument('--label', default='', help='Board/test label for separate log and CSV files')
parser.add_argument('--extended', action='store_true', help='Include passive bridge metrics in a new CSV schema')
args = parser.parse_args()
if args.label and not re.fullmatch(r'[A-Za-z0-9_-]+', args.label):
    parser.error('--label must contain only letters, digits, underscores or hyphens')
ports = [p.device for p in list_ports.comports() if p.vid == 0x303a and p.pid == 0x4011]
port = args.port or (ports[0] if len(ports) == 1 else None)
if not port:
    parser.error('Expected one S3 diagnostic port; use --port COMxx')
expected_serial = next((p.serial_number for p in list_ports.comports() if p.device == port), None)
suffix = '-' + args.label if args.label else ''
path = Path(__file__).resolve().parent.parent / 'evidence' / ('firmware-diagnostics' + suffix + '.log')
csv_path = path.with_name('temperature-readings' + suffix + '.csv')
detail_path = path.with_name('bridge-details' + suffix + '.csv')
detail_fields = ['timestamp_utc', 'diag', 'ms', 'free_lo', 'block', 'int_free',
                 'alloc_fail', 'alloc_size', 'alloc_caps', 'q_up_hi', 'q_down_hi',
                 'usb_gap_us', 'usb_gap_ms', 'sample_ms', 'wifi_init_b', 'wifi_start_b', 'tx_code', 'tx_nomem',
                 'tx_disallow', 'tx_post', 'tx_mc', 'tx_uc', 'tx_type', 'tx_first',
                 'tx_last', 'up_pool', 'up_bad', 'up_first', 'up_last', 'down_pool',
                 'down_bad', 'joins', 'leaves', 'reason', 'clients', 'rssi', 'sta_err', 'max_clients', 'tx_core',
                 'retry_n', 'recovered', 'tx_drop', 'tx_timeout', 'tx_cancel', 'rx_hold_n',
                 'rx_resume', 'rx_cancel', 'rx_hold_ms', 'usb_session', 'usb_dma', 'usb_slave', 'flow']
fields = ['timestamp_utc', 'ms', 'temp_c', 'temp_max_c', 'temp_err',
          'wifi_rx', 'usb_tx', 'usb_rx', 'wifi_tx', 'pending_ms']
if args.extended:
    fields += ['drop_up', 'drop_down', 'drop_usb', 'wifi_err', 'up_bytes',
               'down_bytes', 'q_up', 'q_down', 'heap', 'ready', 'can_tx',
               'cpu_mhz', 'usb_wait_ms', 'clk_err', 'cap_up', 'cap_down', 'sched', 'idle_n', 'yield_n', 'heap_min']
needs_header = not csv_path.exists() or csv_path.stat().st_size == 0
if not needs_header:
    with csv_path.open(encoding='utf-8', newline='') as existing:
        if next(csv.reader(existing), []) != fields:
            parser.error('Existing CSV schema differs; choose a fresh --label')
detail_header = not detail_path.exists() or detail_path.stat().st_size == 0
if not detail_header:
    with detail_path.open(encoding='utf-8', newline='') as existing:
        if next(csv.reader(existing), []) != detail_fields:
            parser.error('Existing detail CSV schema differs; choose a fresh --label')
with serial.Serial(port, 115200, timeout=2) as stream, path.open('a', encoding='utf-8', buffering=1) as log, csv_path.open('a', encoding='utf-8', newline='', buffering=1) as csv_file, detail_path.open('a', encoding='utf-8', newline='', buffering=1) as detail_file:
    writer = csv.DictWriter(csv_file, fieldnames=fields, extrasaction='ignore')
    detail_writer = csv.DictWriter(detail_file, fieldnames=detail_fields, extrasaction='ignore')
    if detail_header:
        detail_writer.writeheader()
    if needs_header:
        writer.writeheader()
    log.write('\nCONNECTED ' + datetime.datetime.now(datetime.timezone.utc).isoformat() + ' ' + port + '\n')
    print('Recording ' + port + ' to ' + str(path), flush=True)
    command_path = path.with_suffix('.command.json')
    try:
        last_command = json.loads(command_path.read_text(encoding='utf-8')).get('id')
    except (FileNotFoundError, ValueError, AttributeError):
        last_command = None
    while True:
        try:
            line = stream.readline().decode('utf-8', errors='replace').strip()
        except (serial.SerialException, OSError) as error:
            log.write('DISCONNECTED ' + datetime.datetime.now(datetime.timezone.utc).isoformat() + ' ' + str(error) + '\n')
            stream.close()
            if not expected_serial:
                raise  # Never guess another device when identity is unavailable.
            while True:
                matches = [p for p in list_ports.comports()
                           if p.vid == 0x303a and p.pid == 0x4011 and p.serial_number == expected_serial]
                if len(matches) == 1:
                    try:
                        stream = serial.Serial(matches[0].device, 115200, timeout=2)
                        port = matches[0].device
                        break
                    except (serial.SerialException, OSError):
                        pass
                time.sleep(1)
            log.write('RECONNECTED ' + datetime.datetime.now(datetime.timezone.utc).isoformat() + ' ' + port + ' ' + expected_serial + '\n')
            # Do not replay a clock request left over from before a reset.
            try:
                last_command = json.loads(command_path.read_text(encoding='utf-8')).get('id')
            except (FileNotFoundError, ValueError, AttributeError):
                last_command = None
            continue
        if line:
            timestamp = datetime.datetime.now(datetime.timezone.utc).isoformat()
            log.write(timestamp + ' ' + line + '\n')
            values = dict(token.split('=', 1) for token in line.split() if '=' in token)
            if values.get('diag') in ('1', '2', '3'):
                values['timestamp_utc'] = timestamp
                detail_writer.writerow(values)
            elif 'temp_c' in values:
                values['timestamp_utc'] = timestamp
                writer.writerow(values)
        try:
            command = json.loads(command_path.read_text(encoding='utf-8'))
            if command.get('id') != last_command and command.get('mhz') in (80, 160, 240):
                stream.write({80: b'1', 160: b'2', 240: b'3'}[command['mhz']])
                last_command = command['id']
                log.write('CLOCK_REQUEST ' + str(command['mhz']) + ' ' + str(last_command) + '\n')
        except (FileNotFoundError, ValueError, KeyError, AttributeError, TypeError):
            pass
        except (serial.SerialException, OSError):
            # The next read enters the same identity-checked reconnect path.
            stream.close()
