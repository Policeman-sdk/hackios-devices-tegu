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
