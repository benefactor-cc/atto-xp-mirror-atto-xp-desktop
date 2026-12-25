# Strict Win32 guest IR input bytes admission. This is NOT builder proof.
$ErrorActionPreference = 'Stop'
$mode = if ($env:AXP_REQUIRE_PINNED_GUEST) { $env:AXP_REQUIRE_PINNED_GUEST } else { '0' }
switch -CaseSensitive ($mode) {
  '0' {
    if ($env:AXP_GUEST_LL_SHA256) {
      throw 'AXP_GUEST_LL_SHA256 requires AXP_REQUIRE_PINNED_GUEST=1'
    }
    return
  }
  '1' {}
  default { throw 'AXP_REQUIRE_PINNED_GUEST must be exactly 0 or 1' }
}
$guest = $env:AXP_GUEST_LL
$expected = $env:AXP_GUEST_LL_SHA256
if (-not $guest -or -not [System.IO.Path]::IsPathFullyQualified($guest)) {
  throw 'Pinned guest IR requires an absolute AXP_GUEST_LL path'
}
if (-not $expected -or $expected -cnotmatch '^[a-f0-9]{64}$') {
  throw 'Pinned guest IR requires canonical lowercase SHA256'
}
$file = Get-Item -LiteralPath $guest -ErrorAction Stop
if ($file -isnot [System.IO.FileInfo] -or
    ($file.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -ne 0) {
  throw 'Pinned guest IR must be an ordinary non-symlink file'
}
$actual = (Get-FileHash -LiteralPath $guest -Algorithm SHA256).Hash.ToLowerInvariant()
if ($actual -cne $expected) { throw 'Pinned guest IR SHA256 mismatch' }
Write-Output 'ATTOXP_PINNED_GUEST_IR_BYTES_VERIFIED (NOT_COMPILER_ATTESTED)'
