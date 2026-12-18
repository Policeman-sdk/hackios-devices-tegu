# iOS 27.2 from the Pixel 9a's flash: root, both cryptexes and a persistent data volume

Date: 2026-12-18 (Europe/Rome). This continues
`2026-12-18-first-ram-boot.md` (the tiny RAM-only `hello`) and
`2026-12-18-darwin-partition.md` (the verified partition carve).

## Images and their provenance

* `devices/tegu/fetch-ipsw.sh` downloaded
  `iPhone12,1_27.2_24B119_Restore.ipsw` (10,977,446,442 bytes) and verified
  its SHA-256. `sysimage/unpack.sh` then identified build `24B119`, iPhone 11
  `n104ap`, architecture `arm64e`: 161,305 rootfs files, 103 MB OS cryptex,
  22 MB App cryptex and 5.8 GiB of dyld shared cache.
* `xnuloader/mkidentity.sh` generated the real iPhone 11 identity from that
  IPSW's `DeviceTree.n104ap.im4p`; `mk-first-boot.sh` refuses the placeholder.
* The kernel is the tree's `xnu-12377.121.6` (not the older 8796 RAM-test
  kernel), built for `tegu` with the macOS 26.1 SDK headers. The selected
  Mach-O is 18,723,944 bytes, SHA-256
  `c090b5df0aa1da24141514bbe3fc3c5e0c93607ca3b7e74c8ccd0e8622019e67`;
  its embedded version is
  `Darwin Kernel Version 12377.121.6 ... xnu-12377.121.6-dirty`.
* The userland was recompiled from source with Theos's Linux ld64 and clang,
  using the documented `LOCKDOWND=1 BLUETOOTH=1 STATIC_ARCH=arm64 NO_SYSTEM=1
  CRYPTEXES=flash FLASHBOOT=1 REST=1` recipe and the documented daemon deny
  list. The build produced a 4 MiB `flashboot.apfs` (the resident boot
  volume) and 34.7 MB `root.apfs` (RAM helper volume). During this host build
  only, `tools/apfs/mkapfs.py` was limited to two compression workers; the
  six-worker default exhausted this WSL VM's memory. That build-only
  workaround is not a change to the port's sources.
* Vendor firmware needed by the userland (`fw-gpu`, `fw-haptic`, `fw-audio`,
  `fw-aoc`, `fw-wifi`, `fw-touch`) was read with root from this phone's
  `/vendor/firmware` and kept only in the local build tree. No Apple binary,
  vendor firmware, backup or raw pstore log is committed here.

## What was written into `darwin`

`rootfs.dmg` is the decrypted raw APFS root filesystem (9,265,217,536 bytes,
2,262,016 blocks of 4 KiB). `tools/sparse-split.py` cut it into 12 sparse
images, each below 768 MiB of raw data. All 12 `fastboot flash darwin`
transfers succeeded. Reading back those 2,262,016 blocks as root over ADB gave
SHA-256
`60dbb74c46a598e60707e6e5048ee29d3473e88bb5d2862899fa9818d0997717`,
the same hash printed for the source image by `sparse-split.py`.

The two Apple cryptexes were appended immediately after that filesystem:

| image | darwin start block | blocks | bytes | SHA-256 read back from the phone |
|---|---:|---:|---:|---|
| OS cryptex (`cryptex-os.dmg`) | 2262016 | 1508352 | 6178209792 | `fa3596065f16e955a96b2671718ced0992e4957e6d1ec28fc87465bf573ec42f` |
| App cryptex (`cryptex-app.dmg`) | 3770368 | 4096 | 16777216 | `8a70ca8f34f8604f436dd3ec23d27aea21a9dc5b28f114acc7ada0ee76df010c` |

Those are the host SHA-256 values of the source images too. The three
images together end at darwin block 3,774,464, below the kernel/loader write
floor at block 4,194,304 (16 GiB). Raw pstore, calibration data and the
per-device GPT GUID remain local and unpublished.

`tools/mkdatavol.py` made the empty, journaled, case-sensitive HFSX data
volume with `mkfs.hfsplus` (`DARWIN_BLOCKS=8389115`, the actual 34,361,815,040
byte `darwin`; default `DATA_FIRST=4194304`). Its 53,492-byte sparse image
uses DONT_CARE below the 16 GiB floor, so its flash did not change the root or
either cryptex. The `fastboot flash darwin` reported success.

## Boots and what they showed

The images are booted RAM-only with `fastboot boot`; Android's flashed
`boot_a`/`init_boot_a` were not replaced by HakiOS. The host preparation
included a verified 32-partition backup and stock factory boot images.

1. The first FLASH_ROOT payload did not include an explicit
   `root_apfs=ufs_darwin`. It stopped in the already-known intermittent early
   `ulock_initialize` panic (a corrupted `thread_max`, leading to
   `kmem_alloc(...8589934592...) failed with 6`).
2. A retry of the same payload passed that early initialization, but without
   `root_apfs=` the init program correctly stayed on the resident boot
   volume and failed to find `/sbin/launchd.darwin` there. A data volume
   argument alone is not sufficient.
3. With `cpus=1 ufs=2 ufs_write=1 root_apfs=ufs_darwin
   var_hfs=ufs_darwin_data` the kernel mounted Apple's root and both
   cryptexes from `darwin`, and started `launchd`, `SpringBoard`,
   `backboardd`, `lsd`, `installd` and other Darwin processes. The display
   turned on and three 1080x2340 BGRA surfaces were created. That run had no
   HFSX volume yet at the data region: UFS reported zero writes and
   `installd` repeatedly crashed, so it was not a usable installed system.
4. After initializing the HFSX volume as above, the same payload (SHA-256
   `60bafe2d703a44b7b9cf1dbd6023dcfe0135e8149000726d50a397edb944c8dd`)
   ran with the following sanitized lines in the returned kernel log:

```text
[   86.200623]: hfs: mounted Data on device ufs_darwin_data
[  105.494642]: ufs: so far: 17029 writes into darwin, 2577076224 bytes, read back by the loader; 0 did not finish, 0 refused here
[  109.918996]: MiniIOMobileFramebuffer: backboardd[53]: the display on (RequestPowerChange 1)
[  123.662382]: MiniIOSurface: backboardd[53] created surface 1: 1080x2340 'BGRA', 4352 bytes per row, 0 planes, 10190848 bytes
[  123.726088]: MiniIOSurface: backboardd[53] created surface 3: 1080x2340 'BGRA', 4352 bytes per row, 0 planes, 10190848 bytes
[  125.464800]: MiniIOSurface: backboardd[53] created surface 4: 1080x2340 'BGRA', 4352 bytes per row, 0 planes, 10190848 bytes
[  165.780278]: ufs: so far: read for (MB/reads): init 756 MB/12977 kernel_task 1 MB/2 usermanagerd 63 MB/1120 hello_dyn 5 MB/92 launchd 35 MB/1992 xpcproxy 7 MB/367 SpringBoard 185 MB/2360 ...
[  195.980634]: ufs: so far: 18724 writes into darwin, 2613071872 bytes, read back by the loader; 0 did not finish, 0 refused here
```

   This fourth run reached the planned `return_panic` at about 220 s. Its
   280 KB returned kernel tail contains no `Process[...] crashed` line
   (the previous run without HFSX had repeated `installd` crashes), no early
   panic, and shows the persistent UFS data volume being mounted and written.
   Readback is performed by the loader for every write; the counter above
   includes only writes after the volume was mounted. The U-Boot line before
   handoff reports the final total and adds
   `19769 writes into darwin, 2650787840 bytes, read back the same; 0 refused`.

The fourth boot is evidence that iOS 27.2's real userland boots from the
Pixel 9a's UFS with its root/cryptexes and writable `/private/var`, and that
SpringBoard and backboardd start with the display enabled. The short
diagnostic run deliberately reset the phone via `return_panic`; a longer
session to let first-boot migration finish and verify the visible Home
Screen is still to be recorded. No claim of a finished Home Screen is made
here.

## Longer sessions (still inspecting the first-boot user interface)

Subsequent runs used the same persistent volumes and a payload with
`loader_return_after=900` (same arguments, SHA-256
`16c7174abbabc4d678e43c55af2e2e3b2761f5fa4b1da8e211d8ef6643c8bcbc`).
They ran for about 15 minutes and returned to Android after the requested
diagnostic reset; the raw pstore is again local only.

* **First 15-minute run.** The loader reports 1,441,823 returned log bytes
  and a total of `37089 writes into darwin, 1117622272 bytes, read back the
  same; 0 refused`. It was not crash-free: the returned tail records nine
  `Process[...] crashed` lines, for `airplayd` and
  `MessagesBlastDoorService`, each saying `Too many corpses being created`.
  SpringBoard remains in the UFS per-process read counters. The display
  frame counter is tiny throughout (typically 2–4 frames in about 5 s, 0 a
  second); there is no visible-screen capture from this run.
* **Second 15-minute run.** This boot reused the data written by the prior
  runs. Its returned kernel-log tail has **no** `Process[...] crashed`, no
  early panic (only the requested `return_panic` at the end), and the UFS
  accounting reports `15013 writes into darwin, 383504384 bytes, read back
  the same; 0 refused` (the last timed sample inside the kernel is 14,898
  writes / 381,878,272 bytes at 923.7 s). `SpringBoard` is present in the
  process read accounting. After a long period at 2–4 frames per 5 s, the
  framebuffer reports a burst at 910.9 s:

```text
MiniIOMobileFramebuffer: 22 frames in 5670 ms (3 a second), ... 2 swaps came a refresh late themselves
MiniIOMobileFramebuffer: 9 frames in 5112 ms (1 a second), ... 2 swaps came a refresh late themselves
```

  That is evidence that userland activity resumed, not a screenshot or
  proof of which screen was visible. The second long run still ended at the
  scheduled return; no `SpringBoard` crash appears in its returned tail.
* **Third attempt and third completed long run.** The next launch hit the
  same intermittent early panic again (`ulock_initialize` read a corrupted
  `thread_max`, here 1287893504, and a 16 GiB `kmem_alloc` failed); it wrote
  nothing. Retrying the identical image produced another complete
  15-minute run: its returned tail again has no crashed process and no
  early panic, with `13320 writes into darwin, 306089984 bytes, read back
  by the loader; 0 did not finish, 0 refused here` at 924.7 s and the
  requested `return_panic` at the end. SpringBoard stays in the process
  read accounting, but this run did not repeat the frame burst: it mostly
  stayed at 3 frames in about 5 s. First-boot progress is therefore not
  monotonic between runs, and the intermittent early corruption remains a
  separate reliability issue.

The first-boot migration is therefore progressing across persistent runs,
but at the time of writing no Home Screen, Setup Assistant or usable touch
interface has been observed or captured. The phone is back in Android on its
Android slot normally (Magisk remains in `init_boot_a`; `boot_a` is stock);
starting iOS
is a RAM-only `fastboot boot hakios-tegu-ios272-v3-long.img` (or the shorter
v2 image), while the installed root/cryptex/data remain on `darwin`.
