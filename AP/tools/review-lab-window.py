"""Review serial metrics over a UTC window, preserving counter semantics."""
import argparse
import datetime as dt
import json
import re
from pathlib import Path


def review(log, start, end=None):
    groups = {0: [], 1: [], 2: [], 3: []}
    start = dt.datetime.fromisoformat(start.replace('Z', '+00:00'))
    end = dt.datetime.fromisoformat(end.replace('Z', '+00:00')) if end else None
    for line in log.read_text(encoding='utf-8-sig').splitlines():
        try:
            stamp = dt.datetime.fromisoformat(line.split()[0])
        except (ValueError, IndexError):
            continue
        fields = dict(re.findall(r'([a-z_0-9]+)=([^ ]+)', line))
        if 'ms' not in fields:
            continue
        row = {'utc': stamp, **fields}
        groups[int(fields.get('diag', 0))].append(row)
    if not groups[0]:
        raise ValueError('No main metrics found')
    end = end or groups[0][-1]['utc']
    selected = {kind: [r for r in rows if start <= r['utc'] <= end] for kind, rows in groups.items()}
    if not selected[0]:
        raise ValueError('No metrics inside requested window')

    def delta(kind, key):
        before = [r for r in groups[kind] if r['utc'] <= start]
        rows = selected[kind]
        if not rows or key not in rows[-1]:
            return None
        base = before[-1] if before else rows[0]
        return int(rows[-1][key]) - int(base[key])

    def extremes(kind, key, operation):
        values = [float(r[key]) for r in selected[kind] if key in r]
        return operation(values) if values else None

    result = {
        'requested_start_utc': start.isoformat(),
        'last_sample_utc': selected[0][-1]['utc'].isoformat(),
        'main_samples': len(selected[0]),
        'deltas': {key: delta(0, key) for key in ['up_bytes', 'down_bytes', 'wifi_rx', 'wifi_tx', 'drop_up', 'drop_down', 'drop_usb', 'wifi_err']},
        'flow_deltas': {key: delta(3, key) for key in ['retry_n', 'recovered', 'tx_drop', 'tx_timeout', 'tx_cancel', 'rx_hold_n', 'rx_resume', 'rx_cancel', 'usb_session']},
        'peak_temperature_c': extremes(0, 'temp_c', max),
        'minimum_sampled_heap_b': extremes(0, 'heap', min),
        'minimum_20ms_heap_b': extremes(1, 'free_lo', min),
        'minimum_largest_block_b': extremes(1, 'block', min),
        'allocator_failures': delta(1, 'alloc_fail'),
        'maximum_sampled_usb_pending_ms': extremes(0, 'pending_ms', max),
        'maximum_reported_queue_up': extremes(1, 'q_up_hi', max),
        'maximum_reported_queue_down': extremes(1, 'q_down_hi', max),
        'station_joins': delta(2, 'joins'), 'station_leaves': delta(2, 'leaves'),
        'cpu_mhz_values': sorted({int(r['cpu_mhz']) for r in selected[0]}),
        'notes': 'wifi_err/retry_n count failed API attempts; recovered counts frames eventually accepted; tx_drop counts actual Wi-Fi TX discarded frames. drop_down excludes tx_drop. Queue and memory peaks use firmware sampling, not continuous tracing. Byte counts are bridge payload counters, not app goodput.'
    }
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('--start', required=True)
    parser.add_argument('--end')
    parser.add_argument('--out', type=Path)
    args = parser.parse_args()
    result = review(args.log, args.start, args.end)
    if args.out:
        args.out.write_text(json.dumps(result, indent=2), encoding='utf-8')
    print(json.dumps(result, indent=2))
