# Pixel 9a (tegu) iOS port: instructions for coding agents

This repository is the Pixel 9a port of HakiOS (Apple's open-source XNU plus our
drivers), forked from `3kierz/hackios-devices-tegu`. Read `README.md`,
`STATUS.md`, `device.conf`, `PORT_PLAN.md` and `REFS.md` before changing code.
The base repository's hardware notes describe its author's Pixel 9a; this port
must verify every hardware fact on its own phone.

Keep the maintainer informed in **Italian**. Only claim what a build log, kernel
log, capture, or a pushed document shows. Unproven work stays described as
unverified. Never commit Apple binaries, IPSWs, vendor firmware, personal data,
device serials or API keys.

## Language and crate-import rule

1. Do not rewrite logic that a popular crate or an existing reference project
   already provides. Prefer crates.io libraries for standard formats and
   protocols: `uefi`, `android-sparse`, `lzfse_rust`, `lzma-rs`, `flate2`,
   `zip`, `plist`, `simple_asn1`, `object`, `goblin`, `gimli`, `addr2line`,
   `macos-unifiedlogs`, `ureq`, `clap`, and equivalents.
2. Import `akshaynexus/OneiOS` library crates directly as pinned Cargo git
   dependencies (MIT), for example
   `oneios-image = { git = "https://github.com/akshaynexus/OneiOS", rev = "<commit>" }`.
   The workspace exposes `oneios-image`, `oneios-imagebuild`, `oneios-tweaks`,
   `oneios-ios`, `oneios-sym`, `oneios-ksym`, `oneios-log`, `oneios-ioslog`,
   `oneios-a64`, `oneios-prelink`, `oneios-kernel`, `oneios-phone`,
   `oneios-package`, `oneios-serve`, `oneios-conf`, `oneios-json` and
   `oneios-common`. On-device Rust crates include `xh-core`, `xnuhost-abi`,
   `xnuloader`, `onebridges`, `onecamera`, `oneencoder`, `oneios-display`,
   `oneios-switches`, `xnuhost`, `oneios-gunyah` and `drm2kgsl-sys` where
   applicable.
3. Install and call existing Rust CLIs with Cargo rather than duplicating them:
   `cargo install --git https://github.com/akshaynexus/iOSPlus10 op10tool`
   (MIT; images, HFS trimming, IPSW range fetch, IM4P, UEFI helpers, NEGRONI
   boot-log decoding and `ctl`) and
   `cargo install --git https://github.com/akshaynexus/OneiOS oneios-tool`
   (symbolisation, log analysis, image/APFS tools and `phone` operations).
   The single entry point of this port is **`tools/tegutool`**: extend its
   subcommands instead of adding another host CLI. It routes to those tools and
   to this repository's existing native HakiOS log helpers; it does not
   reimplement their formats or protocols.
4. Write new code in Rust when neither crates.io nor the existing projects
   cover the need: boot/host tools, loaders, UEFI applications using the `uefi`
   crate, daemons and driver logic behind a thin C/C++ shim. Add new host
   features as `tegutool` subcommands in the same style.
5. Use C or C++ only where Rust cannot go: XNU itself, IOKit's C++ interfaces,
   patches to existing C/C++ code, and vendor ABIs. No Python in anything that
   ships or runs on the device; small host-only development scripts are fine.
6. Check every licence before copying. GPL code (including most Linux kernel
   drivers) is a hardware reference only unless the destination licence makes
   the combination compliant. Keep GPL/LGPL GPU components separate and
   licence-compliant. Credit every imported crate and reused source.

## iOSOnAnd tracker

This port's per-phone status is on the iOSOnAnd tracker at
https://hackios.appaiproxy.com/device/pixel-9a, repo `Policeman-sdk/hackios-devices-tegu`,
phone `pixel-9a` (Google Pixel 9a, `tegu`, Tensor G4).

Follow the `iosonand-tracker` skill
(`.claude/skills/iosonand-tracker/SKILL.md`; latest at
https://hackios.appaiproxy.com/SKILL.md):

- Keep `cli.mjs` outside the repo (`~/.local/share/iosonand/cli.mjs`) and read
  it completely and verify its SHA-256 before running it. Never commit it.
- The maintainer was asked once and chose **`updates = auto`** and
  **`posts = auto`**. Record this in `~/.config/iosonand/agent-prefs.json`,
  read that file before each update, and follow its current values if changed.
  After a phone boot or release that proves, breaks or changes an area, update
  the tracker as chosen and report what changed. A build or host test alone
  changes no working state.
- **Always ask the maintainer individually before uploading any image or
  video**, even when updates are automatic. Show the exact file and caption or
  text first; upload only after an explicit yes.
- Only claim what a build, log, capture or pushed document shows. A detail
  names the phone model, build, date and observed log line. Cite a public
  pushed commit or document as `--source`, never a local path. Unproven stays
  unknown or in progress.
- Never include personal data, vendor files, Apple binaries or keys. The key
  stays in `TRACKER_TOKEN` or the CLI's saved login, never in a tracked file.
- Maintainer-authored status rows are authoritative: read before writing.
- Never flash, wipe, repartition or unlock without the maintainer's explicit
  approval for that operation. The bootloader is already unlocked on this
  phone, but unlocking other units erases their data. Always ask before any
  destructive operation.

## Current bring-up focus

The approved order is: board/memory map and boot logging, screen, storage,
touch and buttons, GPU acceleration, Wi-Fi/Bluetooth, then audio. The first
image is RAM-only via `fastboot boot`; later flashing is allowed when needed,
but destructive operations always require explicit approval. The base's `main`
is upstream history;
the port's own commits live on its working branch. Keep changes small, tested
on the host where possible, and explicit about what still needs a phone boot.
