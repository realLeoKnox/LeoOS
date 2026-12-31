#!/usr/bin/env bash
# Run from any working directory after loading the ESP-IDF environment.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${IDF_PATH:?Source the ESP-IDF export script first}"
tmp=$(mktemp -d)
trap 'rm -f "$tmp/check"; rmdir "$tmp"' EXIT
for file in tests/*.c; do
    "${CC:-cc}" -Imain "$file" -o "$tmp/check" -lm
    "$tmp/check"
    echo "PASS $file"
done
python3 tests/test_boot_pin.py
python3 tests/test_weather.py
python3 tests/test_wifi_poll.py
python3 tests/test_voice_mcp.py
node tests/test_places.cjs
python3 tests/test_remote.py
