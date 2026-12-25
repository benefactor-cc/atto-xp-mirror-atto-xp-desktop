#!/usr/bin/env bash
# Runnable on Linux and macOS, without UI platform SDK or compiler.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
checker="$root/scripts/verify-pinned-guest.sh"
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT
printf '; sample IR bytes, never executable compiler evidence\n' >"$tmp/guest.ll"
if command -v sha256sum >/dev/null; then
  want="$(sha256sum "$tmp/guest.ll" | cut -d' ' -f1)"
else
  want="$(shasum -a 256 "$tmp/guest.ll" | cut -d' ' -f1)"
fi
run() { env "$@" bash "$checker" >/dev/null 2>&1; }
deny() {
  if run "$@"; then echo "invalid pinned guest accepted: $*" >&2; exit 1; fi
}
# Opt-in pin verifier recognizes ordinary demo mode, not signed build proof.
run AXP_REQUIRE_PINNED_GUEST=0
run AXP_REQUIRE_PINNED_GUEST=1 AXP_GUEST_LL="$tmp/guest.ll" AXP_GUEST_LL_SHA256="$want"
deny AXP_REQUIRE_PINNED_GUEST=1
deny AXP_REQUIRE_PINNED_GUEST=auto
deny AXP_REQUIRE_PINNED_GUEST=0 AXP_GUEST_LL_SHA256="$want"
deny AXP_REQUIRE_PINNED_GUEST=1 AXP_GUEST_LL=guest.ll AXP_GUEST_LL_SHA256="$want"
deny AXP_REQUIRE_PINNED_GUEST=1 AXP_GUEST_LL="$tmp/missing.ll" AXP_GUEST_LL_SHA256="$want"
deny AXP_REQUIRE_PINNED_GUEST=1 AXP_GUEST_LL="$tmp/guest.ll" AXP_GUEST_LL_SHA256="A$want"
deny AXP_REQUIRE_PINNED_GUEST=1 AXP_GUEST_LL="$tmp/guest.ll" AXP_GUEST_LL_SHA256="$(printf '0%.0s' {1..64})"
ln -s "$tmp/guest.ll" "$tmp/link.ll"
deny AXP_REQUIRE_PINNED_GUEST=1 AXP_GUEST_LL="$tmp/link.ll" AXP_GUEST_LL_SHA256="$want"
printf '; modified while preparing build\n' >>"$tmp/guest.ll"
deny AXP_REQUIRE_PINNED_GUEST=1 AXP_GUEST_LL="$tmp/guest.ll" AXP_GUEST_LL_SHA256="$want"
echo "ATTOXP_PINNED_GUEST_IR_HOST_NEGATIVES_PASS (NOT_COMPILER_OR_DEVICE)"
