#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

echo "[1/4] Checking core/ has no <iostream> usage..."
if grep -rnE "iostream|std::cout|std::cin|std::cerr|std::clog|Sleep\(|usleep\(|exit\(" core/; then
  echo "ERROR: Forbidden I/O or delay found in core/"
  exit 1
fi
echo "OK: core/ has zero I/O."

echo "[2/4] Building all targets..."
if command -v make >/dev/null 2>&1; then
  make clean && make all
elif command -v mingw32-make >/dev/null 2>&1; then
  mingw32-make clean && mingw32-make all
else
  echo "ERROR: make or mingw32-make not found."
  exit 1
fi

echo "[3/4] Running core unit tests..."
if [[ -f ./test_core.exe ]]; then
  ./test_core.exe
  CLI_BIN="./campus_cli.exe"
else
  ./test_core
  CLI_BIN="./campus_cli"
fi

echo "[4/4] Verifying CLI output matches tests/baseline.txt..."
TMP_OUT="$(mktemp)"
trap 'rm -f "$TMP_OUT"' EXIT
printf "17\n7\nMain Gate\nSports Ground\n8\nMain Gate\nLibrary\nInnovation Hub\nMedical Centre\nHostel\nSports Ground\n\ny\n12\n4\n15\n0\n" | "$CLI_BIN" > "$TMP_OUT"
diff -u tests/baseline.txt "$TMP_OUT"
echo "OK: CLI output matches tests/baseline.txt byte-for-byte."
