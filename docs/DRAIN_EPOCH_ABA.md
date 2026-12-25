# Generation-fenced native UI drain callbacks (desktop)

## Finding

Earlier AppKit, GTK4 and Win32 adapters queued an unowned `axp_app *`
address and checked its equality with the current app before draining.
That prevents some post-destroy reads but **does not distinguish allocator
address reuse**. After app A is destroyed and app B is allocated at the
same address, a stale asynchronous drain for A may pass the pointer-equality
check and incorrectly drain B.

The independent iOS hardening branch solves an analogous queued-callback ABA
failure. This change adds the equivalent **native C11, toolkit-neutral**
authority to desktop adapters without modifying the shared runtime ABI.

## Runtime rule

`native/shared/attoxp_drain_epoch.h` uses two C11 atomic fields: a never
wrapping 64-bit generation and the active app address. The trusted UI thread
binds the app *before* its first guest initialization, and revokes that binding
*before* close and destruction. Callback producers snapshot a value ticket
(address plus generation) before queueing; consumers validate **both** fields
on the platform UI thread before touching the current app. A retired ticket
never becomes valid again, including if the address is recycled. No ownership
of the `axp_app` allocation is transferred to the callback.

- AppKit captures the value ticket in its main-queue dispatch closure.
- GTK4 passes an owned ticket to `g_idle_add_full` and frees it using
  `GDestroyNotify` whether delivered or cancelled.
- Win32 transmits the 64-bit generation split across `WPARAM` and
  `LPARAM`, preserving it even in a 32-bit process. The window procedure
  constructs a ticket from **current** trusted app address and the posted
  generation; it never dereferences a callback-supplied pointer.
- All three adapters revoke before close/destroy and release a partially
  initialized app if first guest start fails.

## Acceptance / negative controls

```sh
make test
cc -std=c11 -O1 -g -Wall -Wextra -Werror -pedantic -pthread \
  -fsanitize=address,undefined -fno-omit-frame-pointer \
  tests/drain_epoch_test.c -o /tmp/attoxp_drain_epoch_asan
ASAN_OPTIONS=detect_leaks=1 /tmp/attoxp_drain_epoch_asan
bash scripts/verify_drain_epoch_mutation.sh
python3 tests/native_adapter_lifetime_source_test.py
```

The C test executes 20,000 same-address teardown/rebind cycles, checks
stale vs fresh tickets, rejects foreign addresses and double retirement,
probes cross-thread ticket reads, and denies generation overflow. The source
mutation removes the generation comparison from the real production header:
the test **must fail** and print
`ATTOXP_DESKTOP_DRAIN_EPOCH_MUTANT_CAUGHT` from the harness.

## Evidence ceiling / unresolved hazards

- Host C sanitizers and source mutation are not a substitute for actual
  AppKit, GTK4 and Win32 smoke; validate the same exact PR head in all three
  native GUI jobs with real executed steps and nonzero runner identity.
- Current adapter callbacks still use the **v1 borrowed runtime callback
  contract**, which does not retain an app allocation while an external
  producer executes. This epoch prevents *queued* callback ABA, but does
  not prove that an arbitrary already-running third-party producer cannot
  outlive `axp_app_destroy`. The v2/v3 runtime needs quiescence/refcounts.
- If posting a callback or allocating its ticket fails, its event can remain
  queued. Durable FIFO/backpressure and lossless retry remain separate work
  under the AttoXP v3 liveness issue.
- The generation is an anti-ABA fence, not a security secret or OS process
  sandbox. A hostile same-integrity process capable of injecting GUI
  messages requires separate Win32 event-authority defenses.
- This is not a real compiler-produced `.atto` guest, device signing, or
  release provenance proof. A job with `steps=null` is `NOT_EXECUTED`,
  regardless of conclusion. Independent review remains mandatory.
