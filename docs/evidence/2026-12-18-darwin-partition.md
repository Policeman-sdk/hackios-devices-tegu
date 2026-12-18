# Persistent `darwin` partition created on the Pixel 9a

Date: 2026-12-18 (Europe/Rome). The maintainer authorised the destructive
steps for this spare Pixel 9a (GTF7P, `tegu`) in advance.

## Reading the existing storage and backing up

The custom HakiOS U-Boot smoke image independently enumerated LUN 0 as a
Micron `MT128GBCAV2U31` with 31,147,008 4 KiB blocks; the read-only UFS link
came up at HS-G4 rate B on two lanes. Its pstore is quoted in
`2026-12-18-first-ram-boot.md`.

For the host-side partition and raw-flash tools, a working Magisk installation
was needed on Android: stock boot was patched for Magisk v31.1 using its x86_64
`magiskboot` as the host packer and ARM64 payload binaries, then Magisk's own
app performed the final direct install to `init_boot_a`. Root was granted to
the ADB shell. Stock `boot_a` was restored before continuing. The exact
`CP3A.261005.005` factory package for `tegu` was downloaded from Google,
verified against Google's published SHA-256
`6166e73ebf50a856e5280bed4b3db26dfddbfe0b1279885b28bde97c0d8498c7`, and
extracted outside the repository as a recovery source. Stock `boot.img` from
that package has SHA-256
`fa9367effa5eb94321406d3a65cccadd6e0338693430cd1621bea3c52ce99087`.

`devices/tegu/tools/backup.py BACKUP --yes` read over root `adb` and verified
**32 partitions plus 8 table copies** (the first and last eight 4 KiB blocks of
LUNs `sda`..`sdd`) with the tool's before/after SHA-256 checks. The backup is
kept at `C:\Users\emanu\tegu-artifacts\backup`, outside git because it contains
device identity/calibration data. The backup includes the current Magisk
`init_boot_a`; stock boot images are also present in the extracted factory
package.

## Carving

On the computer, `devices/tegu/tools/carve.py BACKUP 32` verified the original
formats/CRCs and that the table had 34 entries, with `userdata` (`sda34`) last.
It generated and checked 64-entry primary and backup GPT copies in which only
entries 34 and 35 differ:

* `userdata` (`sda34`): LBA 2449894..22757887, to be recreated.
* `darwin` (`sda35`): LBA 22757888..31147002, type APFS container, new unique
  GUID in the local `darwin.json` (not published).

The three writes from `carve.py` were issued through root `adb` against
`/dev/block/sda`: primary partition-entry array, primary header, and backup
entries. Reading back the first and last eight blocks and hashing them on the
host matched `gpt-head.new` and `gpt-tail.new` exactly (SHA-256
`404bc36f337d9a82b9fa8a195224dc8847b2da61854047c1a1b2add75ef3ccbc` and
`e10d8b6036af7d9cf6a3905ee8d52ddab7a396973ef526465e1bcdca3a7a851f`).

Then `adb reboot bootloader` and `fastboot -w` erased and recreated
`userdata`/`metadata` on the spare phone. Android booted again from its stock
system on slot `_a`; first boot completed in about three minutes. After
granting MagiskSU to Shell again (the wipe removed the policy database), root
confirmed on the running Android:

```text
/dev/block/by-name/userdata -> /dev/block/sda34
/dev/block/by-name/darwin   -> /dev/block/sda35
/dev/block/sda34 = 83181543424 bytes
/dev/block/sda35 = 34361815040 bytes
/data filesystem: 77G size, 3.1G used, 74G available (fresh Android data)
```

Thus the 32 GiB `darwin` partition exists persistently, Android's `userdata`
has been recreated at its new smaller size and booted, and nothing has yet
been written into `darwin` by this step. `fastboot -w` reported only that the
raw partitions were erased (formatting is performed by Android on boot), not
an error that blocked the boot.

No GUID, serial, calibration image or other per-device data from the backup is
included in this document.
