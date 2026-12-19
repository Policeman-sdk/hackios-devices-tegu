# Alive-GPIO key test with `buttons=1`: all three buttons generate records

Date: 2026-12-19, Europe/Rome. After the evidence-backed diagnosis in
`2026-12-19-physical-touch-input-and-loop-diagnosis.md`, the akita alive-pin
reader was enabled in a bounded quiet payload for the first time on this
unit.

## Payload and capture

`hakios-tegu-ios272-buttonsdiag.img`, SHA-256
`6fad46dd0f7f36af21367620f57f5f6aaccf1d64d699bbeef487863826d31923`,
was booted RAM-only at **02:15:20** with:

```text
QUIET=1
cpus=1 ufs=2 ufs_write=1 root_apfs=ufs_darwin var_hfs=ufs_darwin_data
touchscreen=2 buttons=1 ignition_force_dylib_root=cryptex
launchd_unsecure_cache=1 usbmux=1 loader_return_after=480
```

The Apple USB device enumerated at 02:16:07 and the planned return reached
Android at **02:25:26**. The local raw pstore is
`pstore-2026-12-19-buttonsdiag.txt` (355,148 bytes, not published because it
contains device identifiers). No image or video was uploaded.

## GPIO reader actually ran and decoded all three keys

The compiled `akita_keys` alive-pin reader logs every accepted transition
after it posts `HAKIOS_BUTTON_DOWN` / `HAKIOS_BUTTON_UP` to
`/dev/hakios-touch`. With `buttons=1` the returned pstore contains
**270 `akita keys:` lines** from the current boot:

| key | pressed records | released records | first press / last activity (uptime) |
|---|---:|---:|---|
| power / lock (`gpa4-0`) | 7 | 7 | 235.766 s … 491.614 s |
| volume up (`gpa6-2`) | 65 | 64 | 241.873 s … pressed at 524.621 s |
| volume down (`gpa4-1`) | 64 | 63 | 242.133 s … pressed at 524.638 s |

Sample rows from the current kernel log:

```text
[  235.766420]: akita keys: power pressed
[  235.917342]: akita keys: power released
[  236.733329]: akita keys: power pressed
[  236.867855]: akita keys: power released
[  241.873269]: akita keys: volume up pressed
[  242.132596]: akita keys: volume down pressed
[  242.282592]: akita keys: volume up released
[  242.382587]: akita keys: volume down released
...
[  524.621015]: akita keys: volume up pressed
[  524.637729]: akita keys: volume down pressed
```

The last two pressed records have no matching release because both keys
were still held when the 480-second diagnostic returned; all power
presses are paired. This is direct physical evidence that the alive
pinctrl levels, 16 ms poller and active-low decoding work for Power,
Volume Up and Volume Down on tegu. It also confirms the earlier
no-effect presses in the quiet run were due to the missing `buttons=1`.

## What is not yet proven: userland consumption

These log lines are emitted **after** `hakios_touch_post()` accepts each
transition, so the kernel button-record stage is verified. There is no
`IOHID`/`ButtonEvent` logging in this payload, so the pstore alone does
not prove that `backboardd` consumed the records or that SpringBoard showed
the volume HUD. The four `backboardd` display on/off pairs at
243↔246, 276↔279, 309↔316 and 436↔440 s continue the same
SpringBoard-corpse/respring pattern seen in the previous run; there are
no display power requests after the later Power presses at 466.7, 486.1,
491.2 and 491.6 s. Those presses therefore cannot be called verified
lock/wake yet. They occurred while SpringBoard was already crash-looping,
so both delayed userland handling and a missing delivery/route remain
possible. Physical observation of the HUD, lock and wake is still needed
to separate those cases.

The next test should keep `buttons=1` (and `touch_lat=1`, which also logs
posted button samples) while addressing the SpringBoard respring; until
the UI process stays alive, absence of a HUD or wake is not evidence of a
GPIO failure. No further code change was made for buttons in this round:
the existing driver and mapping were simply enabled using the required
boot argument.
