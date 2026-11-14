# AttoXP Desktop

Native desktop adapters for macOS, Windows and Linux.

**Status:** real AppKit, GTK4 and Win32 adapters under `native/`, which run any `.atto` guest. Try `AXP_ACTION=smoke bash scripts/build-unix.sh`, or `scripts/build-windows.ps1` on Windows. `native/desktop_counter.c` is the older headless counter slice.


## Scope

## Strict compiler-generated IR input

`axp --guest-origin compiler` supplies an exact SHA-256 pin for its generated
LLVM guest object. When running a platform script directly, require it explicitly:

```sh
AXP_REQUIRE_PINNED_GUEST=1 \
AXP_GUEST_LL=/absolute/path/to/counter.ll \
AXP_GUEST_LL_SHA256=<64-lowercase-hex-SHA256> \
AXP_APP_NAME=counter AXP_ACTION=smoke bash scripts/build-unix.sh
```

Windows uses the same environment variables with
`pwsh -File scripts/build-windows.ps1`. The scripts validate the IR bytes
before compilation and after linking and reject symlinks, stale inputs, and
noncanonical digests. Test without native UI dependencies using
`bash tests/pinned_guest_ir.test.sh` and on PowerShell using
`pwsh -File tests/pinned_guest_windows.test.ps1`.
Byte checks do not establish signed provenance or GUI/device readiness.


Window lifecycle, UI-thread dispatcher, native handles, capability boundaries and platform-specific accessibility semantics.

## First AttoLang source

`src/desktop_admission.atto` — Reference-only UI-thread/scene/ownership admission predicates.

## First acceptance milestone

Implement and validate real desktop host adapters, per-OS packaging, accessibility and compiled guest execution. Not part of initial M0 mobile parity.

## Project conventions

- Language: **AttoLang**, source extension `.atto`. Legacy `.ores` and older repository naming remain compatibility concerns outside this seed.
- Status per target, and what is not done: [STATUS.md](https://github.com/atto-xp/atto-xp-docs/blob/main/docs/STATUS.md). `.atto` files under `src/` are still pure policy references unless stated otherwise.
- Every native mutation must execute on the platform UI thread, after fresh lifecycle/ownership and relevant permission checks. Messages carry serializable values only, never native views or functions.
- Evidence classes are separate: source/host reference, ABI link, compiler-produced guest, simulator/emulator, and physical device. Zero-step CI is `NOT_EXECUTED`.

## Tracking and dependencies

See [M0 security and evidence gates](https://github.com/ores-truffle-oreslang/oreslang-platform-conformance/issues/329) and its [draft conformance contract](https://github.com/ores-truffle-oreslang/oreslang-platform-conformance/pull/330). Native and compiler work depends on existing AttoLang LLVM, Java/GraalVM, Wasm, .NET and Forge repositories; this repository does not fork a compiler. Cross-organization copying of private code is not authorized merely by linking these resources.
