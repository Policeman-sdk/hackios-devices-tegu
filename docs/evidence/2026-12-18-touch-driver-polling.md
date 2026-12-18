# Synaptics touch driver included in the xnu-12377 boot

Date: 2026-12-18 (Europe/Rome). Following the flash-root boot evidence in
`2026-12-18-flash-root-ios27.2.md`, the next diagnostic enabled the Pixel 9a's
own Synaptics driver which was present in the source tree but omitted from
the generated configuration.

## Build

* Changed only the tegu fragment's `CONFIG_HAKIOS_AKITA_TOUCH` from unset to
  `y` (the same change is now in `configs/tegu.config` on this branch).
* `tools/hakios-config.py merge tegu` selected 23 of 50 drivers, including
  `akita_touch`; `tools/hakios-config.py kernel --tree
  xnu-src/xnu-12377.121.6` reported 19 objects to build again.
* The incremental `./xnu-build.sh -k -j3` with the same xnu-12377.121.6 /
  macOS 26.1 SDK environment compiled `hakios.akita_touch.o`, linked and
  stripped a new Mach-O (18,742,536 bytes, SHA-256
  `04f5226ccf808aff5d78b368d0eb01705cfda58198f0c5b557334a7e1bb0fbb7`).
  The build script again returned nonzero only after the kernel was built,
  from the known kext symbol-set checks.
* The boot payload uses the same persistent iOS root/cryptex/data arguments
  as before plus `touchscreen=2`:
  `cpus=1 ufs=2 ufs_write=1 root_apfs=ufs_darwin
  var_hfs=ufs_darwin_data touchscreen=2
  ignition_force_dylib_root=cryptex launchd_unsecure_cache=1
  return_panic=1 usbmux=1`. The short diagnostic image set
  `loader_return_after=180`; its SHA-256 is
  `6247ac536545fff2a40f2fee97dab9dcd2d1d03b4a472b0c20704a897ab1fe79`.
  The 900-second image uses the identical kernel/userland and has SHA-256
  `7664dbb98984f7a3bea0ec3588a95aeb5ffa42df87d2841ac5405cac7eef05d0`.
* Both were booted RAM-only with `fastboot boot`. The phone returned to
  Android normally after the diagnostic run.

## What the short boot showed

The returned kernel log is the local `pstore-ios272-touch-short.txt`; only
these sanitized excerpts are published. There was no early panic, no
`Process[...] crashed` line in the returned tail, and the log ends with the
explicitly requested
`return_panic: the panic that was asked for`. The persistent UFS accounting
also shows that the same boot mounted/used the data region:

```text
ufs: 3020 writes into darwin, 51429376 bytes, read back the same; 0 refused
[  135.183205]: ufs: so far: 1387 writes into darwin, 28426240 bytes, read back by the loader; 0 did not finish, 0 refused here
[  165.338925]: ufs: so far: 1887 writes into darwin, 35024896 bytes, read back by the loader; 0 did not finish, 0 refused here
[  195.519029]: ufs: so far: 2331 writes into darwin, 40247296 bytes, read back by the loader; 0 did not finish, 0 refused here
```

The new driver initialized the touch hardware and was actively polling it:

```text
[  139.534847]: akita touch: messages in 20000 looks: idle 20001, ok 4, other status 0, identify 1, touch 0, other report 2; no marker 0; the last header a5 00 00 00; interrupt pin DAT 0x1
[  141.688904]: akita touch: timing: the loop's wakes with a finger down (ms): <=1.5 0, <=2.5 0, <=4.5 0, <=9 0, <=17 0, longer 0; a read of the chip: 30 us on average, 208 at most (24575 reads)
[  165.860341]: akita touch: so far 0 reports in 25696 looks (0 bad), 0 finger positions, the last at 0, 0; interrupt line high; between reports with a finger down (ms): <=1 0, <=2 0, <=4 0, <=6 0, <=8 0, <=10 0, <=17 0, longer 0; 0 positions repeated while the chip was silent
[  208.985069]: akita touch: messages in 35000 looks: idle 34999, ok 4, other status 0, identify 1, touch 0, other report 4; no marker 0; the last header a5 00 00 00; interrupt pin DAT 0x1
```

Thus the chip answered identify and report transactions and the driver's
250 Hz poll loop kept running while Darwin booted. **No finger was placed on
the screen during this automated run**, so `touch 0` / `0 finger positions`
is expected: this proves initialization and polling, not a physical tap or
swipe reaching SpringBoard. Physical touch input remains to be exercised
with a person (or a fixture) touching the glass.
