# Pinned references for the Pixel 9a (tegu) port

Gathered 2026-12-18. This file is the single combined reference set: the base
repository is cloned here, and the other projects are pinned to the branches
and commits the research actually read. They are not submodules and their code
is not copied in. Re-check a licence before importing any file or crate.

## Base (cloned as this repository)

| Repository / branch | Commit | Why / licence |
|---|---|---|
| `3kierz/hackios-devices-tegu`, `main` | `ed872443179ccd9b2d751c118305b0a8ef3303bc` | Exact Pixel 9a board port; ZUMA PRO TEGU U-Boot, loader patch, HakiOS drivers and notes. No explicit licence file upstream: keep the fork intact and do not relicense upstream code. |
| `Martinvlba/hakios-xnu-kernel`, `akita-port` | `6cd8689b8c30381a8a1210bbf8fa60cc7cc18e48` | Kernel tree the base's README and `mk-first-boot.sh` build against. Obtained separately, not vendored here. |
| `oosexgang/hakios-uefi`, `main` | `93e98ee8f8b9ca42f43dbbfd91b10566ba8d328c` | HakiOS UEFI/U-Boot build helpers; the base's builder also needs the `hakios load` container support from `oosexgang/hakios-uefi` PR 2 as documented in `mk-first-boot.sh`. |

## Same-chip GPU and peripheral donor

`appmeloncreator/iTensor` — iOS 27.2 on Pixel 9 Pro (`caiman`), same Tensor G4
(`zumapro`), same ARM Mali-G715 seven-core GPU. Its branch licences are stated
in its README (kernel APSL-2.0/MIT; MaliMetal BSD-2-Clause-Patent; mesa MIT and
others; metal2vulkan GPL/LGPL; U-Boot GPL-2.0+; tools MIT). The tracker's old
`appmeloncreator/caiman-xnu` link returns 404; use this repository.

| Branch | Commit | Intended reuse |
|---|---|---|
| `main` | `ae97e97acaef7be4baedd661e5c9ef4412788cb3` | Credits, branch map, licence boundaries. |
| `kernel` | `9362f0f97cce7302fae970c2a182a1398f25515f` | HakiOS XNU with working caiman drivers: `drivers/board/zuma_{amp,aoc,bcm_sta,bt,mali,pcie,touch,trusty,usb_net}.c`, `drivers/iokit/ZumaMali.cpp`, audio/battery/thermal work. Port board facts, not caiman pin/Bus assumptions. 2026-12-19: pure-iTensor tegu build at this commit panics in zalloc around 38.6 s even with one core. |
| `malimetal` | `3b3d400654f33e19452ad4ff5a5c237a8d218de4` | MaliMetal Metal plug-in and DRM layer over Mesa PanVK. 2026-12-19 update: Weather and the App Store get a device of their own. |
| `mali-kmod` | `d7b821f2308606c64562e94c5923fc5bebbece56` | Ken-u's Mali kernel driver as used by iTensor; see its own licence. |
| `mesa` | `d3e552f835593e58cfb6a24a238fdb58fd3a45c9` | Mesa 26.3.2 with PanVK/Panfrost changes for the Darwin Mali driver. |
| `metal2vulkan` | `56f0116b985f187de1227090918de1f7b4751fc0` | Metal-to-Vulkan runtime with iOS 27 fixes; GPL/LGPL. |
| `u-boot` | `9af718c61a98adb364b138d6b0c35049027e0dd2` | Reference only: caiman U-Boot, not tegu. |

Tracker evidence, not a local verification: Pixel 9 Pro works for boot, GPU,
Metal, touch, audio, battery, Bluetooth, thermal and Wi-Fi (BCM4390);
`docs`/status cite iTensor `06d69d5`, `42286b2`, `cc9e5c2`, `c566fa1`.

Other GPU/Mali references read:

| Repository / branch or commit | Purpose |
|---|---|
| `Ken-u/MaliMetal`, `main` `ed4d549635fe993e3a24c85a63727399521c3ef6` | Upstream of iTensor's `malimetal` branch. |
| `Martinvlba/hakios-devices-akita`, `main` `5fc8af0fd0aaab44b26de0506ce554febebebfbc` | Pixel 8a (Tensor G3, Mali-G715 MC10) HakiOS facts; tracker reports boot/GPU/touch/Wi-Fi/audio but not Metal. No explicit licence; facts and links only, do not copy. |
| `PixOS-Project/pixelios-kernel`, `main` `b5baf08296fd2f778cddb798d61a305017e4b41e` | Tensor G1/Pixel 6a research; tracker documents GLES via Mesa at ~50 fps. Earlier Tensor/Mali porting reference. |
| `flo071/pixelios-kernel`, commits `15c057545950debe705b6310ad5f8fe81eaa03ab`, `ad08e2ff5d36481e4f194e30c414af719919f103` | Pixel 7 Pro (Mali-G710 CSF) PixOS; sources for the tracker's GLES and Metal-in-progress rows. Reference only. |
| `open-mapple/mapple_gpu_mali` (see `open-mapple/manifest`) | Native Mali Metal translation on Mali-G57; secondary architecture reference, not a G715 drop-in. |

## Hardware reference for this exact phone (Linux, not iOS code)

| Repository / branch | Commit | Use / licence |
|---|---|---|
| `derekross/omamobile`, `main` | `8ddf6d79245aa3b1dd9901a6b3c7dab82c8aa97c` | `device/tegu/NOTES.md`, `packages/omamobile-device-tegu/README.md`: real tegu panel/touch/PMIC/BCM4383/TAS2572/AoC details and bring-up observations. Repository notes are MIT; vendor firmware and personal captures stay out. |
| `derekross/linux-omamobile`, `omamobile` | `4155155aa19fe30d3d7c5c23a486fdc6c2ffa63c` | GPL-2.0 Linux driver/DT references for tegu. Read registers, power sequencing and firmware names; do not copy GPL code into APSL/MIT kernel code. |

Upstream checks read: `Project-Silicium/Mu-Silicium` `main` `Status.md` and
`Platforms/` contain no Pixel/Tensor/tegu entry. `Trijal08/UniXNU-komodo`
describes an early Tensor G4 UEFI experiment with no storage driver; it is not a
ready tegu UEFI and the base uses HakiOS U-Boot instead.

## Debugging and existing Rust CLIs

| Repository / branch | Commit | Use / licence |
|---|---|---|
| `akshaynexus/iOSPlus10`, `main` | `146e889430bab755329dde7104cc0fa002f44bfb` | `tools/op10tool` (MIT): img2simg/simg2img, hfs-size, ipsw-get, uefi unpack/portpatch, im4p, NEGRONI `ctl` and `bootlog`. Installed with `cargo install --git`. |
| `akshaynexus/iOSPlus10`, native debug docs | same `main` | `patches/xnu/README-bootlog.md` + `0367-negroni-bootlog.patch`; `README-panic.md` + `0360-negroni-panic-usb.patch`; `README-usb.md`; `scripts/debug/usblog.sh`; `docs/usb-network.md`. NEGRONI-specific UFS ring, platform expert and DWC3 gadget: adapt after studying, not a direct HakiOS patch. |
| `akshaynexus/OneiOS`, `main` | `b0a58474298cb93b415cd701895041422dc667b6` | MIT. Installed as `oneios-tool` with `cargo install --git`; reuse pinned crates (`oneios-image`, `oneios-sym`, `oneios-ksym`, `oneios-log`, `oneios-phone`, etc.) before writing replacements. `phone log --follow`, `log panic`, `phone status/stage` cover hosted paths. |
| `akshaynexus/OneiOS`, codec sources | same `main` | `kernel/patches/oneios-hosted/codec/README.md`, `runtime/bridges/encoder`, `tools/oneios-gui`: reference for VideoToolbox paravirtual HEVC snapshots / tile session / logging. Hosted Android bridge is not assumed to work unchanged under native XNU. |
| `akshaynexus/OneiOS`, hosted docs | same `main` | `tools/oneios-tool/README.md`, `kernel/patches/oneios-hosted/README.md`, `docs/booter.md`: adb log locations, first-start diagnosis and console. Applies only if a port boots under Android, not the tegu native boot. |

The base's own native debug helpers are already in this checkout:
`tools/usbmux-log.py` (live USB kernel/console log), `tools/usbmux-pull-klog.py`
(persistent logs), `pull-log.sh` (U-Boot/loader/XNU pstore log) and the
`usbmux-*` capture tools. `tegutool` wraps these rather than replacing them.

## Earlier exact-device experiment (reference only)

`LeR33/ios-tegu`, `main` `ed0b4465e7addbb9827d8cfd2fc93cbdd0590494`: the
ios-sweet-based attempt. Its README says the kernel built but nothing ran on
the phone and the shim was never accepted; no explicit licence. Do not base the
port on it. Its extracted-DTB notes informed the early register map, since
superseded by the base's real hardware results.

## Tracker snapshot used for selection

Tracker CLI SHA-256:
`B8CC15D64D948D71197ED8754A5A75D3D0D7E00F6B842E9CBC4DCAA97F7A3841`.
On 2026-12-18 `references --chip "Tensor G4"` returned Pixel 9 Pro
(`caiman`) and Pixel 9 Pro XL (`komodo`); `--gpu "Mali-G715"` added Pixel 8a
(`akita`). `status-get --device tegu` and `porting --codename tegu` were empty.
Pixel 9 Pro's record is `metal-vulkan`, 60 fps in UI/app opening; the tracker's
working-row evidence is in the URLs above. These are reports about other port
runs, not measurements on this phone.

## iTensor references refreshed 2026-12-20

Local clones beside the HakiOS tree: `/home/emanu/tegu-build/itensor-next/`.
All are shallow branches of `https://github.com/appmeloncreator/iTensor.git`.

| Branch | Commit | Local path |
| --- | --- | --- |
| kernel | `f69ec6a13564e2be7085868d0cc2665e56cb99cb` | `itensor-next/kernel` |
| malimetal | `e1ef89affb7cd8c763b70c855c69bf777325f50e` | `itensor-next/malimetal` |
| mali-kmod | `d7b821f2308606c64562e94c5923fc5bebbece56` | `itensor-next/mali-kmod` |
| u-boot | `da5ed1ebd126743635e61c8e7bbd8aea1bf585d5` | `itensor-next/u-boot` |
| main | `ae97e97acaef7be4baedd661e5c9ef4412788cb3` | GitHub only |
| mesa | `d3e552f835593e58cfb6a24a238fdb58fd3a45c9` | GitHub only |
| metal2vulkan | `56f0116b985f187de1227090918de1f7b4751fc0` | GitHub only |

Tracker queries of this date were regenerated with the accepted fresh CLI
(82,268 bytes, SHA-256 `01bd473578a354824cecc6e137054adce4eec01860c5f15bf53d95d8d769e56c`;
not authenticated by the tracker because no reference hash is published; see
`docs/evidence/2026-12-20-tracker-cli-provenance.md`).

Tracker queries of this date: `references --chip "Tensor G4"` returns
pixel-9-pro/caiman, pixel-9-pro-xl/komodo and pixel-9a/tegu; `references --gpu
"Mali-G715"` returns pixel-9-pro, pixel-8a, pixel-9-pro-xl and pixel-9a.
`porting --codename caiman` returned no records. `status-get --device
pixel-9-pro` reports GPU works via Metal/Mesa panvk at 55-60 fps, battery
works, thermal throttling works. `gpu-issues --kind white-widgets` returned
two fixed reports (Galaxy S21 Ultra white toggles, Galaxy S24 Ultra white
widgets); no tegu-specific GPU issue. Raw query outputs are local artifacts
under `tegu-artifacts/tracker-2026-12-20-v2/`.
