#!/bin/sh
# Test of the filter monitor (STATE:/ATTR:/waiting for the end) on a USB mock with recorded records.
set -e
cd "$(dirname "$0")/.."
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
fail=0

CFLAGS="$(cups-config --cflags) -Wall -std=gnu11"
gcc $CFLAGS -o "$TMP/filtr" src/rastertokxflm.c src/geometry.c src/dither.c src/band.c src/buf.c src/monitor.c \
    src/status.c tests/mock_usb.c $(cups-config --image --libs) -ljbig
python3 tests/make_pattern.py A4 300 "$TMP/p.pgm" "$TMP/p.png"
tests/mkraster A4 300 1 Plain "$TMP/p.ras" "$TMP/p.pgm"

# idle(100) -> transfer(host) -> print -> jam -> cover -> print -> counter 101 + ready
python3 - "$TMP/seq" <<'PY'
import json, os, sys
root = os.path.join(os.getcwd(), 'tests')
base = bytearray(bytes.fromhex(json.loads(open(os.path.join(root, 'status_log.jsonl')).readline())['rekord_hex']))
def rec(alert, dev, prn, counter, host=b'', src=0):
    r = bytearray(base)
    r[20] = 1; r[21:23] = alert.to_bytes(2, 'big')
    r[165], r[166] = dev, prn
    r[76:79] = counter.to_bytes(3, 'big')
    r[108] = src
    r[167:183] = host.ljust(16, b'\0')
    return r.hex()
seq = [rec(10001, 2, 3, 100), rec(10001, 2, 3, 100, b'HOST'), rec(10033, 2, 4, 100, b'HOST', 0x20),
       rec(42632, 5, 1, 100, b'HOST', 0x20), rec(40401, 2, 3, 100), rec(10033, 2, 4, 100, b'HOST', 0x20),
       'ERR', rec(10033, 2, 4, 101, b'HOST', 0x20), rec(10001, 2, 3, 101)]
open(sys.argv[1], 'w').write('\n'.join(seq) + '\n')
PY

KX_MOCK_SEQ="$TMP/seq" DEVICE_URI='usb://Panasonic/KX-FLM651?serial=1&interface=1' \
    "$TMP/filtr" 1 u t 1 "" "$TMP/p.ras" 2> "$TMP/err" > /dev/null

expect() {
    if grep -qF -- "$1" "$TMP/err"; then echo "OK   $1"; else echo "FAIL missing: $1"; fail=1; fi
}
expect "STATE: +media-jam-error"
expect "STATE: +cover-open-error"
expect "STATE: -media-jam-error"
expect "STATE: -cover-open-error"
expect "INFO: Paper jam"
expect "INFO: Cover open"
expect "marker-levels=-3"
if grep -q WARNING "$TMP/err"; then echo "FAIL warning:"; grep WARNING "$TMP/err"; fail=1; fi
exit $fail
