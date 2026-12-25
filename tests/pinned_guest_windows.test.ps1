# Fail-closed Win32 verifier tests. Does not require clang or a GUI.
$ErrorActionPreference = 'Stop'
$script = Join-Path $PSScriptRoot '../scripts/verify-pinned-guest.ps1'
$dir = Join-Path ([System.IO.Path]::GetTempPath()) ("attoxp-pinned-ir-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $dir -Force | Out-Null
try {
  $guest = Join-Path $dir 'guest.ll'
  [System.IO.File]::WriteAllText($guest, 'define i64 @hello() { ret i64 42 }')
  $hash = (Get-FileHash -LiteralPath $guest -Algorithm SHA256).Hash.ToLowerInvariant()

  function Verify-Case([bool]$expected, [string]$mode,
                       [string]$file, [string]$digest) {
    $env:AXP_REQUIRE_PINNED_GUEST = $mode
    $env:AXP_GUEST_LL = $file
    $env:AXP_GUEST_LL_SHA256 = $digest
    $accepted = $false
    try {
      & $script *> $null
      $accepted = $true
    } catch {
      $accepted = $false
    }
    if ($accepted -ne $expected) {
      throw "Unexpected verifier acceptance=$accepted mode=$mode file=$file digest=$digest"
    }
  }
  Verify-Case $true '0' '' ''
  Verify-Case $true '1' $guest $hash
  Verify-Case $false '1' '' $hash
  Verify-Case $false '1' 'relative.ll' $hash
  Verify-Case $false '1' $guest ('0' * 64)
  Verify-Case $false '1' $guest $hash.ToUpperInvariant()
  Verify-Case $false 'bad' $guest $hash
  Verify-Case $false '0' $guest $hash
  [System.IO.File]::AppendAllText($guest, '; stale checksum')
  Verify-Case $false '1' $guest $hash
  Write-Output 'ATTOXP_WIN32_PINNED_GUEST_NEGATIVES_PASS (NOT_GUI_OR_COMPILER)'
} finally {
  Remove-Item -LiteralPath $dir -Recurse -Force -ErrorAction SilentlyContinue
  Remove-Item Env:AXP_REQUIRE_PINNED_GUEST -ErrorAction SilentlyContinue
  Remove-Item Env:AXP_GUEST_LL -ErrorAction SilentlyContinue
  Remove-Item Env:AXP_GUEST_LL_SHA256 -ErrorAction SilentlyContinue
}
