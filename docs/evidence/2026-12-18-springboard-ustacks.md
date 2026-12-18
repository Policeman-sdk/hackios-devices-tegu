# SpringBoard main-thread stack while the flash-root boot is still slow

Date: 2026-12-18 (Europe/Rome). The touch-enabled kernel and persistent
root/cryptex/HFSX volumes from `2026-12-18-touch-driver-polling.md` were
booted with the kernel's existing `ustacks` diagnostic enabled. This run
changed no on-disk source or volume contents.

## Diagnostic payload

The RAM-only image `hakios-tegu-ios272-ustacks-sb.img` (SHA-256
`e7988f2e1692484620ee5c5b09786253224ff8a0a53c135f9456347dac2e0bf8`) kept the
same arguments and added:

```text
ustacks=SpringBoard ustacks_at=180 ustacks_threads=1 ustacks_count=1
loader_return_after=220
```

It booted from Android through `fastboot boot` and returned to Android
through the requested `return_panic`. The local raw pstore is
`pstore-ios272-ustacks-sb.txt`; only the sanitized stack and counters below
are published. The returned tail has no early panic, no
`Process[...] crashed` line, and reports 3,627 verified writes /
67,874,816 bytes to the persistent data region with 0 refused.

## Captured stack

The timer fired at uptime 224.118 s. The kernel logged one thread for
`SpringBoard[11]`, shared-cache slide `0x1fda4000`, thread `0xd9`:

```text
ustacks:  thread 0xd9: 0x25c98dcd4 0x25c991308 0x25c991228 0x25c991074 0x1cf18b89c 0x1cf18bce8 0x1a0357ae0 0x1afc11c18 0x1afc30568 0x1afc12860 0x1a9ec36a4 0x1e5b7849c 0x2470a3fa4 0x1a022c524 0x0
```

`devices/tegu/tools/a2s_lite.py` against this IPSW's
`dyld_shared_cache_arm64e` and slide `0x1fda4000` resolved the stack, from
the trapped frame up, as:

```text
libsystem_kernel.dylib: _mach_msg2_trap + 0x8
libsystem_kernel.dylib: _mach_msg_overwrite + 0x1a8
libsystem_kernel.dylib: _mach_msg + 0x18
libdispatch.dylib: <redacted> + 0x1f0
libdispatch.dylib: _dispatch_mach_send_with_result_and_wait_for_reply + 0x3c
libxpc.dylib: _xpc_connection_send_message_with_reply_sync + 0x12c
BoardServices: <redacted> + 0x1c0
BoardServices: <redacted> + 0xfc
BoardServices: <redacted> + 0x498
BackBoardServices: <redacted> + 0x1fc
FrontBoard: _FBSystemShellInitialize + 0x2dc
SpringBoard: _SBSystemAppMain + 0x141c
dyld: <redacted> + 0x1958
```

At this point SpringBoard's main thread is blocked in the synchronous
FrontBoard/BoardServices initialization path, waiting for an XPC reply.
This is consistent with the low frame counters; it does not by itself name
the unresponsive peer or prove a deadlock. A longer diagnostic run with
`ustacks=top` is in progress to distinguish a busy migration from an idle
wait.
