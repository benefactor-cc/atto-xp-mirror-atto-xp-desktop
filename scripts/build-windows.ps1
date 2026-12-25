# Builds a native Win32 app with LLVM clang. `axp` sets these; the defaults build a
# vendored example. AXP_ACTION: build, run or smoke.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$vendor = Join-Path $root 'vendor/attoxp'
$app = if ($env:AXP_APP_NAME) { $env:AXP_APP_NAME } else { 'counter' }
$guest = if ($env:AXP_GUEST_LL) { $env:AXP_GUEST_LL } else { Join-Path $vendor "atto-xp-examples/guest/$app.ll" }
$smoke = if ($env:AXP_SMOKE_C) { $env:AXP_SMOKE_C } else { Join-Path $vendor "atto-xp-examples/apps/$app/smoke.c" }
$action = if ($env:AXP_ACTION) { $env:AXP_ACTION } else { 'build' }
# Check exact IR bytes before any native compilation.
& "$PSScriptRoot/verify-pinned-guest.ps1" | Out-Null
$out = if ($env:AXP_OUT) { $env:AXP_OUT } else { Join-Path $root ".build/windows/$app" }
New-Item -ItemType Directory -Force -Path $out | Out-Null

function Invoke-Checked { param([string]$Tool, [string[]]$Arguments)
  & $Tool @Arguments
  if ($LASTEXITCODE -ne 0) { throw "$Tool failed with exit code $LASTEXITCODE" }
}

$guestObject = Join-Path $out 'guest.obj'
Invoke-Checked clang @('-O2', '-Wno-override-module', '-x', 'ir', $guest, '-c', '-o', $guestObject)

$binary = Join-Path $out "$app.exe"
Invoke-Checked clang @(
  '-std=c11', '-O2', '-g', '-Wall', '-Wextra', '-D_CRT_SECURE_NO_WARNINGS', '-fuse-ld=lld',
  "-I$vendor/atto-xp-abi/include", "-I$vendor/atto-xp-runtime/include",
  "$vendor/atto-xp-abi/native/attoxp_wire.c",
  "$vendor/atto-xp-abi/native/attoxp_guest_glue.c",
  "$vendor/atto-xp-runtime/native/attoxp_app.c",
  "$vendor/atto-xp-runtime/native/attoxp_handle_table.c",
  "$vendor/atto-xp-runtime/native/attoxp_smoke.c",
  $smoke, "$root/native/windows/attoxp_win32.c", $guestObject,
  '-luser32', '-lgdi32', '-lbcrypt', '-o', $binary)

# Revalidate IR bytes after linking, before executing the app.
& "$PSScriptRoot/verify-pinned-guest.ps1" | Out-Null

switch ($action) {
  'build' { Write-Output "built $binary" }
  'run' { & $binary; exit $LASTEXITCODE }
  'smoke' {
    $env:AXP_SMOKE = '1'
    & $binary
    exit $LASTEXITCODE
  }
  default { throw "unknown AXP_ACTION: $action" }
}
