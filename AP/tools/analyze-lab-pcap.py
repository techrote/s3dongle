"""Summarize truncated Ethernet/TCP headers from a lab-only pcapng capture."""
import argparse
import collections
import datetime
import ipaddress
import json
import math
import statistics
import struct
from pathlib import Path


def packets(path):
    data = path.read_bytes()
    pos, endian, interfaces = 0, '<', []
    while pos + 12 <= len(data):
        if data[pos:pos + 4] == b'\x0a\x0d\x0d\x0a':
            endian = '<' if data[pos + 8:pos + 12] == b'\x4d\x3c\x2b\x1a' else '>'
            interfaces = []
        kind, length = struct.unpack_from(endian + 'II', data, pos)
        if length < 12 or pos + length > len(data):
            raise ValueError(f'Invalid pcapng block at {pos}')
        if struct.unpack_from(endian + 'I', data, pos + length - 4)[0] != length:
            raise ValueError(f'pcapng trailing length mismatch at {pos}')
        body = data[pos + 8:pos + length - 4]
        if kind == 1:
            link, _, snaplen = struct.unpack_from(endian + 'HHI', body)
            unit, offset, opt = 1e-6, 0, 8
            while opt + 4 <= len(body):
                code, size = struct.unpack_from(endian + 'HH', body, opt)
                value = body[opt + 4:opt + 4 + size]
                if code == 0:
                    break
                if code == 9 and size == 1:
                    unit = (2 if value[0] & 128 else 10) ** -(value[0] & 127)
                if code == 14 and size == 8:
                    offset = struct.unpack(endian + 'q', value)[0]
                opt += 4 + ((size + 3) & ~3)
            interfaces.append((link, unit, offset, snaplen))
        elif kind == 6:
            interface, hi, lo, captured, original = struct.unpack_from(endian + 'IIIII', body)
            link, unit, offset, _ = interfaces[interface]
            yield offset + ((hi << 32) | lo) * unit, link, body[20:20 + captured], original
        pos += length


def decode(frame):
    if len(frame) < 14:
        return None
    offset, protocol = 14, int.from_bytes(frame[12:14], 'big')
    while protocol in (0x8100, 0x88a8):
        if len(frame) < offset + 4:
            return None
        protocol = int.from_bytes(frame[offset + 2:offset + 4], 'big')
        offset += 4
    if protocol != 0x800 or len(frame) < offset + 20:
        return None
    ip = frame[offset:]
    ihl = (ip[0] & 15) * 4
    if ihl < 20 or len(ip) < ihl or ip[0] >> 4 != 4:
        return None
    if int.from_bytes(ip[6:8], 'big') & 0x1fff:  # non-initial fragment
        return None
    source, target = str(ipaddress.IPv4Address(ip[12:16])), str(ipaddress.IPv4Address(ip[16:20]))
    total = int.from_bytes(ip[2:4], 'big')
    tcp = ip[ihl:]
    if ip[9] != 6 or len(tcp) < 20:
        return None
    sport, dport, seq, ack = struct.unpack_from('!HHII', tcp)
    header = (tcp[12] >> 4) * 4
    if header < 20 or total < ihl + header:
        return None
    sacks, tsval, tsecr = [], None, None
    opt = 20
    while opt < min(header, len(tcp)):
        kind = tcp[opt]
        if kind == 0:
            break
        if kind == 1:
            opt += 1
            continue
        if opt + 2 > len(tcp):
            break
        size = tcp[opt + 1]
        if size < 2 or opt + size > min(header, len(tcp)):
            break
        if kind == 5 and (size - 2) % 8 == 0:
            sacks = [struct.unpack_from('!II', tcp, p) for p in range(opt + 2, opt + size, 8)]
        if kind == 8 and size == 10:
            tsval, tsecr = struct.unpack_from('!II', tcp, opt + 2)
        opt += size
    return source, target, sport, dport, seq, ack, tcp[13], total - ihl - header, int.from_bytes(tcp[14:16], 'big'), sacks, tsval, tsecr


def analyze(path, phone):
    groups = collections.defaultdict(list)
    count, decoded, first, last = 0, 0, None, None
    for timestamp, link, frame, original in packets(path):
        count += 1
        first = timestamp if first is None else min(first, timestamp)
        last = timestamp if last is None else max(last, timestamp)
        if link != 1:
            continue
        packet = decode(frame)
        if packet is None:
            continue
        source, target, sport, dport, seq, ack, flags, payload, window, sacks, tsval, tsecr = packet
        if source == phone:
            key, direction = (target, dport, sport), 'up'
        elif target == phone:
            key, direction = (source, sport, dport), 'down'
        else:
            continue
        decoded += 1
        groups[key].append((timestamp, direction, seq, ack, flags, payload, window, sacks, tsval, tsecr))
    summaries = []
    for key, events in groups.items():
        events.sort()
        result = dict(remote_ip=key[0], remote_port=key[1], phone_port=key[2], packets=len(events))
        result['start_utc'] = datetime.datetime.fromtimestamp(events[0][0], datetime.timezone.utc).isoformat()
        result['duration_s'] = round(events[-1][0] - events[0][0], 3)
        for direction in ('up', 'down'):
            subset = [e for e in events if e[1] == direction]
            seen = set()
            repeats = 0
            for e in subset:
                if e[5]:
                    segment = (e[2], e[5])
                    repeats += segment in seen
                    seen.add(segment)
            result[direction] = dict(payload_bytes=sum(e[5] for e in subset),
                                     repeated_segments=repeats,
                                     syn=sum(bool(e[4] & 2) for e in subset),
                                     syn_without_ack=sum(bool(e[4] & 2) and not (e[4] & 16) for e in subset),
                                     rst=sum(bool(e[4] & 4) for e in subset),
                                     fin=sum(bool(e[4] & 1) for e in subset),
                                     zero_window=sum(e[6] == 0 and not (e[4] & 4) for e in subset))
        # Downstream data -> phone ACK, measured at the PC's USB adapter.
        # Exclude repeated segments from timing. Includes phone delayed ACKs;
        # this is a round trip observation, not a Wi-Fi-only latency measure.
        multiplicity = collections.Counter((e[2], e[5]) for e in events if e[1] == 'down' and e[5])
        pending, latencies = [], []
        delivery_pending, delivery_latencies = [], []
        delivery_bins = collections.defaultdict(list)
        latest_ack = None
        already_acked = 0
        first_reset = next((e[0] for e in events if e[4] & 4), None)
        if first_reset is not None:
            result['first_reset_s'] = round(first_reset - events[0][0], 3)
        for e in events:
            timestamp, direction, seq, ack, flags, size, _, sacks, tsval, tsecr = e
            if first_reset is not None and timestamp >= first_reset:
                break  # Reset acknowledgments are not successful data delivery.
            if direction == 'down' and size and multiplicity[(seq, size)] == 1:
                end = (seq + size) & 0xffffffff
                if latest_ack is not None and ((latest_ack - end) & 0xffffffff) < 0x80000000:
                    already_acked += 1
                else:
                    pending.append((timestamp, end))
                    delivery_pending.append((timestamp, seq, end))
            elif direction == 'up' and flags & 16 and not flags & (2 | 4):
                if latest_ack is None or ((ack - latest_ack) & 0xffffffff) < 0x80000000:
                    latest_ack = ack
                retained = []
                for sent, end in pending:
                    if (ack - end) & 0xffffffff < 0x80000000:
                        latencies.append((timestamp - sent) * 1000)
                    else:
                        retained.append((sent, end))
                pending = retained
                retained = []
                for sent, begin, end in delivery_pending:
                    cumulative = ((ack - end) & 0xffffffff) < 0x80000000
                    selective = any(((begin - left) & 0xffffffff) < 0x80000000 and
                                    ((right - end) & 0xffffffff) < 0x80000000
                                    for left, right in sacks)
                    if cumulative or selective:
                        delay_ms = (timestamp - sent) * 1000
                        delivery_latencies.append(delay_ms)
                        delivery_bins[int((timestamp - events[0][0]) / 30)].append(delay_ms)
                    else:
                        retained.append((sent, begin, end))
                delivery_pending = retained
        result['down_segments_already_acked_on_observation'] = already_acked
        result['phone_sack_packets'] = sum(bool(e[7]) for e in events if e[1] == 'up' and not e[4] & 4)
        if latencies:
            latencies.sort()
            result['pc_to_phone_cumulative_ack_ms'] = dict(n=len(latencies), median=round(statistics.median(latencies), 2),
                                                p95=round(latencies[math.ceil(len(latencies) * .95) - 1], 2),
                                                maximum=round(latencies[-1], 2))
        if delivery_latencies:
            delivery_latencies.sort()
            result['pc_to_phone_ack_or_sack_ms'] = dict(n=len(delivery_latencies), median=round(statistics.median(delivery_latencies), 2),
                                                p95=round(delivery_latencies[math.ceil(len(delivery_latencies) * .95) - 1], 2),
                                                maximum=round(delivery_latencies[-1], 2))
            result['pc_to_phone_delivery_timeline_30s'] = []
            for interval, delays in sorted(delivery_bins.items()):
                delays.sort()
                result['pc_to_phone_delivery_timeline_30s'].append(dict(
                    from_flow_start_s=interval * 30, n=len(delays),
                    median_ms=round(statistics.median(delays), 2),
                    p95_ms=round(delays[math.ceil(len(delays) * .95) - 1], 2),
                    maximum_ms=round(delays[-1], 2)))
        summaries.append(result)
    summaries.sort(key=lambda r: r['up']['payload_bytes'] + r['down']['payload_bytes'], reverse=True)
    return dict(packets=count, decoded_tcp_packets=decoded,
                first_utc=datetime.datetime.fromtimestamp(first, datetime.timezone.utc).isoformat() if first else None,
                last_utc=datetime.datetime.fromtimestamp(last, datetime.timezone.utc).isoformat() if last else None,
                flows=summaries)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('path', type=Path)
    parser.add_argument('--phone', required=True)
    parser.add_argument('--out', type=Path)
    args = parser.parse_args()
    report = analyze(args.path, args.phone)
    if args.out:
        args.out.write_text(json.dumps(report, indent=2), encoding='utf-8')
    print(json.dumps(report, indent=2))
