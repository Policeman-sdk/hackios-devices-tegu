# HakiOS on Google Pixel 9a (`tegu`) — working bring-up archive

This repository is the Pixel 9a port of HakiOS: XNU with the tegu drivers, the HakiOS U-Boot/loader
glue, iOS 27.2 (24B119, iPhone12,1 `n104ap`, arm64e) user space, and host-side tools. It is forked
from `3kierz/hackios-devices-tegu` and follows the zuma Pixel 8/8a work. This README records the
state frozen on **2026-12-25**; it does not claim support beyond the logs indexed below.

## Status

The port now boots the iOS user space, renders the Metal-backed UI, brings up the BCM4383 Wi-Fi and
the BCM4383A3 Bluetooth/firmware stack (in the tested full-stack boot), and drives the raw brightness
input of the `google-tg4a` panel through standalone MIPI DCS `0x51` commands. Three user-space gaps
remain: the iOS Wi-Fi toggle daemon, Safari's WebContent service, and OLED nits-to-DBV calibration.

All boot evidence is from RAM-only `fastboot boot` experiments. Nothing in this archive flashes a
phone, carries firmware, or contains credentials. Build artifacts, device logs, vendor blobs and
personal paths are intentionally excluded.

## What works

| Area | Verified result |
|---|---|
| Boot / UI | iOS user space boots with `metal=1`, `fbwidth=1080 fbheight=2424`, Metal bundle loaded in `backboardd`, swap-2 frames, wallpaper pipeline. Measured peaks across runs: 15–26 fps. |
| SLC / DVFS | SLC PBHA=5 applied to GPU partition; tegu8 thermal policy with anti-rollback. tegu12-bltest: `tmu_peak_all=70 C`, `cap_hits=10`, `hot_hits=0`, `ROLLBACK=0`. |
| Battery | MAX77779 telemetry is read-only and logged as `tegu_batt:` lines. No charging policy is claimed. |
| Wi-Fi | BCM4383 on PCIe Gen2 x1 using `pcie=5 pcie_skip_phy2=1 wifi=8`; 4 `_4383_a3` firmware pieces plus calibrated data are needed. WPA2 join and `en0` IP traffic were observed; GOLDEN-PHASE4C received about 145.5 MB with 258 TX drops / 0 RX drops. |
| Bluetooth | BCM4383A3 firmware download, HCI reset/chip-id/baud, `bthost` bridge, `bluetoothd` control connection and eight `node0` opens. GOLDEN-PHASE4C: 432 UART interrupts, 3358 bytes, 0 lost, 400 out / 398 in bridge frames. |
| Brightness | Kernel tegu12 registers a brightness-only display ops object without `display_flip`. A dedicated kernel worker maps DSIM0 and sends DCS `0x51` high-byte-first. bl_test sent 400 → 1100 → 2600 → 1100 at 3.088 s spacing, all accepted; 78 live slider updates followed, all accepted. SLC PBHA=5 and 20 fps were preserved. |

### Verified brightness evidence (tegu12)

Kernel `hakios-kernel-tegu12` SHA-256:
`4efc5c601edad82baec05cc2615ceb0019a5eee7942e5ba925d789e93298bb90`.

`akita_display_init()` parses `display_bl_test` and `display_bl` at startup. With the defaults both are
zero and no worker or display ops are installed. With `display_bl_test=1 display_bl=1` (and
`display_flip=0`), it maps DSIM0 at `0x19440000` and starts the dedicated `bl_worker`; MiniIO's normal
fallback buffers and presentation remain intact. The optional `.power` callback is left NULL.

- DSIM0 as found: `FIFOCTRL=0x9507 CMD_CONFIG=0 panel_on=1`.
- bl_test: `400` at 65.135377 s, `1100` at 69.160207 s, `2600` at 73.175054 s, `1100` at 77.190567 s;
  all `rc=1`, final FIFOCTRL `0x5507`, CMD_CONFIG read `0`.
- bl_live: 78 sends, dbv 1..2857, all `rc=1`, including a restore to the iOS level 284 after the ramp.
- The user-space bridge also works: `hakios-nits` was written by the injected backboardd library and
  MiniIO forwarded both `brightness-nits` and `IOMFBBrightnessLevel` to `display_brightness`.
- The exact same nits-to-DBV curve of the old BIGSURF path is still used. It is not yet calibrated
  for `google-tg4a`; raw DBVs above 1100 were accepted by the panel controller but were not measured
  photometrically.

Read-only DSIM check: `dsim_dcs` depends only on the mapped DSIM0 pointer and checks the FIFO before
and after writing the header/payload. It has no unbounded wait loop. The tegu12 patch also guards
`MiniIOMobileFramebuffer`'s `ops->buffers` call so a brightness-only ops table is NULL-safe.

## Tested boot-argument sets and caveats

### Full Wi-Fi + Bluetooth (tegu10, GOLDEN-PHASE4C)

Use `pcie=5 pcie_skip_phy2=1 wifi=8 bt=2` with the tegu10 kernel. The common base used in that boot was:

```
cpus=8 ufs=2 ufs_write=1 root_apfs=ufs_darwin var_hfs=ufs_darwin_data
touchscreen=2 buttons=1 bls_hold=1 mali_keep=1 ignition_force_dylib_root=cryptex
launchd_unsecure_cache=1 usbmux=1 loader_return_after=150 hakios_arm64e=1
kmali=8 kmali_delay=0 metal=1 mali-panvk-debug=noafbc fbwidth=1080 fbheight=2424
zbatt=1 tegu_probe=1 tegu_dvfs=1 tegu_max_lvl=3 gpu_slc=1 pcie=5
pcie_skip_phy2=1 wifi=8 bt=2
```

This boot did not include the brightness worker. GOLDEN-PHASE4C is its manifest.

### Standalone brightness (tegu12, GOLDEN-PHASE4D)

```
cpus=8 ufs=2 ufs_write=1 root_apfs=ufs_darwin var_hfs=ufs_darwin_data
touchscreen=2 buttons=1 bls_hold=1 mali_keep=1 ignition_force_dylib_root=cryptex
launchd_unsecure_cache=1 usbmux=1 loader_return_after=150 hakios_arm64e=1
kmali=8 kmali_delay=0 metal=1 mali-panvk-debug=noafbc fbwidth=1080 fbheight=2424
zbatt=1 tegu_probe=1 tegu_dvfs=1 tegu_max_lvl=3 gpu_slc=1
display_bl_test=1 display_bl=1 fb_physnits=1
```

This boot deliberately had no `wifi=` / `bt=` / `pcie=` options. The combination
`wifi=8 bt=2 display_bl=1 fb_physnits=1` **has not been tested in one boot yet**.

Do not add `wifi_txmax=16`: it sharply increased Wi-Fi TX drops in testing. Do not use
`display_flip=1` as a normal path: it replaces MiniIO presentation with the experimental
DECON/DPP triple-buffer flipper, bypasses the standalone init point and is unnecessary for brightness.
Use `display_bl=1` with tegu12 and keep `display_flip=0`. `display_bl_test=1` is a one-shot hardware
ramp (400→1100→2600→1100, returning to the iOS level); omit it for normal use.

## Known limitations

- **Wi-Fi toggle:** `wifid` fails launchd hardware gating with error 138 and `corewifi-xpc` lookups
  fail because the service is absent in the stripped user space. `en0` DNS/IP/HTTPS traffic works;
  this is a user-space service/entitlement problem, not the BCM4383 driver.
- **Safari:** no WebKit/WebContent bundle is installed (`WebContent=0`); Safari shows a white page.
  The system network stack and mDNSResponder still carry traffic.
- **Brightness calibration:** DCS `0x51` works and the iOS bridge delivers nits, but the default
  BIGSURF mapping (2–1000 nits → 1–3574, 1000–1400 → 3575–3827) is not the `google-tg4a` curve.
  A `PANEL_TG4A` curve should be derived from Android's `panel-gs-tg4a` before enabling normal use.
- **Bluetooth daemon logs:** `cb_watch` diagnostics from backboardd stderr are not captured in the
  serial port-1 stream. The bridge itself is proven by `hakios-nits` lines in the kernel log.
- `display_flip=1` was only a diagnostic experiment and should be avoided.

## Build

The kernel tree is based on `Martinvlba/hakios-xnu-kernel`, branch `akita-port`, with the AArch64
compat include/IIG SDK and Theos toolchain. The frozen local source baseline was commit `dd0b579`.
The archive patch series preserves all incremental experiments (tegu1 through tegu12). New work
should start with the last patch that matches its kernel tree rather than applying overlapping
experimental patches blindly.

Set `HAKIOS_ROOT` to the directory containing `xnu-gpu1a`, `hakios-xnu-kernel` and `THEOS`; then:

```sh
export HAKIOS_ROOT=/path/to/tegu-build
export THEOS=/path/to/theos
scripts/build-kernel.sh
```

The script calls `xnu-build.sh -j7 build` with the RC_DARWIN_KERNEL_VERSION and compat include paths
expected by this port. The resulting built kernel is normally copied to a local versioned file such
as `hakios-kernel-tegu12`; no built kernel is included here.

Packaging uses `hakios-xnu-kernel/devices/tegu/mk-first-boot.sh` with a temporary APFS root containing
the GOLDEN user-space artifacts. Then boot RAM-only through fastboot. Those host packaging/runtime
images are not archived in this repository.

## Archive contents and security

- `patches/` contains all fourteen `tegu*.patch` files, the full tracked working-tree diff against
  `dd0b579`, and five standalone source files that were untracked in the build tree.
- `manifests/` contains the ten GOLDEN manifests (PHASE1 through PHASE4D). **The archived copies are
  sanitized:** absolute personal roots are replaced by placeholders, and hashes of binary artifacts
  keep only a logical basename. The SHA-256 values are the original hashes, not hashes of the
  redacted manifest files. The original manifest hashes are listed below.
- No credentials, network secrets, device serials, private IP addresses, firmware, built kernels,
  libraries, boot images, root volume images or live logs are committed. `.gitignore` excludes them.
- No diagnostic command in these documents is required for normal boot.

## Patch index (SHA-256)

| File | Purpose | SHA-256 |
|---|---|---|
| `tegu1-batt-probe.patch` | MAX77779 battery probe | `9dfb3a9527ed0fd77d246e2e73c602bb3a1afa36b10e6d5e0f571f73ccb6aab3` |
| `tegu10-bt-gpp24.patch` | BT GPP24 output fix and UART diagnostics | `24a8a20337a6bccd22e844e508c16982567fc8074eb137860d1eb042e94dd50d` |
| `tegu11-bl-test.patch` | Historical brightness harness behind display_flip | `68d17cede30ab3c58d9ce74b932ca533a65dfbbb9b51f9c645b0ca0486857a77` |
| `tegu12-bl-standalone.patch` | Working standalone DSIM0 brightness path | `b5b617b3717a4a6e022027bdea90e9a6be100841359298888eef94522607f0e3` |
| `tegu2-battfix-boost.patch` | Battery telemetry fixes and boost | `4e6c87c8b3f3261e1fa3b754a87194664af4d36b8e093490a86f3b03511cb887` |
| `tegu3-dvfs-vbus.patch` | DVFS and VBUS work | `fea27d0223ee576d258a5bef21b7031c67ebe4f43550e6e0d1f8463f0c870e37` |
| `tegu3b-dvfs-fix.patch` | DVFS fail-safe fix | `a502349bccc345b9be7b34d409855e86f87cff7746497126f4aa6ed752df1b91` |
| `tegu4-slc-dvfs4.patch` | SLC and DVFS integration | `d2b5c249d05580696ddee9cb64380402e8d7c39d62d480f4dce7ea194d239f44` |
| `tegu5-slc-bt.patch` | SLC/BT bring-up support | `2054cb72dd5e325d38d588eb1c67536feba999bdd5fab56daa80b40dcd641e35` |
| `tegu6-pcie-4383.patch` | BCM4383 PCIe support | `65f7149525ce694b4839eff1ab45428b63309429fb3f354cf636b14130f58e0c` |
| `tegu6b-skip-phy2.patch` | PCIe PHY2 skip for tegu | `c9516a8c090688881b295a9d60f6c4fd07e1917ec366422f6c2d9f70bfb9a176` |
| `tegu7-bcm4383-gate.patch` | BCM4383 Wi-Fi gate | `75652c5d2483f0cdac216e91b6b46284ac206ea912aa04120b1d247076698723` |
| `tegu8-thermal-btprobe.patch` | Thermal anti-rollback and BT probe | `6974b511658e90beb2eb440f793d7d440991747fb8be77496d8ec1cbde480b34` |
| `tegu9-bt-gpa5.patch` | BT GPA5 mapping | `360458dc581691feb8e9f814998bc98fbb62c6a1f6dde23aace8c3f26cfcfd94` |

### Full diff and standalone sources

| File | Bytes | SHA-256 |
|---|---:|---|
| `patches/xnu-gpu1a-full-dirty.diff` | 155252 | `910f09a952ac8a88c915e02b01880629fbbee3daf23e66f6fa6dfd8af93158a4` |
| `patches/standalone/BoardGPU.cpp` | 88025 | `7d003949e1dad9c2304aea45453dab896f5d78e6649f17ae66e7d055dda2be27` |
| `patches/standalone/MiniIOReport.cpp` | 18134 | `418b1ec787c75f78f0da8642419fb722f77ed6aa14470a05f98db65b77ec26e6` |
| `patches/standalone/ZumaMali.cpp` | 206617 | `f5dc6f5afb12df9a44ab07552350cd160dece05aead9b832e36e837009dae3ab` |
| `patches/standalone/hakios.tegu_battery.c` | 22670 | `82dff8d3afc260b4e4a71f39d294242cb83a7840ed94f2a8c07d75f24346cb3d` |
| `patches/standalone/zuma_mali.c` | 133776 | `d68ad11ceac5a17e26c094f0e73778974d6dabc7d63ab32bdf6c67d61fdf6b03` |

## Manifest index

`sanitized SHA-256` is the hash of the file stored in this repository. `original SHA-256` is the
hash of the local evidence-file text before path redaction (these records are provenance hashes, not
files stored here).

| Manifest | original SHA-256 | sanitized SHA-256 |
|---|---|---|
| `GOLDEN-PHASE1-wp7370f.txt` | `91f33201a1282c363009d35f070009c06c33d146d5504053600c8786b1a22dd9` | `5ad1af063c0a76fd09ae49e41c84626b6a7de551a8d725e9092ebf801b21e353` |
| `GOLDEN-PHASE2-tegu4.txt` | `52a8cd8a50e23054a04016e6baaba6cd6eaf42f310f5f5c4738106369af80f43` | `16deadd57fa2910d5af7adaa282c60e748855145e853567621bcb1647766b03b` |
| `GOLDEN-PHASE2B-tegu5-slc.txt` | `5544b63b0e0315807d33a54c457b793da71ccc2f7eab7a9c80e1ba54fa529673` | `f4af4c2d43040108ae029c555612b77dbb779b412fb7012211fbaa61a703d6c2` |
| `GOLDEN-PHASE3A-tegu7-wifi.txt` | `55f3453295a76e6073ac67e4cd1befc253c1fa43e97ed48074a6160fe909bcf6` | `626b20cf96650bce471c041ba91119ed8b4540ae507e52a36a9804cde4bd374b` |
| `GOLDEN-PHASE3B-tegu8-wifi.txt` | `30cea3098f2f8aa9efefa23365bc5d116e834cf4db5d8c49f2df4a6c174f1f81` | `49a94c152128b4cf5e55cafd303238916955c25e1300c74a96dfb2cecc7bca54` |
| `GOLDEN-PHASE3C-tegu10-bt.txt` | `4810e4ca44ab1ffbfc554199ab8de8e63e6286f513f14d51ec1d80e160886cc2` | `570086a567f779560908c10fb44dc0e0256288ede5c036a06ff33902c3ce6236` |
| `GOLDEN-PHASE4A-tegu10-full.txt` | `728f7a465ebbe8479bb1f027d063ae02bac775d773cb33c6bb3b33417f0c5ff4` | `661cb7110f42cf32f356bd61f6b1656fc7ecea9c329445726a314d4aac087841` |
| `GOLDEN-PHASE4B-tegu10-bt2.txt` | `a51d42635b9f63f53c814ab7b8589470a97a98145ef0c0d5a2d44da1c172d6cb` | `bae5c7ad3f577aef54ae5937000f5b8bea7fcefb7a65c3012a73c027bfd99ac6` |
| `GOLDEN-PHASE4C-tegu10-full-bt2.txt` | `f705a9b0129e87e3dc0322977511d70ec8d910adee1b8d38c31ae5770f46424e` | `f1e6d21a1e035bcbb808370940c49053de5f6bccae7b34ea54887fa8472a2357` |
| `GOLDEN-PHASE4D-tegu12-bl.txt` | `89929d3a0ac5485f972a7d2691e66b14fd0108c5f997b8c7f6fdab6c3963a754` | `38d926cb297c17e0d9cda4bace5c131fdac2b40563839ef52fc61bf6648c072c` |

## Provenance

Upstream lineage: HakiOS Pixel 8 (`3kierz/hackios-devices-shiba`), Pixel 8a
(`Martinvlba/hakios-devices-akita`), and this Pixel 9a fork
(`Policeman-sdk/hackios-devices-tegu`). The driver work is for Tensor G4/zumapro tegu; Android and
Google GPL sources were used as hardware references only. No vendor firmware or Apple binaries are
included in this archive.

Frozen evidence date: 2026-12-25. Full-stack Wi-Fi/BT and standalone brightness were proven in
separate single-boot experiments; the combined configuration remains the next boot test.
