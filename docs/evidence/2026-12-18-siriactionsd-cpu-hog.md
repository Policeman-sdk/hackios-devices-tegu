# Removing siriactionsd's CPU hog without crashing SpringBoard

Date: 2026-12-18 (Europe/Rome). This continues
`2026-12-18-springboard-ustacks.md`.

## What the CPU samples showed

The 25-minute touch-enabled diagnostic image
`hakios-tegu-ios272-top-long.img` (SHA-256
`bc068fa6cff4b3542faf41e02201e567479cf3bca4ddda64b7479f92f7900599`)
sampled the kernel's existing `ustacks=top` accounting every four minutes
from 300 s. Its local raw pstore is `pstore-ios272-top-long.txt`. The
returned tail contains no early panic or crashed-process line; the loader
reported 19,061 verified writes / 341,925,888 bytes and 0 refused. At uptime
1304.85 s the sample was:

```text
top: in the last 240001 ms the processor was busy 65% of the time
top:   41.5%  BackgroundShortc[383]
top:    5.9%  kernel_task[0]
top:    4.7%  launchd[1]
top:    2.3%  com.apple.migrat[459]
top:    1.1%  momentsd[458]
top:    0.8%  logd[86]
top:    0.6%  containermanager[60]
top:    0.5%  assetsd[183]
top:    0.4%  tccd[27]
top:    0.4%  dasd[66]
top:    0.4%  backboardd[53]
top:    0.3%  splashboardd[467]
```

`BackgroundShortcutRunner` was using nearly two thirds of all processor time
by itself. The repository's existing notes identify it as the worker of
`siriactionsd`, which earlier had to stay in because dropping it led to a
SpringBoard abort.

## Why it could not yet be left out

In `userland/src/inject_sb.c`, `telephony_refresh()` has a diagnostic print
after refreshing the status-bar items. It did:

```c
Class airplane_class = objc_getClass("SBAirplaneModeController");
id airplane = airplane_class ? ((id (*)(id, SEL))objc_msgSend)((id)airplane_class, sel_registerName("sharedInstance")) : nil;
```

The class exists on iOS 27.2, but it no longer implements the class method
`sharedInstance`. The call was only for printing the airplane-mode value,
yet it aborted SpringBoard when this refresh path ran. The local rebuild
guards both calls:

```c
SEL airplane_shared = sel_registerName("sharedInstance");
id airplane = airplane_class && class_getInstanceMethod(object_getClass(airplane_class), airplane_shared)
    ? ((id (*)(id, SEL))objc_msgSend)((id)airplane_class, airplane_shared) : nil;
```

and likewise calls `isInAirplaneMode` only if that instance method exists.
No status-bar logic changed; when the class lacks either method the
diagnostic simply prints `-1`.

## Rebuild and initial verification

The same Linux/Theos toolchain rebuilt the userland libraries, `root.apfs`
and `flashboot.apfs` with `NO_SYSTEM=1 CRYPTEXES=flash FLASHBOOT=1 REST=1`
and `STOCK_DENY` now also containing `com.apple.siriactionsd`. The build
reported:

```text
build.sh: left out of Darwin's jobs: ... com.apple.siriactionsd ...
build.sh: 46 programs and libraries ad-hoc signed
```

The new resident volumes are:

| volume | size | SHA-256 |
|---|---:|---|
| `root.apfs` | 36,413,440 bytes | `36855fbe40a9f2965670b19d9d8f9e3589031866601a6e38f9f20823dbc96f07` |
| `flashboot.apfs` | 4,194,304 bytes | `0a1f49dfc79305db0722ad50c81b7c1858b5df0d106ca8dc2594245a5edcf2a6` |

The diagnostic payload `hakios-tegu-ios272-nosiri-top.img` (SHA-256
`aefd18639a32493222ece1f825d0c6ac116781c533208b05fe108b6a10f5b6d9`)
used those volumes, the touch-enabled kernel and the same flash-root/data
arguments, with `ustacks=top` every minute and `loader_return_after=480`.
Its local pstore is `pstore-ios272-nosiri-top.txt`.

In the returned tail there is no `SpringBoard` crash and no
`SBAirplaneModeController` / `unrecognized selector` error. `SpringBoard` is
still present in the UFS per-process read accounting (181 MB / 2343 reads),
and `siriactionsd` / `BackgroundShortcutRunner` no longer appear in the CPU
samples. The processor stayed busy, now spread across services:

```text
[  284.093815] busy 97%: launchd 15.0%, kernel_task 7.6%, callservicesd 2.9%, assistantd 2.5%, biomed 2.4%, ...
[  344.200232] busy 94%: kernel_task 7.5%, launchd 5.5%, biomed 3.8%, analyticsd 2.9%, ScreenTimeSettings 2.6%, ...
[  404.201957] busy 81%: kernel_task 7.7%, locationd 7.3%, launchd 5.1%, sirittsd 4.5%, mobileassetd 4.1%, ...
[  464.203807] busy 91%: launchd 61.8%, nehelper 4.9%, kernel_task 3.9%, dasd 2.6%, UserEventAgent 1.7%, ...
```

The UFS volume remained healthy (`9035 writes ... 169701376 bytes, read back
the same; 0 refused`). The returned tail still contains one
`MessagesBlastDoorService` crash (`Too many corpses being created`) and the
framebuffer remained at about two frames per five seconds. Thus the CPU hog
is removed without the prior immediate SpringBoard abort, but this short run
did not yet show the Home Screen. A longer run with this userland is being
recorded separately.

## The longer run: more UI activity, but SpringBoard then crash-loops

The 25-minute image `hakios-tegu-ios272-nosiri-long.img` (SHA-256
`5d9622089781f74e62529d4c29b65cbf054e347a79edb9d101f787e94c6e2e10`)
booted at 19:51:29 local time with this rebuilt userland and returned to
Android at 20:18:44. Its local raw pstore is
`pstore-ios272-nosiri-long.txt`; the sanitized facts are below.

* No early panic, no `SBAirplaneModeController` / `unrecognized selector`
  error, and no `siriactionsd` / `BackgroundShortcutRunner` in the CPU
  samples. The loader verified `29117 writes into darwin, 667627520 bytes,
  read back the same; 0 refused`.
* The visual activity was much greater than in the with-siriactionsd runs.
  The framebuffer had bursts of **30 frames in 5.801 s**, **33 frames in
  6.521 s**, **20 frames in 5.704 s**, and **44 frames in 6.450 s** (up to
  about 6 frames/s), interspersed with low-activity periods. New 1080x2340
  IOSurfaces continued to be made through uptime ~1533 s.
* The surviving `ustacks=top` sample at 1244.95 s covered five minutes and
  reported 62% busy, no single hog:

```text
launchd[1] 7.4%, kernel_task[0] 6.7%, dasd[65] 5.6%, SpringBoard[507] 3.6%,
linkd[129] 3.2%, audiomxd[99] 2.9%, backboardd[52] 2.9%,
PerfPowerService[72] 2.0%, runningboardd[12] 1.5%, assetsd[178] 1.2%,
PosterBoard[475] 1.2%, iconservicesagent[502] 1.0%
```

  `PosterBoard` and `iconservicesagent` activity is evidence that the
  lock/home UI's poster and icon services were doing work, not proof of what
  the panel showed.
* Nevertheless SpringBoard did not stay up. The returned tail shows it
  restarted at PIDs 507, 512, 522, 535, 552 and 567, with `Corpse allowed
  1 of 5` ... `5 of 5`, then `Process[552] crashed: SpringBoard. Too many
  corpses being created.` at 1494.5 s and again for PID 567 at 1542.7 s.
  No SpringBoard `.ips` crash report was present in the HFSX volume at
  extraction time; the crash-reporter output only contained other daemons
  (`MessagesBlastDoorService`, `fileindexerd`, `spotlightknowledged` and
  `datamigrator` stackshots). The abort text is therefore not yet known.
* Touch still had zero physical contacts (`0 reports in 303422 looks`,
  `0 finger positions`), so this is not evidence against the touch driver.

Consequently excluding `siriactionsd` releases the CPU and visibly lets
SpringBoard render much more, but is **not a stable configuration yet**.
The next experiment should keep `siriactionsd` present while excluding
only its heavy Siri siblings, or identify the new SpringBoard abort from
its unified logs, rather than treating this run as a finished UI.

## Siri-slim follow-up: keeping siriactionsd but dropping its neighbours

A third userland was built with the unchanged guarded `inject_sb.c`, but
with `com.apple.siriactionsd` restored and these six sibling jobs denied:
`com.apple.sirittsd`, `com.apple.siriknowledged`,
`com.apple.SiriTTSTrainingAgent`, `com.apple.siriinferenced`,
`com.apple.siri.sirireaderd`, `com.apple.siriappintentsd`.
The build left out those jobs and made 651 LaunchDaemons (was 656 with
only siriactionsd out). Its new `root.apfs` hash is
`1aebdb091e6262446006ea2a6f7029639628aaa8a67c2c7188b2610f803143b3`;
`flashboot.apfs` stayed
`0a1f49dfc79305db0722ad50c81b7c1858b5df0d106ca8dc2594245a5edcf2a6`.

The diagnostic image `hakios-tegu-ios272-siri-slim-top.img` (SHA-256
`31b17e961730d12f8ef2e3977ea4d17b60ab98fe091502b6e6a3ad278d53b094`)
used `ustacks=top` every minute and `loader_return_after=480`. It started
at 20:25:13 and the phone was back in Android at 20:35:22. Local raw pstore:
`pstore-ios272-siri-slim-top.txt`.

This was not stable either. The CPU samples now showed real foreground UI
work instead of the former single Siri spinner:

```text
344.68 s, busy 91%: SpringBoard[232] 26.8%, kernel_task 13.5%, backboardd[53] 12.4%, iconservicesagent[206] 3.6%, runningboardd 2.4%, InputUI[233] 1.8%, ...
404.68 s, busy 97%: SpringBoard[245] 25.9%, kernel_task 9.9%, iconservicesagent 9.4%, backboardd 8.3%, launchd 5.7%, ..., PosterBoard[193] 1.8%
464.68 s, busy 70%: iconservicesagent 9.9%, kernel_task 9.9%, backboardd 7.3%, launchd 5.2%, SpringBoard[272] 4.0%, ...
```

No `BackgroundShortcutRunner` appeared in these top entries, and no
`unrecognized selector` was logged. However SpringBoard kept dying and
restarting (PIDs 11, 223, 229, 232, 245, 262 are visible; `Corpse allowed
4 of 5` / `5 of 5`), then at 451.3 s `Process[262] crashed: SpringBoard.
Too many corpses being created.` These are short-lived ~40-60 s restarts,
not the stable original configuration. Therefore one or more of the six
removed Siri siblings is needed for SpringBoard stability; the CPU cost
cannot be removed by simply dropping all of them. The original stable
deny list remains the baseline for further work, with the guarded
`SBAirplaneModeController` call retained as a harmless diagnostic fix.

After these experiments the WSL userland was rebuilt once more with the
original seven-entry `STOCK_DENY` (657 LaunchDaemons, 736 jobs) and the
guarded diagnostic still in place. Its `root.apfs` SHA-256 is
`b560f34bf9b8351373e4c2012c838c06cccc524877d7c7249cdbb73b5acd1c35`;
`flashboot.apfs` is still
`0a1f49dfc79305db0722ad50c81b7c1858b5df0d106ca8dc2594245a5edcf2a6`.
The prepared replacement RAM-only image
`hakios-tegu-ios272-stable-guard.img` has SHA-256
`62be259535d8c89306736f0a52d664acf0f7499b8890d9496fd035a028c4951b`.
This exact rebuilt image has not yet had a separate boot run; it restores
the configuration whose earlier boots are recorded above. The phone is in
Android, `sys.boot_completed=1`.

## Where the expensive helper comes from

Inspecting the extracted IPSW rootfs locates the spinner as
`System/Library/PrivateFrameworks/WorkflowKit.framework/XPCServices/BackgroundShortcutRunner.xpc/BackgroundShortcutRunner`.
It is an on-demand XPC service in the WorkflowKit framework, not a root
LaunchDaemon with its own top-level job file. `STOCK_DENY` removes the
top-level `com.apple.siriactionsd` job, which is why the two experiments
above could remove or keep the parent but could not disable only this
child. A more precise future fix would need to suppress that XPC service
without losing the parent's services, or stop whatever request keeps the
runner busy. The current stable build therefore leaves the full Siri set
in place and keeps the display/input work as an open usability issue.
