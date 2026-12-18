# tegutool

One host-side entry point for the Pixel 9a (`tegu`) port. It is a router, not
another implementation of the underlying formats or protocols.

## Build

```sh
cargo test  --manifest-path tools/tegutool/Cargo.toml
cargo build --release --manifest-path tools/tegutool/Cargo.toml
```

The binary is `tools/tegutool/target/release/tegutool.exe` on Windows or
`tools/tegutool/target/release/tegutool` on Linux/macOS. Only `clap` is a
direct dependency.

## Commands

| Command | What it calls |
|---|---|
| `tegutool doctor` | Reports which wrapped programs and native helpers are found. |
| `tegutool boot-log` | Default **native HakiOS**: `bash tools/pull-log.sh`. Reads the last U-Boot/loader/XNU run from Android's pstore. |
| `tegutool boot-log --source usb --file AREA.bin --out logs` | `op10tool bootlog --file AREA.bin --out logs`: decode a NEGRONI boot-log area. Without `--file`, `op10tool` contacts the live UDP 5141 server at `192.168.7.2`. |
| `tegutool boot-log --source hosted -- --tail 200` | `oneios-tool phone log --tail 200`: hosted OneiOS logs. |
| `tegutool log --follow` | Native HakiOS: `python tools/usbmux-log.py` (console port 1, live over USB usbmuxd). |
| `tegutool log --follow --kernel --save run.log` | Native kernel buffer: `python tools/usbmux-log.py -k run.log`. |
| `tegutool log --transport hosted --follow` | `oneios-tool phone log --follow`: hosted OneiOS over adb. |
| `tegutool panic --fetch` | Native HakiOS: `bash tools/pull-log.sh` (the run's returned-loader/U-Boot/XNU log). |
| `tegutool panic --symbolize crash.log --kc kernel.kc` | `oneios-tool log panic crash.log --kc kernel.kc`. |
| `tegutool ctl -- ping` | `op10tool ctl ping`, unchanged passthrough. Works only when a NEGRONI-compatible USB command server is running; the first HakiOS tegu images do not provide UDP 5141. |
| `tegutool phone status` | `oneios-tool phone status` (with no subcommand, `status` is added). `stage image DIR`, `sums`, `image-check`, `log`, etc. pass through. |
| `tegutool op10tool -- HELP` | Any op10tool invocation, unchanged. Use after `--` when forwarding options that tegutool itself would otherwise consume. |
| `tegutool oneios-tool -- HELP` | Any oneios-tool invocation, unchanged. |

`--follow` is required for the native usbmux path because the existing script
is stream-only. The native usbmux protocol is HakiOS's own (Apple usbmuxd,
console port 1, kernel buffer port 5), **not** NEGRONI's UDP 5140 Ethernet
console. Likewise `ctl` is a real passthrough to op10tool, not a claim that the
NEGRONI gadget has been ported to HakiOS. The first boot uses the channels the
base already has: on-screen `-v`, returned-loader/pstore log, `klogsave`, and
usbmux.

Examples with a leading `--` are only needed when an argument could be parsed
by tegutool itself; `tegutool ctl ping` works without one.

## Environment overrides

| Variable | Meaning |
|---|---|
| `TEGUTOOL_OP10TOOL` | Path to the `op10tool` executable. Default: search `PATH`. |
| `TEGUTOOL_ONEIOS_TOOL` | Path to the `oneios-tool` executable. Default: search `PATH`. |
| `TEGUTOOL_PYTHON` | Python used for the existing native HakiOS `usbmux-log.py`. |
| `TEGUTOOL_BASH` | Bash used for existing native `pull-log.sh`. |
| `TEGUTOOL_REPO_ROOT` | Checkout root when running the binary outside the repository. |

The native pstore helper also needs `adb` on the `PATH` seen by Bash, and root
on Android to read `/sys/fs/pstore/console-ramoops-0`. Our stock shell is
unprivileged; do not report a native pstore fetch as successful until it has
actually returned a log on this phone.

## Installation status on this Windows host (2026-12-18)

The upstream tools are developed for Linux/macOS. Direct installation was
attempted with the commands from `AGENTS.md`:

* `op10tool` — upstream `cargo install --git` fails on Windows while Cargo
  updates unrelated nested submodules (path exceeds `MAX_PATH`). The sparse
  checkout then failed to compile two Unix-only syscall sites. The minimal
  local portability patch is in
  [`patches/op10tool-windows.patch`](patches/op10tool-windows.patch): Windows
  falls back to treating the raw image as fully data-backed and emulates
  positional writes. It is **not** an upstream change and was not sent
  upstream. The patched host binary was installed with
  `cargo install --path <sparse-checkout>/tools/op10tool --locked` and is used
  by `tegutool`; `tegutool ctl -- --help` and `tegutool boot-log --source usb
  -- --help` were verified through the wrapper on 2026-12-18.
* `oneios-tool` — not installed on this Windows host. Upstream
  `cargo install --git` first failed because two crates enable the x86 assembly
  backend of `sha2`, whose crate explicitly rejects Windows. A local
  experimental build removed that acceleration and added Windows fallbacks
  for process priority; it then stopped on 61 Unix-only calls in
  `oneios-image` (positional file I/O, Unix metadata/modes, symlinks, `fork`,
  `statvfs`, `futimens`). Porting that whole crate to Windows is out of scope;
  run the upstream CLI on Linux/macOS/WSL instead. `tegutool` compiles, passes
  its unit tests and routes to `oneios-tool` on Windows; the hosted path was
  not executed because the wrapped binary is absent here.

## Native-log status on this host (2026-12-18)

`tegutool doctor` finds the checkout, op10tool, the harness Python chosen by
`TEGUTOOL_PYTHON`, and Git's Bash chosen by `TEGUTOOL_BASH`. The phone is
connected and `adb` reports `ro.boot.flash.locked=0`,
`ro.boot.verifiedbootstate=orange`. No native log has been captured from a
HakiOS run on this phone yet: `adb root` is refused by the production build,
so reading pstore requires a future rooted Android or another supported path.
Nothing in this section is a claim that the port has booted.
