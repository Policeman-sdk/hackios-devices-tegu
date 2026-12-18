# First RAM-only boot smoke test — Pixel 9a (`tegu`)

Date: 2026-12-18 (Europe/Rome).

## What was run

Host: Ubuntu 26.04.1 WSL2 on Windows, Rust 1.100.1, clang 21.1.8.

Kernel tree used in this first smoke test:
`Martinvlba/hakios-xnu-kernel` branch `akita-port`, commit
`6cd8689b8c30381a8a1210bbf8fa60cc7cc18e48`, with our fork
`Policeman-sdk/hackios-devices-tegu` branch `tegu`, commit
`a6284f053b79dc271e7bd5c00f2f48de9eb5161a`, as `devices/tegu`.

The build produced:

* `hakios-kernel`: Mach-O 64-bit arm64, 15 MiB,
  SHA-256 `c5b9ce7ee4a5d03b94c60dac777bb60380d33773a04f07beee35d6263a1c6479`.
  It identifies itself as `Darwin Kernel Version 22.5.0` built from
  `xnu-8796.121.2`, `kernel.ver=2.3.4-hakios-darwin22.5-zumapro-g6cd8689b-dirty`.
  This is the older exploratory kernel, **not** the xnu-12377 kernel needed by
  an iOS 27 user space later.
* HakiOS U-Boot for tegu: `u-boot/build-tegu/u-boot.bin`, 508,632 bytes.
* A loader with the tegu zumapro patch and the static raw-syscall `hello`
  program (17 KiB) as RAM root.
* `build/tegu/hakios-tegu.img`, 67,108,864 bytes, SHA-256
  `186271b23f841ef3dd0a38b0a0e6dc83c44aed25a028f66dc1f530797173247a`.

Build-only compatibility edits were required because the latest device
repository is ahead of this older XNU tree: the generated `bsd/hfs/hfs.h`
maps the shareable data allocations to the ordinary data heap, and
`hakios.ufs.c` gets weak no-op `hakios_iomedia_publish` /
`akios_storage_publish` shims. The kernel linked as a valid Mach-O. The
upstream `make kernel` wrapper still calls the overall build failed only
because it does not whitelist the post-link `lldbmacros` dSYM generation
failures; the resulting Mach-O was verified with `file`, copied to
`hakios-kernel`, and used for the boot below.

## Device and command

The phone was in Android, then rebooted to its bootloader with `adb reboot
bootloader`. Windows `fastboot getvar unlocked` returned `unlocked: yes`.

```text
fastboot boot C:\Users\emanu\tegu-artifacts\hakios-tegu-first.img
Sending 'boot.img' (65536 KB)                      OKAY [  1.386s]
Booting                                            OKAY [  0.008s]
Finished. Total time: 1.443s
```

Nothing was flashed. The image is an in-RAM `fastboot boot` of U-Boot, with
the HKUB container carrying this loader and payload. After the run the phone
restarted by itself into Android; `adb` returned the same device and
`sys.boot_completed=1`.

## Evidence from the phone's pstore

Source: `adb exec-out cat /sys/fs/pstore/console-ramoops-0` after Android
came back. The full 58,086-byte dump contains bootloader/SoC identifiers and
is kept local, not committed. The excerpts below are verbatim substrings
from it; line breaks are added only where the serial console interleaves the
repeated UFS notification.

U-Boot started from the ramdisk image, found the HKUB container, loaded the
payload and loader, and handed over at EL2:

```text
===== HakiOS U-Boot on zuma: from here, U-Boot, the loader and the kernel =====
[oosexgang] display: DECON0 trigger unmasked
[oosexgang] watchdog 0x10060000: WTCON 0x1af39, WTDAT 65455, WTCNT 52359: counting, stopped
[oosexgang] watchdog 0x10070000: WTCON 0x18021, WTDAT 32768, WTCNT 32768: counting, stopped
[oosexgang] watchdog 0x10060000: kept as a net, as slow as it counts (WTCON 0x1ff39)
[oosexgang] touch: before: LDO4M 0x3c, LDO25M 0x2c, reset pin CON 0x2200 DAT 0xc
[oosexgang] touch: powered, out of reset: LDO4M 0xbc (AVDD), LDO25M 0xac (DVDD), reset pin DAT 0xc
[oosexgang] panel: google-tg4a.2e008006 (the kernel's panel_name=tg4a (no panel commands yet))
[oosexgang] ufs: link up: 2 of 2 lanes connected, the device's max HS gear 4 (PWM-G1 for now)
[oosexgang] ufs: the device answers (NOP IN after 1 tries)
[oosexgang] ufs: HS-G4 rate B, 2/2 lanes active
[oosexgang] ufs: up from cold (UFSHCI 3.0, list at 00000000efe00000), read only
  Device 0: (0:0) Vendor: MICRON Prod.: MT128GBCAV2U31 Rev: 0111
            Capacity: 121668.0 MB = 118.8 GB (31147008 x 4096)
[oosexgang] hakios: an HKUB container of 0xecbe00 bytes at 0x80100000 (carried by the boot image; U-Boot was loaded at 0x80000000)
[oosexgang] hakios: payload of 15422112 bytes at 0xf0000000
[oosexgang] hakios: loader of 85504 bytes at 0x9fcea0000
== XNULOADER v3 ==
CurrentEL=2 MIDR=410fd801 MMFR0=2100022200101122 CNTFRQ=24576000 image=9fc255000
platform tegu
cmdline: debug=0x8 rd=md0 hakios_kver=2.3.4-hakios-darwin22.5-zumapro-g6cd8689b-dirty -v cpus=1 hakios_arm64e=1
jumping to 8834364a8
```

This is also the first on-device confirmation on our own GTF7P unit of the
display controller unmasking, touch rail/reset power-up, `google-tg4a`
panel identity, and read-only UFS bring-up: Micron `MT128GBCAV2U31`, LUN 0
with 31,147,008 4 KiB blocks, up at HS-G4 rate B on two lanes. It does not
mean the kernel's display or touch drivers are working yet.

The loader's EL2 timer-trap fix from the tegu patch was present, the kernel
ran with one core, mounted the RAM disk `md0`, and started process 1:

```text
[   44.146629]: hakios-kernel: version 2.3.4-hakios-darwin22.5-zumapro-g6cd8689b-dirty
[   44.147443]: bsd_init: calling mountroot_post_hook
[   44.147447]: bsd_init: done
[   44.148332]: bsd_init: bsd_do_post - doneload_init_program: attempting to load /usr/appleinternal/sbin/launchd.development
[   44.149370]: load_init_program: attempting to load /sbin/launchd
[   44.157993]: pid 1 exited -- no exit reason available -- (signal 0, exit 0)
```

The ramdisk's `hello` source (`userland/src/hello.c`) opens `/dev/console`,
prints the greeting and `kernel.ver`, then calls `exit(0)`; XNU turns the
exit of process 1 into the expected `initproc failed to start` panic. The
loader returned its kernel log to U-Boot's retained bootloader buffer and
deliberately let the cluster watchdog reset the phone so that the log
survived:

```text
kernel returned: log at 883b58ac0, 23137 bytes
panic(cpu 0 caller 0xfffffff0077e5b40): initproc failed to start -- no exit reason available -- (signal 0, exit status 0 )
reset: by the watchdog at 10060000, so that the log survives for Android
```

The raw pstore also shows the UFS write guard refusing loader log writes
because no `darwin` partition exists yet (`zuma ufs: no darwin partition with
a data part: no writes` and `write refused ... CDB 2a lun 0`). This confirms
the image did not write the phone's storage.

## What this proves, and what it does not

Proven on this Pixel 9a: the built U-Boot image is accepted by Google's
bootloader; U-Boot reads the HKUB container; the tegu loader identifies
`platform tegu` at EL2, loads XNU and hands over; XNU reaches BSD init on one
core, mounts the RAM root, attempts to execute process 1, and the raw
`hello` program exits cleanly with status 0; the loader returns the kernel
log and resets to Android via the watchdog. The persistent HakiOS `klog`
partition was not writable yet and Android pstore was the readback channel.

Not proven here: a full iOS/Darwin user space, launchd/SpringBoard, display
pipeline drawing from XNU, storage mount from U-Boot, touch, GPU, Wi-Fi or
audio. This smoke image contains no Apple user space at all.
