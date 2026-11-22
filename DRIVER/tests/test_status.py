#!/usr/bin/env python3
"""Compares the C decoder (kxflm-status --hex -j) with statusdec.py on records from status_log.jsonl."""
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import statusdec  # noqa: E402

exe = os.path.join(HERE, '..', 'out', 'kxflm-status')
seen, bad, n = set(), 0, 0
for line in open(os.path.join(HERE, 'status_log.jsonl')):
    rec = bytes.fromhex(json.loads(line)['rekord_hex'])
    if rec in seen:
        continue
    seen.add(rec)
    ref = statusdec.decode(rec)
    p = subprocess.run([exe, '--hex', rec.hex(), '-j'], capture_output=True, text=True)
    c = json.loads(p.stdout)
    exp = {
        'alerts': [a[0] for a in ref['alerty']],
        'lcd': [ref['lcd1'], ref['lcd2']],
        'devstatus': ref['devstatus'], 'prnstatus': ref['prnstatus'],
        'host': ref['host_zadania'], 'firmware': ref['firmware'],
        'counter': int.from_bytes(rec[76:79], 'big'),
    }
    got = {
        'alerts': [a['code'] for a in c['alerts']], 'lcd': c['lcd'],
        'devstatus': c['devstatus'], 'prnstatus': c['prnstatus'],
        'host': c['host'], 'firmware': c['firmware'], 'counter': c['page_counter'],
    }
    n += 1
    if exp != got:
        bad += 1
        if bad <= 3:
            print('DIFF', exp, got)

# Mapping of alerts to printer-state-reasons (log record with substituted alerts)
base = bytearray(bytes.fromhex(json.loads(open(os.path.join(HERE, 'status_log.jsonl')).readline())['rekord_hex']))
def reasons(alerts, dev=2, prn=3):
    r = bytearray(base)
    r[20] = len(alerts)
    for i, a in enumerate(alerts):
        r[21 + 2 * i:23 + 2 * i] = a.to_bytes(2, 'big')
    r[165], r[166] = dev, prn
    p = subprocess.run([exe, '--hex', r.hex(), '-j'], capture_output=True, text=True)
    return json.loads(p.stdout)['reasons']
cases = [
    ([10001], 2, 3, []),
    ([10033], 2, 4, []),
    ([42632], 5, 1, ['media-jam-error']),
    ([40401, 10104], 2, 3, ['cover-open-error', 'toner-low-warning']),
    ([41190], 2, 3, ['media-empty-error']),
    ([], 5, 1, ['other-error']),
]
for alerts, dev, prn, exp in cases:
    got = reasons(alerts, dev, prn)
    if got != exp:
        bad += 1
        print('DIFF reasons', alerts, exp, got)

print(f'{"OK  " if not bad else "FAIL"} status: {n} unique records, {bad} differences')
sys.exit(1 if bad else 0)
