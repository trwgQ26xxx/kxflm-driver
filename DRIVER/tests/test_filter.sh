#!/bin/sh
# Byte-by-byte comparison: C filter vs gen_prn.py on a black-and-white image (no dithering).
# Requires: make (built filter), python3 + Pillow, tests/jbig/pbmtojbg (or pbmtojbg in PATH).
set -e
cd "$(dirname "$0")/.."
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
HOST=$(hostname | cut -d. -f1 | tr a-z A-Z)
fail=0

check() { # name paper dpi copies media toner(0/1)
    name=$1 papier=$2 dpi=$3 kopie=$4 nosnik=$5 toner=$6
    python3 tests/make_pattern.py "$papier" "$dpi" "$TMP/p.pgm" "$TMP/p.png"
    case $nosnik in 1) mt=Transparency;; 2) mt=Envelope;; 3) mt=Thick;; *) mt=Plain;; esac
    tonerarg=""; opt=""
    if [ "$toner" = 1 ]; then tonerarg="--oszczedzanie"; opt="TonerSave=True"; fi
    tests/mkraster "$papier" "$dpi" "$kopie" "$mt" "$TMP/p.ras" "$TMP/p.pgm"
    out/rastertokxflm 1 linux Dokument "$kopie" "$opt" "$TMP/p.ras" > "$TMP/c.prn" 2> /dev/null
    python3 tests/gen_prn.py "$TMP/p.png" -o "$TMP/py.prn" --papier "$papier" --dpi "$dpi" \
        --kopie "$kopie" --nosnik "$nosnik" --dopasuj brak --host "$HOST" $tonerarg > /dev/null
    if cmp -s "$TMP/c.prn" "$TMP/py.prn"; then
        echo "OK   $name ($(wc -c < "$TMP/c.prn") B)"
    else
        echo "FAIL $name: $(cmp "$TMP/c.prn" "$TMP/py.prn" 2>&1 | head -1)"
        fail=1
    fi
}

check "A4 600 dpi"            A4     600 1 0 0
check "A4 300 dpi, 2 copies"   A4     300 2 0 0
check "Letter 600 dpi, transparency" Letter 600 1 1 0
check "DL 600 dpi, envelope"   DL     600 1 2 0
check "A4 600, toner, thick"  A4     600 1 3 1
exit $fail
