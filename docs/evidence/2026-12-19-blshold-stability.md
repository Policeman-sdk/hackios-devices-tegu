# `bls_hold=1`: withholding the BLS watchdog assertion stops the respring loop

Date: 2026-12-19, Europe/Rome. This is the result of the bounded
`bls_hold=1` test prepared after
`2026-12-19-springboard-bls-watchdog-root-cause.md`.

## What was changed for the test

Only the local userland source used for the phone build was changed:
`userland/src/inject_sb.c` gained a boot-argument-gated
`bls_watchdog_hold()` call in the SpringBoard-injected library. One second
after SpringBoard starts, when `bls_hold=1` is present, it uses the
Objective-C runtime to call `+[BLSAssertion
acquireWithExplanation:observer:attributes:]` with an array containing an
instance of `BLSDisableBacklightWatchdogsAttribute`, retains the returned
assertion for the process lifetime, and logs
`hakios: bls hold: acquireWithExplanation returned ...` (or why the
classes/selector were missing). The string is present in the shipped
`root/lib/libhakios.sb.dylib`. Without `bls_hold=1`, this code path is not
called. No kernel source, Apple system binary, partition table or
persistent iOS volume was modified.

The userland was rebuilt with the same original seven-entry `STOCK_DENY`.
Diagnostic logging was left on SpringBoard stderr; it still produced many
ordinary lines through `CFLOG_FORCE_STDERR`, so only the tail of those
lines survives in pstore. The very early `hakios: bls hold` confirmation
line is not in that retained tail, but the dylib contains it and the
before/after behaviour below identifies the effect.

The new resident volume `root.apfs` has SHA-256
`265a196355eae0e14c3b05ed6424b299c24b202f2da7668b7eaa0e13eb7c7562`
(`flashboot.apfs` stays
`0a1f49dfc79305db0722ad50c81b7c1858b5df0d106ca8dc2594245a5edcf2a6`).
The RAM-only test image `hakios-tegu-ios272-blshold.img`, SHA-256
`709893597ad5964ec59fb86799d4dc2f051cb4ba28a5655367a77837f5df68b2`,
used `QUIET=1`, `touchscreen=2`, `buttons=1`, `bls_hold=1`, the persistent
`darwin` root/cryptex/data arguments and `loader_return_after=600`.

## Result

The image was dispatched at **02:51:36** and the diagnostic returned
through Android at **03:03:31**. Android reported
`sys.boot_completed=1`; no further build, flash or test was launched.
The local raw pstore is `pstore-2026-12-19-blshold.txt` (354,752 bytes).

What the current boot record shows:

* The retained SpringBoard stderr contains **772 lines, all from PID 11**
  (same first SpringBoard PID as a normal boot), at the end of the run.
  After 600 s it had not been replaced by PIDs 12/204/212/225/230/234 or
  any restart.
* Across pstore there are **zero** `Process[...] crashed`, zero
  `aborting for watchdog`, zero `BLS DSM watchdog`, zero `BLS TSM watchdog`,
  zero `the display off/on`, and zero kernel `panic(cpu` records.
* The only `Corpse` line is `[336.658969]: Corpse released, count at 0`
  (after a release for unrelated PID 64); there is no new SpringBoard
  corpse or crash-limit line.
* By contrast the immediately preceding control boot (`crashstderr`, same
  quiet/button/touch arguments without `bls_hold`) recorded SpringBoard
  corpse/PID replacements at 157.85, 203.87, 239.84, 278.20, 312.25 and
  350.49 s, plus the explicit BLS watchdog `abort()` at ~17:42:24 and
  launchd exit reason namespace 32 code 0x2.

Thus retaining the watchdog-disabling BLS assertion for the lifetime of
SpringBoard removes the intentional watchdog abort and the resulting
continuous respring for the full diagnostic window. This is strong
runtime evidence that the new boot-arg-gated hold is effective, although
the early informational `hakios: bls hold` line itself was dropped from
the pstore tail.

## What this does and does not fix

This is a **stability mitigation**, not yet the real hardware-transition
fix. It prevents BacklightServices from killing SpringBoard while its
display-mode/backlight transition never reaches the expected completion;
it does not itself make CoreBrightness/backboardd report that completion.
The next clean build should remove the diagnostic logging spam and
promote the hold for normal boot, then ask the user to verify that the
lock screen remains visible and test touch plus Power/Volume HUD/wake over
a longer physical session. The underlying transition acknowledgement and
the CPU/framebuffer performance work (Mali-G715/iTensor Metal evaluation)
remain the next engineering tasks.

The test process stopped here as requested. Android remains booted on the
Pixel 9a. Temporary logs, helper scripts, raw HFSX dump and superseded
test images from this round were removed; `backup\` with 42 files and its
8 GPT copies, the current `blshold` image and the toolchain were kept.
