#!/bin/sh
# Headless regression suite for the Kroz trilogy C port.
set -eu
cd "$(dirname "$0")/.."
make kroz-headless caverns-headless dungeons-headless >/dev/null
mkdir -p tests/out tests/tmp

run() {
    bin=$1
    name=$2
    script=$3
    d="tests/tmp/$name"
    mkdir -p "$d"
    echo "== $name"
    KROZ_DATA_DIR="$d" "$bin" --script "tests/$script" --max-ms 120000
}

mk_save() {
    path=$1
    shift
    python3 - "$path" "$@" <<'PY'
import pathlib, struct, sys
path = pathlib.Path(sys.argv[1])
vals = [int(x) for x in sys.argv[2:]]
path.write_bytes(struct.pack('<10iQi', *vals) + b'\0' * 4)
PY
}

# --- Kingdom of Kroz ---
rm -rf tests/tmp/smoke
run ./kroz-headless smoke smoke.txt

rm -rf tests/tmp/gameplay
run ./kroz-headless gameplay gameplay.txt
[ -s tests/tmp/gameplay/KINGDOM.DAT ] || { echo "kingdom save file missing"; exit 1; }

rm -rf tests/tmp/restore
mkdir -p tests/tmp/restore
cp tests/tmp/gameplay/KINGDOM.DAT tests/tmp/restore/KINGDOM.DAT
run ./kroz-headless restore restore.txt

rm -rf tests/tmp/even
mkdir -p tests/tmp/even
mk_save tests/tmp/even/KINGDOM.DAT 2 0 20 1 0 0 2 8 10 10 0 0
run ./kroz-headless even even_level.txt

rm -rf tests/tmp/win
mkdir -p tests/tmp/win
mk_save tests/tmp/win/KINGDOM.DAT 25 0 20 1 0 10 2 8 34 14 0 0
run ./kroz-headless win win.txt
[ -s tests/tmp/win/KINGDOM.HS ] || { echo "kingdom high score file missing"; exit 1; }

rm -rf tests/tmp/soak
run ./kroz-headless soak soak.txt

rm -rf tests/tmp/quit
run ./kroz-headless quit quit.txt

# --- Caverns of Kroz ---
rm -rf tests/tmp/caverns_smoke
run ./caverns-headless caverns_smoke caverns_smoke.txt

rm -rf tests/tmp/caverns_gameplay
run ./caverns-headless caverns_gameplay caverns_gameplay.txt
[ -s tests/tmp/caverns_gameplay/CAVERNS.DAT ] || { echo "caverns save file missing"; exit 1; }

rm -rf tests/tmp/caverns_restore
mkdir -p tests/tmp/caverns_restore
cp tests/tmp/caverns_gameplay/CAVERNS.DAT tests/tmp/caverns_restore/CAVERNS.DAT
run ./caverns-headless caverns_restore caverns_restore.txt

rm -rf tests/tmp/caverns_level40
mkdir -p tests/tmp/caverns_level40
mk_save tests/tmp/caverns_level40/CAVERNS.DAT 40 1234 20 10 2 1 2 8 33 3 0 0
run ./caverns-headless caverns_level40 caverns_level40.txt

rm -rf tests/tmp/caverns_quit
run ./caverns-headless caverns_quit caverns_quit.txt

# --- Dungeons of Kroz ---
rm -rf tests/tmp/dungeons_smoke
run ./dungeons-headless dungeons_smoke dungeons_smoke.txt

rm -rf tests/tmp/dungeons_gameplay
run ./dungeons-headless dungeons_gameplay dungeons_gameplay.txt
[ -s tests/tmp/dungeons_gameplay/DUNGEONS.DAT ] || { echo "dungeons save file missing"; exit 1; }

rm -rf tests/tmp/dungeons_restore
mkdir -p tests/tmp/dungeons_restore
cp tests/tmp/dungeons_gameplay/DUNGEONS.DAT tests/tmp/dungeons_restore/DUNGEONS.DAT
run ./dungeons-headless dungeons_restore dungeons_restore.txt

rm -rf tests/tmp/dungeons_level30
mkdir -p tests/tmp/dungeons_level30
mk_save tests/tmp/dungeons_level30/DUNGEONS.DAT 30 4321 10 1 0 0 2 8 2 13 0 0
run ./dungeons-headless dungeons_level30 dungeons_level30.txt

rm -rf tests/tmp/dungeons_quit
run ./dungeons-headless dungeons_quit dungeons_quit.txt

echo "ALL TESTS PASSED"
