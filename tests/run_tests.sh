#!/bin/sh
# Headless regression suite for the Kingdom of Kroz C port.
set -eu
cd "$(dirname "$0")/.."
make kroz-headless >/dev/null
BIN=./kroz-headless
mkdir -p tests/out tests/tmp

run() {
    name=$1
    script=$2
    d="tests/tmp/$name"
    if [ "$name" != "restore" ]; then
        rm -rf "$d"
    fi
    mkdir -p "$d"
    if [ "$name" = "even" ]; then
        python3 -c "import pathlib,struct; pathlib.Path('$d/KINGDOM.DAT').write_bytes(struct.pack('<10iQi', 2,0,20,1,0,0,2,8,10,10,0,0)+b'\\0'*4)"
    fi
    if [ "$name" = "win" ]; then
        python3 -c "import pathlib,struct; pathlib.Path('$d/KINGDOM.DAT').write_bytes(struct.pack('<10iQi', 25,0,20,1,0,10,2,8,34,14,0,0)+b'\\0'*4)"
    fi
    echo "== $name"
    KROZ_DATA_DIR="$d" "$BIN" --script "tests/$script" --max-ms 120000
}

run smoke smoke.txt
run gameplay gameplay.txt
[ -s tests/tmp/gameplay/KINGDOM.DAT ] || { echo "save file missing"; exit 1; }

mkdir -p tests/tmp/restore
rm -f tests/tmp/restore/*
cp tests/tmp/gameplay/KINGDOM.DAT tests/tmp/restore/KINGDOM.DAT
echo "== restore"
KROZ_DATA_DIR="tests/tmp/restore" "$BIN" --script tests/restore.txt --max-ms 120000

run even even_level.txt
run win win.txt
[ -s tests/tmp/win/KINGDOM.HS ] || { echo "high score file missing"; exit 1; }
run soak soak.txt
echo "ALL TESTS PASSED"
