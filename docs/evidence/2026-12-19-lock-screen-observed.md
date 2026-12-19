# iOS lock screen rendered on the Pixel 9a — physical input and stability still fail

Date: 2026-12-19, Europe/Rome. This is evidence from the maintainer who was
physically present at the phone; the agent was not. Photographic stills were
supplied locally to the agent for diagnosis. No photo or video is included in
this repository or uploaded to the tracker.

## Image under test

The phone was booted RAM-only at 01:23:28 with
`hakios-tegu-ios272-stay-touch.img`, SHA-256
`c4bc4158bb6f53f9b0c47b0c9586c15c78ffc92b332235360c41cd581319d6fc`.
That image restores the original seven-entry `STOCK_DENY` baseline (including
`com.apple.siriactionsd`), keeps the guarded `SBAirplaneModeController`
diagnostic, enables the Synaptics driver with `touchscreen=2`, and has
**no `return_panic` and no `loader_return_after`**:

```text
-v cpus=1 ufs=2 ufs_write=1 root_apfs=ufs_darwin var_hfs=ufs_darwin_data
touchscreen=2 ignition_force_dylib_root=cryptex launchd_unsecure_cache=1
usbmux=1 hakios_arm64e=1
```

The host observed the Apple USB composite device enumerate about 52 seconds
after dispatch, and it was still present at 01:26:42 without Android ADB.
The phone therefore stayed in iOS rather than executing a planned return.

## What the maintainer observed

1. **Positive visual confirmation of the lock screen.** The phone rendered
   an iOS lock screen: the large clock read **4:30**, the date read
   **Fri Dec 18**, and the bottom prompt read **Swipe up to open**. Other
   stills show the same lock-screen elements overlaid on/among dense verbose
   kernel console text. This is the first visual evidence that SpringBoard's
   UI actually reaches the display, not merely that its process exists.
2. **Physical touch produced no effect.** Tapping the glass did not dismiss
   or interact with the lock screen. The earlier automated boots had zero
   physical contacts; this observation is stronger: a real finger was used
   and still produced no visible input. It is not yet known whether the
   Synaptics driver failed to receive `touch` reports, failed to deliver them
   through IOHID/backboardd, or whether the UI was too busy/respringing to
   process them.
3. **The UI does not remain displayed continuously.** The lock screen stays
   visible for a while, then disappears and the display is again filled by
   verbose kernel text, after which the lock screen returns. The maintainer
   describes this as a repeating lock-screen/verbose-console loop. The
   period was not measured and the full cause has not yet been read from a
   log. Candidate causes such as a SpringBoard crash/respring, a very slow
   framebuffer, or another Darwin service failure are hypotheses, not
   established cause.

This supersedes the earlier statement that no visible Home Screen or usable
UI had been observed. The verified state now is: **lock screen visibly
rendered; physical touch ineffective; unstable repeated return to verbose
output**. It is still not a usable iOS installation and the Setup
Assistant/Home Screen have not been reached interactively.

## Evidence provenance and next capture

The stills remain local under `C:\Users\emanu\tegu-artifacts\user-photos\2026-12-19`
and none was uploaded. A clean lock-screen still has original attachment
SHA-256 `5fd7dce9c2d740e717ae613771509469c60ae4236ab5f4a7c971323df0855122`;
a still showing lock-screen elements among verbose text has SHA-256
`36c33516a8c6f9e68beb240e3df5dadbbb21dfbfa567ff30f32808f4b7454f55`.
The photos are not machine logs and cannot identify the kernel fault.

Because this payload intentionally never returns, pstore was not read
during the live session. The next diagnostic step is to return the phone
to Android (user-initiated reboot is sufficient), read
`/sys/fs/pstore/console-ramoops-0` and the HFSX logs/crash reports, and
look specifically for `Process[...] crashed: SpringBoard`, panic text,
watchdog resets and `akita touch` messages/counters during the physical
touch. A follow-up payload can use `QUIET=1` to keep verbose text off the
panel and a diagnostic `ustacks` sample or USB log so normal lock-screen
rendering is easier to distinguish from a respring.

## Prepared follow-up payload (not yet booted)

`hakios-tegu-ios272-quiet-loopdiag.img` was prepared after the physical
observation; its SHA-256 is
`7bf380c853e80e5894d9a4871210db01cb5371f8ec54d516a1a350c6252638d3`.
It keeps the stable original deny-list userland, `touchscreen=2` and the
persistent `darwin` root/cryptex/data volumes, but:

* sets `QUIET=1`, so the panel is not continuously covered by kernel
  verbose output; the kernel still keeps its log in memory;
* takes `ustacks=top` samples every 60 s from 120 s, to see whether a
  single process (SpringBoard, backboardd or the Siri worker) is spinning
  during the visible loop;
* enables `touch_lat=1`, which makes every sample actually posted by a
  touch driver go into the loader log, and `show_taps=1`, which draws
  fingers read from the separate `/dev/hakios-touch-tap` queue. Together
  with the existing `akita touch: ... touch N` counters, this distinguishes
  whether the chip sends TCM touch reports, whether the driver posts them,
  and whether the UI-side reader consumes them;
* sets `loader_return_after=600` only for this diagnostic run, so the
  kernel returns its log and the phone enters Android without needing a
  manual reset. It is not the stay-running payload.

It has not yet been launched: after the physical inspection the host could
no longer see the phone on USB (neither Android ADB nor an Apple USB
device was present at 01:33). The next session must first reconnect/power
the phone and, if possible, boot it back to Android to preserve the pstore
of the stay-touch run before launching this diagnostic image.
