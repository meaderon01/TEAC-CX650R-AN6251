#!/usr/bin/env bash
# Verify the v1.3 release offline. Does not invoke the programmer.
# --rebuild requires Arduino AVR Boards 1.8.8 in ARDUINO_AVR and
# avr-gcc 7.3.0-atmel3.6.1-arduino7 on PATH (Linux, GNU coreutils).
set -eu
if [[ $# -gt 1 || ( $# -eq 1 && ${1:-} != --rebuild ) ]]; then
    echo 'Usage: bash tools/verify.sh [--rebuild]' >&2
    exit 2
fi
cd "$(dirname "$0")/.."
unset PYTHONOPTIMIZE
python3 - <<'PY'
from hashlib import sha256
from pathlib import Path

image = "5fe70ab76277d17875284602d2d92637d3d5cca409321b5a81399e6ff17ac746"
expected = {
    "programming/Rev_A1/Nano-AIO.ps1": "e9ae8a73f467822f66b749f8756ec3364bef6be07ea19a45d0ce09b984670ace",
    "programming/Rev_A2/Nano-AIO.ps1": "97bc7a4bc2e5d680be59c8f1fcd3cc076c2d4ccce1e9fb4ee4d78bb63f550a03",
    "firmware/build.sh": "5ef9d296b11e1ed51454fda992f9b2a4f8529b145af6e5ddc50583d462057321",
    "firmware/tests/run.sh": "a6b7b63839c1aa42d731b90cabb3dcce9fbfc77688c91d12c4f645fe1fe2d714",
}
for folder in ("firmware", "programming/Rev_A1", "programming/Rev_A2", "simulation/firmware"):
    expected[folder + "/TEAC6251_v13.hex"] = image
for name, digest in expected.items():
    path = Path(name)
    if not path.is_file() or sha256(path.read_bytes()).hexdigest() != digest:
        raise SystemExit("FAIL  missing or changed release file: " + name)
print("PASS  v1.3 images, both programming scripts and build/test scripts")
PY

echo "Running native C++17 regression suites"
bash firmware/tests/run.sh
echo "Checking saved simulation results"
python3 simulation/verify_results.py

if [[ ${1:-} == --rebuild ]]; then
    : "${ARDUINO_AVR:?Set ARDUINO_AVR to the absolute path of Arduino AVR Boards 1.8.8}"
    grep -qx 'version=1.8.8' "$ARDUINO_AVR/platform.txt" || {
        echo "Expected Arduino AVR Boards 1.8.8" >&2
        exit 1
    }
    [[ $(avr-gcc -dumpfullversion) == 7.3.0 ]] || {
        echo "Expected avr-gcc 7.3.0-atmel3.6.1-arduino7 on PATH" >&2
        exit 1
    }
    out=$(mktemp -d)
    trap 'rm -rf "$out"' EXIT
    bash firmware/build.sh "$out"
    cmp firmware/TEAC6251_v13.hex "$out/TEAC6251_v13.hex"
    echo "PASS  freshly built HEX matches v1.3 byte for byte"
fi
