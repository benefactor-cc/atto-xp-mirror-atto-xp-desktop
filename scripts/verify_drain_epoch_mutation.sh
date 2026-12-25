#!/usr/bin/env bash
# Production-header mutation, NOT native AppKit/GTK/Win32 or compiler guest proof.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/native/shared" "$tmp/tests"
cp "$root/tests/drain_epoch_test.c" "$tmp/tests/drain_epoch_test.c"
python3 - "$root/native/shared/attoxp_drain_epoch.h" "$tmp/native/shared/attoxp_drain_epoch.h" <<'PY'
import sys
from pathlib import Path
content = Path(sys.argv[1]).read_text()
original = 'before == ticket.generation'
assert content.count(original) == 1, 'production epoch comparison not unique'
Path(sys.argv[2]).write_text(content.replace(original, 'before > 0'))
PY
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -pedantic -pthread \
  "$tmp/tests/drain_epoch_test.c" -o "$tmp/drain_epoch_mutant"
if "$tmp/drain_epoch_mutant" >"$tmp/mutation.log" 2>&1; then
  echo "ATTOXP_DESKTOP_DRAIN_EPOCH_MUTANT_ESCAPED" >&2
  exit 1
fi
grep -Fq 'DRAIN_EPOCH_FAIL' "$tmp/mutation.log"
echo 'ATTOXP_DESKTOP_DRAIN_EPOCH_MUTANT_CAUGHT'
