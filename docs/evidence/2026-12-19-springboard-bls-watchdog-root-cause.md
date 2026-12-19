# Exact SpringBoard crash reason captured: BacklightServices watchdog aborts during display transition

Date: 2026-12-19, Europe/Rome. This follows the crash-loop evidence in
`2026-12-19-physical-touch-input-and-loop-diagnosis.md`.

## Capturing SpringBoard's own stderr

The first attempt enabled all `os_log` output for SpringBoard through
`OSLOG`. It produced 588 ordinary SpringBoard lines in only 2.2 seconds;
those lines filled the 256 KiB pstore tail and hid the fatal message.
The userland was rebuilt with `OSLOG="com.apple.SpringBoard
com.apple.ReportCrash"` but the generated SpringBoard job had
`OS_ACTIVITY_DT_MODE` and `ACTIVITY_LOG_STDERR` removed from its plist.
`StandardErrorPath=/dev/console` and `CFLOG_FORCE_STDERR=1` were kept, so
stderr/NSLog still reaches the kernel console without the high-volume
`os_log` stream. This only changes diagnostic logging.

The resulting `root.apfs` SHA-256 is
`f46a9cd6137e6729e6d00a9467f57683352129702df8ba9dc5d8631087c04228`.
The RAM-only image `hakios-tegu-ios272-crashstderr.img`, SHA-256
`8fe445031b63ed5c83caab948dd3dde37eec2a91dc78181f669cad73b729b8aa`,
was launched at 02:36:43 with `QUIET=1 buttons=1 touchscreen=2
loader_return_after=320` and returned to Android at 02:43:57. Its local
raw pstore is `pstore-2026-12-19-crashstderr.txt` (355,000 bytes).

## The fatal path

For SpringBoard PID 234, the log shows the BacklightServices display-state
machine (DSM) and backlight transition state machine (TSM) timing out:

```text
2026-12-18 17:42:22.840759-0800 SpringBoard[234:2248] [diagnostics] 18.00s watchdog first fired:"BLS DSM watchdog: 0x102785c80 transition to displayMode:Live duration:0.185000 seqId:1" elapsedTime:18.76s abortContext:<BLSHBacklightDisplayStateMachineAbortContext: ...; displayMode: Live; sleepState: <SWSleepState: waking; 348.49s; phase: initialized; 348.49s>; ... lastSteadyStateDisplayMode: Off; caDisplayState: on; cbDisplayMode: ActiveOn>

2026-12-18 17:42:23.926156-0800 SpringBoard[234:2248] [diagnostics] 20.00s watchdog first fired:"BLS TSM watchdog: TSM:0x10549e1c0:LCD transition to backlight state for event:<BLSBacklightChangeEvent: ...; state: ActiveOn; previousState: Off; request: <BLSBacklightChangeRequest: ...; requestedState: On/Active; explanation: boot; ...>; LCD>" elapsedTime:20.18s ...

2026-12-18 17:42:24.074408-0800 SpringBoard[234:2248] [diagnostics] aborting for watchdog. BLS backlight debug logging enabled:NO isPotentialHang:NO "BLS DSM watchdog: 0x102785c80 transition to displayMode:Live duration:0.185000 seqId:1"
```

Launchd confirms that this is the deliberate process exit reason, not an
unexplained signal:

```text
com.apple.xpc.launchd|2026-12-18 17:42:36.554112 (user/501/com.apple.SpringBoard [234]) <Notice>: exited with exit reason (namespace: 32 code: 0x2) - BLS DSM watchdog: 0x102785c80 transition to displayMode:Live duration:0.185000 seqId:1, ran for 32764ms
```

Immediately before the abort, SpringBoard also records cancellation of a
`BLSAssertion` whose descriptor was `"Prevent watchdog during startup"`
and whose attributes were `BLSIgnoreWhenBacklightInactivatesAttribute` and
`BLSDisableBacklightWatchdogsAttribute`. It had been acquired at about
17:42:00.525 for 19 s 585 ms and was cancelled at 17:42:20.113, just
before the watchdog first fired at 17:42:22.84 and the abort at 17:42:24.07.

The current buffer records the same respring sequence across successive
SpringBoard PIDs: corpse allowed 2..5 and too-many-corpse failures at
157.85, 203.87, 239.84, 278.20, 312.25 and 350.49 s, with backboardd
display off/on pairs interleaved. No kernel panic or watchdog reset is
involved.

## Interpretation and next fix

The backlight/display hardware has been asked to go from Off/ActiveOff to
Live/ActiveOn during boot. CoreAnimation and CoreBrightness report `on`
and `ActiveOn`, but BLS never observes completion of the transition:
DSM stays at `lastSteadyStateDisplayMode: Off`, and TSM does not complete
the LCD boot request. After its 18/20 s watchdogs expire, BacklightServices
calls `abort()` inside SpringBoard by design. The loop is therefore a
**BLS transition-completion/timeout problem**, compounded by the slow
display path, not the earlier Objective-C diagnostic crash and not random
memory corruption.

The startup assertion that disables these watchdogs expires too soon for
this port. A bounded next experiment is to acquire a
`BLSAssertion` with `BLSDisableBacklightWatchdogsAttribute` from our
injected SpringBoard library and retain it (boot-arg gated), to test
whether preventing the intentional abort restores a stable UI. That
mitigates the symptom; the proper fix is to make the display/backlight
transition state actually complete and report back to BLS. No such
runtime hook has been placed yet; this document records the captured
cause only.
