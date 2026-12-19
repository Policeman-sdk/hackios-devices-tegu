# Physical touch reaches the iOS input path; CPU/compositor saturation and SpringBoard resprings

Date: 2026-12-19, Europe/Rome. This records the physical test of
`hakios-tegu-ios272-quiet-loopdiag.img` and the logs it returned.
All photos remain local; no media was uploaded.

## Test and capture

The diagnostic image was launched at **01:40:21** with SHA-256
`7bf380c853e80e5894d9a4871210db01cb5371f8ec54d516a1a350c6252638d3`.
It was a RAM-only boot from the installed `darwin` volumes with:
`QUIET=1`, `touchscreen=2`, `touch_lat=1`, `show_taps=1`,
`ustacks=top` every 60 s from 120 s, and `loader_return_after=600`.
The Apple USB device enumerated at 01:41:06 and the planned return reached
Android at **01:52:16**. The current raw pstore is 355,271 bytes, kept
locally as `pstore-2026-12-19-quiet-loopdiag.txt` (not published).

The forced reboot of the earlier stay-touch run overwrote its raw pstore
with the Android boot console. The HFSX volume was dumped again after this
diagnostic return (1,179 MB used in 201 runs) and its logs/crash reports
extracted locally; no `SpringBoard*.ips` report was present.

The raw buffer contains both iOS's `klogsave` copy of the boot-before tail
and the current kernel's own message buffer. The measurements below use
the current buffer beginning at the final `--- kernel message buffer ---`
marker (uptime ends 643.426 s) for driver/CPU/crash facts, and the
`tl: p` lines returned directly by the loader for the retained touch
posting window.

## Physical touch is functional, with lag

The maintainer, physically present, confirmed that the glass detects taps
and swipes during this run. The response is very late, but touch is no
longer an all-or-nothing failure.

The kernel's own measurements from the current boot substantiate real
hardware touches:

```text
[  608.390463]: touch: 512 strokes: first move after 4 ms on average, 7 at most; 21610 moves, 2 of them over 13 ms apart, 27 at most; the lift 5 ms after the last move on average, 10 at most
[  620.971336]: akita touch: messages in 215000 looks: idle 191873, ok 4, other status 0, identify 1, touch 23126, other report 2; no marker 0; the last header a5 00 00 00; interrupt pin DAT 0x1
[  630.321772]: akita touch: timing: the loop's wakes with a finger down (ms): <=1.5 116738, <=2.5 591, <=4.5 943, <=9 486, <=17 3, longer 2; a read of the chip: 45 us on average, 15940 at most (217087 reads)
[  643.426188]: akita touch: messages in 220000 looks: idle 196873, ok 4, other status 0, identify 1, touch 23126, other report 22
```

The last `so far` sample (525.329 s) had zero bad reports and 16,965 touch
reports; the chip counter continued to **23,126 touch reports**. The
`touch: 512 strokes` line is emitted every eight strokes actually posted
to `/dev/hakios-touch`; 21,610 MOVE records were posted for those strokes.

The driver->queue boundary is also fast in the retained trace window.
`touch_lat=1` emits `tl: p TYPE FINGER X Y at US` inside `touch_post()`
before waking the consumer. The retained ring has 336 samples over
2.992 s (6 DOWN, 323 MOVE, 7 UP; the first is mid-stroke):

* MOVE-to-MOVE gap: **median 4.23 ms, p95 4.86 ms, maximum 7.49 ms**.
* Across all samples the median is 4.47 ms and p95 4.88 ms; the largest
  gaps (279-294 ms) are the pauses **between** separate strokes.
* Retained window: about 605.389-608.381 s; seven stroke fragments of
  152-245 ms.

So the Synaptics chip, SPI polling, decoding and posting to the kernel
touch queue are already running at roughly the chip's ~4 ms report cadence.
The multi-second-looking lag is not caused by a slow TCM poll. The userland
`tl: i TYPE posted US read US sent US` lines were not present in pstore
(or in the raw `strings` inspection of the unified log database), so the
queue-read-to-HID-send interval has not been measured directly. We can
rule out the chip/driver stage and say the remaining cost is after it;
we cannot yet split that cost precisely between process scheduling, the
virtual-HID/IOHID path and rendering.

### CPU and frame evidence for the remaining lag

The four surviving `ustacks=top` samples in the current boot buffer show
the single core almost saturated, dominated by display/UI work. The old
`BackgroundShortcutRunner` / `siriactionsd` spinner does not appear in
these samples.

| uptime (s) | CPU busy | backboardd | SpringBoard | kernel_task |
|---:|---:|---:|---:|---:|
| 404.098 | 86% | 26.1% | 20.8% (PID 239) | 12.9% |
| 464.099 | 74% | 20.5% | not in top list | 11.8% |
| 524.101 | 99% | 16.5% | 13.0% (PID 269) | 7.3% |
| 584.102 | 84% | 18.4% | not in top list | 12.2% |

The framebuffer confirms bursty rather than continuous drawing: reports
of **31-34 frames/s** occur for several seconds, but long intervals have
**0 frames/s** (for example only 2 frames in 14.5 s / 29.6 s / 32.7 s,
and 3 frames in 18.1 s). There are also direct `tl: w` display swap-wait
entries in short bursts, with long gaps. This is consistent with the
visibly laggy, interrupted UI and with CPU starvation after the touch
driver has delivered its samples. It is not proof that every delay is
rendering alone; the unmeasured userland queue/HID portion remains a
possible contributor.

## Display off/on and the loop are SpringBoard crash/respring activity

The current kernel log records four SpringBoard crash-limit events:

```text
[  365.561739]: Process[235] crashed: SpringBoard. Too many corpses being created.
[  406.378514]: Process[239] crashed: SpringBoard. Too many corpses being created.
[  451.684799]: Process[253] crashed: SpringBoard. Too many corpses being created.
[  551.427889]: Process[269] crashed: SpringBoard. Too many corpses being created.
```

Each has the preceding `SpringBoard[PID] Corpse failure, too many 6`.
New `exec_inject: SpringBoard <- /akita/lib/libhakios.sb.dylib` lines and
new surfaces follow, while backboardd's display power requests form three
off/on pairs during the crash cycle:

| display off (RequestPowerChange 0) | display on (RequestPowerChange 1) |
|---:|---:|
| 380.257705 | 382.724552 |
| 419.756492 | 424.919368 |
| 502.188032 | 504.647228 (line interleaved with a route message) |

The visible blanking is therefore tied to **SpringBoard crashes and
respring** — not just a harmless normal idle sleep. `backboardd` itself
requests the off while the crashed UI is gone and turns the panel on
again for the replacement. There is **no kernel panic and no watchdog
reset** in this boot's current buffer; it ends at the requested
`loader_return_after expired`. The last recorded RequestPowerChange is
an `on` at 504.647; later normal auto-lock/idle sleep is not demonstrated
by the captured buffer (the user saw the panel go dark after a while, but
the captured respring blanking cycles are the ones explicitly logged).
The earlier status up to 551 also explains why the verbose lock screen
disappeared and returned. The underlying exception that kills SpringBoard
has still not been captured: ReportCrash did not persist a SpringBoard
`.ips` in the HFSX volume at the time of extraction.

## Physical keys / GPIO

The source tree contains the Tegu-relevant alive-pin driver at
`bsd/dev/hakios.akita_keys.c`; it is compiled-in by
`CONFIG_HAKIOS_AKITA_KEYS=y`. It only reads GPIO, polls every 16 ms, and
uses active-low:

| key | alive pinctrl bank/pin | injected HID record |
|---|---|---|
| power / lock | `gpa4-0` (`0x154d0000 + 0x80`, bit 0) | `HAKIOS_BUTTON_LOCK` (1) |
| volume down | `gpa4-1` (same bank, bit 1) | `HAKIOS_BUTTON_VOLUME_DOWN` (3) |
| volume up | `gpa6-2` (`+ 0xa0`, bit 2) | `HAKIOS_BUTTON_VOLUME_UP` (2) |

It posts `HAKIOS_BUTTON_DOWN` / `HAKIOS_BUTTON_UP` (types 4/5) to the same
`/dev/hakios-touch` queue and logs `akita keys: ...`. **However its init
requires an explicit `buttons=1` boot argument** (`akita_keys_init`,
lines 106-107); without it, it returns without mapping the pins or polling.
The quiet-loopdiag boot line had `touchscreen=2` but no `buttons=1`.
Consequently no `akita keys:` GPIO-function/level init lines, no key
records and no log had any physical-key data. The no-effect Power/Volume
presses in this run are expected from the disabled runtime driver; they
are not yet evidence that the GPIO pins or iOS's wake path are broken.

The generic Qualcomm `CONFIG_HAKIOS_BUTTONS` driver is not built in this
config, so the next targeted test should add `buttons=1` to activate only
the compiled akita alive-pin reader. It has not yet been tested on this
unit; until then, hardware key/wake support remains unverified.

## Next targeted test

A quiet `buttons=1` image (optionally with `touchscreen=2`, `touch_lat=1`,
`show_taps=1` and a bounded return) can show whether the driver logs
`power`, `volume down`, `volume up` with usable functions/levels and emits
button DOWN/UP records on real presses. If those records appear but the
screen still cannot be woken or the volume HUD is absent, the remaining
fault lies in userland virtual-HID/SpringBoard processing rather than the
GPIO reader. Separately, capturing the SpringBoard crash exception (or
living without the Siri worker while keeping the required sibling set)
is needed to stop the respring loop; no further software change was made
in this round beyond evidence and diagnostics.
