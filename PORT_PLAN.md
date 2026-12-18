# Pixel 9a (`tegu`) port plan

Status: approved by the maintainer on 2026-12-18. Research and a plan were
presented before this repository was changed. Nothing here claims a boot on
our phone yet; the observations below are from the base author's Pixel 9a,
other ports, or read-only `adb` queries on our unit as stated.

## Target and hardware

| Item | Value | Evidence |
|---|---|---|
| Phone | Google Pixel 9a, codename **tegu**, SKU `GTF7P` | `adb shell getprop ro.product.model`, `ro.product.device`, `ro.boot.hardware.sku` |
| SoC | Google **Tensor G4** (`zumapro`), secondary sources GS401/S5P9875, Samsung 4 nm, ARMv9.2-A | `ro.soc.model`; stock DT notes; GSMArena |
| CPU | 4× Cortex-A520 ≤1.95 GHz, 3× Cortex-A720 ≤2.6 GHz, 1× Cortex-X4 ≤3.105 GHz | MIDR parts `0xd80`, `0xd81`, `0xd82` and max-frequency sysfs on our unit |
| GPU | **Mali-G715**, seven cores (MP7/MC7); tracker family Mali Valhall (CSF), open driver **Panthor**, Vulkan **PanVK** | GSMArena, LineageOS wiki, tracker |
| RAM | 8 GiB Samsung LPDDR5 | `ro.boot.hardware.ddr` on our unit |
| Storage | 128 GB Micron UFS on our unit (`ro.boot.hardware.ufs`); GSMArena lists UFS 3.1. The base author's unit reported Samsung KLUDG4UHGC-B0E1. | This difference is why read-only UFS validation on our phone comes first. |
| Display | 6.3" P-OLED 1080×2424 60/120 Hz; kernel panel `google-tg4a.2e008006`; Omamobile records ID `04 80 00 2d` | Base STATUS/README, Omamobile tegu notes |
| Touch | Synaptics S3908 TouchComm v1, SPI; reset `gpp1-1`, IRQ `gpn0-0` | Base `device.conf`, latest base commit `ed872443`, Omamobile |
| Wi-Fi/BT | Broadcom **BCM4383 a3**, PCIe channel 1; HCI UART `serial@155D0000` | Base README/device.conf, Omamobile; differs from caiman's BCM4390 |
| Audio | Google AoC DSP board ID `0x60b02`, sound card `google,tegu-aoc-snd-card`; two TI **TAS2572** amps at `hsi2c19` `0x48`/`0x49` | Omamobile tegu notes; differs from caiman's CS35L41 |
| Modem | Samsung **Exynos 5300** (`g5300t`) PCIe channel 0; GNSS Kepler in modem | Base README, Android Authority report confirmed by Google; differs from Pixel 9 Pro's Exynos 5400 |

The maintainer states the bootloader is already unlocked. An earlier stock
`adb` read returned `ro.boot.flash.locked=1`; treat the maintainer's statement
as current, but confirm `fastboot getvar unlocked` before an operation that
depends on it. Never unlock, wipe, repartition or flash destructively without
explicit approval for that operation.

## Closest ports

* **Base:** `3kierz/hackios-devices-tegu` at
  `ed872443179ccd9b2d751c118305b0a8ef3303bc`. Exact phone. Its author reports
  HakiOS U-Boot/loader/XNU booting from RAM with `fastboot boot`, XNU running
  `hello`, later iOS 27.2 userland/SpringBoard starting and backboardd drawing
  frames, read-only UFS and a flash data volume on their Pixel 9a. The latest
  commit adds Synaptics S3908 touch. GPU acceleration, working Wi-Fi/audio and
  a complete Home Screen were not verified in the base at selection time. The
  base has no explicit licence file; keep it as a fork and do not relicense it.
* **GPU/peripheral donor:** `appmeloncreator/iTensor` — Pixel 9 Pro (`caiman`),
  same Tensor G4 and Mali-G715 MC7. Tracker status records iOS 27.2 Home
  Screen from flash, **Metal over Vulkan** through MaliMetal → metal2vulkan →
  Mesa PanVK → Panthor-derived driver, Photos/Notes Metal apps, about 60 fps
  in UI/app opening as measured there, touch, power, speakers/mic, battery,
  Bluetooth and BCM4390 Wi-Fi. Board-specific pins/chips still differ.
* **Other references:** Pixel 8a HakiOS G715 MC10 (working drivers but no
  Metal listed); Pixel 7 Pro PixOS G710 (GLES working, Metal in progress);
  `LeR33/ios-tegu` earlier ios-sweet experiment never ran on hardware.

`REFS.md` pins branches and commits for every project and records licences.
The tracker had no row for tegu when queried on 2026-12-18. Our fork is the
device row to add, not a claim that the port already works.

## Deliverable sequence

### 0. Repository, tracker, one debug CLI

Fork the base; work on `tegu` cut from `main@ed872443`. The first port-authored
commit adds the tracker skill and policy files, `REFS.md`, this plan and
`tools/tegutool` (Rust, `clap`). `tegutool` is only a router:

* `boot-log`: native HakiOS `tools/pull-log.sh`; `--source usb` delegates to
  `op10tool bootlog`; `--source hosted` delegates to `oneios-tool phone log`.
* `log --follow`: native `tools/usbmux-log.py` (optionally `-k` kernel port);
  `--transport hosted` delegates to `oneios-tool phone log`.
* `panic --fetch`: native returned-loader/U-Boot/XNU pstore log via
  `tools/pull-log.sh`; `panic --symbolize LOG ...`: `oneios-tool log panic`.
* `ctl ...`: unchanged passthrough to `op10tool ctl`.
* `phone ...`: passthrough to `oneios-tool phone` (`status`, `log`,
  `stage image/runtime`, checks); raw `op10tool` and `oneios-tool` escapes
  expose every wrapped subcommand.

Record the fork and new Pixel 9a tracker device, lineage to the base and uses
of the donor/tool repositories, and mark the starting areas in progress.

### 1. Memory map, board, and readable first boot

Files: `soc/zumapro.addrs`, `u-boot/files/dts/upstream/src/arm64/exynos/google/zumapro-tegu.dts`,
`u-boot/zuma.patch`, `xnuloader/zumapro.patch`, `configs/tegu.config`,
`mk-first-boot.sh`, `pull-log.sh`, `tools/usbmux-log.py`.

Start with `cpus=1`: the base reports cores 4–7 failing to join, suspected
cross-core corruption and `cpus=1` as the safe setting until understood.
Validate our own SKU/build instead of assuming the author's facts. Keep `-v`
screen output, the returned-loader log, pstore/ramoops and the live USB
usbmux kernel log wired from the first image. The base's Linux host scripts
and build toolchain need a real Linux environment (WSL/Linux), not native
Windows shell.

iOSPlus10 patch references: `0367-negroni-bootlog.patch` (rolling
userdata log), `0360-negroni-panic-usb.patch` (polled USB/ctl in the panic
hold loop), and `README-usb.md`/`usblog.sh` (CDC-ECM console to UDP 5140,
ctl UDP 5141). They are tied to NEGRONI's UFS ring, platform expert and DWC3
gadget. HakiOS already has its own pstore, persistent klogsave and usbmux;
carry over the panic-survival/ring ideas only after the first readable boot,
without duplicating `op10tool`'s decoder.

Risks: wrong reserved-memory/CPU bring-up hangs or corrupts RAM; a hang is
recoverable by reboot but needs the existing logs to diagnose.

### 2. Screen

First rely on U-Boot's splash/simple framebuffer at `0xfac00000`, 1080×2424,
with DECON0 unmasked as the base reports. Then add `google-tg4a` panel
commands, brightness and 60/120 Hz timings to
`drivers/display/hakios.akita_display.c`, using Omamobile's tegu panel facts
and iTensor's zuma-family display code as references. Risk: incorrect DSI
sequences can blank the panel until reset; U-Boot output must remain an
independent diagnostic channel.

### 3. Storage

Files: `u-boot/files/board/samsung/exynos-mobile/hakios_zuma_ufs.c`,
`hakios_zuma_cal.c`, `hakios_zuma.c`, `tools/tegu_install.py`. First prove
read-only LUN/GPT access and checksums on our Micron unit. The base author
already read their UFS unit; do not assume vendor-specific calibration is
identical. Persistent iOS later needs a `darwin` partition carved from
`userdata`, using `INSTALL-PLAN.md`, `tools/backup.py`, `tools/carve.py`,
`tools/darwin-write.py` and `tools/f2fs-shrink/`. Risk: repartitioning or
flashing a wrong region destroys Android data or the boot chain. Make backups
and obtain explicit approval for the destructive step.

### 4. Touch and buttons

Start from `drivers/input/hakios.akita_touch.c` at base commit `ed872443`
(Synaptics S3908, `touchscreen=2`). Validate reports on our phone. Enable and
test `drivers/input/hakios.akita_keys.c` for power `gpa4-0`, volume-down
`gpa4-1`, volume-up `gpa6-2`. Risk: wrong bus/reset/power sequencing can hang
the touch controller; keep recovery a hard reset and never store secrets or a
passcode on experimental builds.

### 5. GPU acceleration

Pin iTensor's `malimetal`, `mali-kmod`, `mesa`, `metal2vulkan` and the
corresponding `kernel` driver files (`ZumaMali.cpp`, `zuma_mali.c`) as
separate licence-compliant components. Bring up firmware
`mali_csffw-r54p2.bin`, then simple rendering, then compositing/apps. Keep CPU
rendering as fallback. Known failures to recognize: white widgets from absent
hardware HEVC/VideoToolbox (track as `video-encode`; OneiOS's
`AppleVideoToolboxParavirtualizationDriver` + MediaCodec bridge is the
reference); black widgets/blurs from a refused Metal path; GPU faults/OOM
must recover and log. Record only observed symptoms and frame rates.

### 6. Wi-Fi and Bluetooth

Files: `drivers/wifi/hakios.akita_bcm.c`, `hakios.akita_pcie.c`,
`drivers/bluetooth/hakios.akita_bt.c`; first test PCIe enumeration
(`pcie=5`) for BCM4383 on channel 1, then Wi-Fi association, then Bluetooth
HCI. iTensor's BCM4390 code shows the working architecture but is not the
same chip. Keep firmware out of git and read it from our phone.

### 7. Audio

Reuse the AoC/Darwin architecture from iTensor's `zuma_aoc.c`/audio commits,
not its CS35L41 amplifier driver. Tegu requires the AoC board ID `0x60b02`,
two TI TAS2572 amplifiers on `hsi2c19` and tuning from our phone. Omamobile's
tegu notes and Linux driver provide hardware facts; GPL kernel code stays a
reference. New amplifier driver code belongs in C beside the kernel driver.

Later areas: battery/charging/thermal, video playback and hardware HEVC
encode, modem/cellular, cameras, sensors. Update the tracker after each boot
or release that proves, breaks or changes something, with a public source.
