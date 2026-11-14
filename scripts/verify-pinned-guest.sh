#!/usr/bin/env bash
# Explicit guest IR byte admission. A digest match is NOT builder attestation.
set -euo pipefail
mode="${AXP_REQUIRE_PINNED_GUEST:-0}"
case "$mode" in
  0)
    if [ -n "${AXP_GUEST_LL_SHA256:-}" ]; then
      echo 'AXP_GUEST_LL_SHA256 requires AXP_REQUIRE_PINNED_GUEST=1' >&2
      exit 2
    fi
    exit 0
    ;;
  1) ;;
  *)
    echo 'AXP_REQUIRE_PINNED_GUEST must be exactly 0 or 1' >&2
    exit 2
    ;;
esac
file="${AXP_GUEST_LL:-}"
want="${AXP_GUEST_LL_SHA256:-}"
case "$file" in
  /*) ;;
  *) echo 'Pinned guest IR requires an absolute AXP_GUEST_LL path' >&2; exit 2 ;;
esac
if [ ! -f "$file" ] || [ ! -r "$file" ] || [ -L "$file" ]; then
  echo 'Pinned guest IR is missing, unreadable or a symlink' >&2
  exit 2
fi
if ! [[ "$want" =~ ^[0-9a-f]{64}$ ]]; then
  echo 'Pinned guest IR requires canonical lowercase SHA256' >&2
  exit 2
fi
if command -v sha256sum >/dev/null 2>&1; then
  got="$(sha256sum -- "$file" | cut -d' ' -f1)"
elif command -v shasum >/dev/null 2>&1; then
  got="$(shasum -a 256 -- "$file" | cut -d' ' -f1)"
else
  echo 'Cannot verify IR digest: no SHA256 tool' >&2
  exit 2
fi
if [ "$got" != "$want" ]; then
  echo 'Pinned guest IR SHA256 mismatch' >&2
  exit 2
fi
echo 'ATTOXP_PINNED_GUEST_IR_BYTES_VERIFIED (NOT_COMPILER_ATTESTED)'
