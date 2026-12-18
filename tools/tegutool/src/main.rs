//! tegutool: the single host-side entry point for the Pixel 9a (tegu) port.
//!
//! This is deliberately a thin router. Binary formats, logs and protocol
//! clients stay in the tools that already implement them:
//!   * `op10tool` (akshaynexus/iOSPlus10, MIT) for image work, NEGRONI boot
//!     logs and its USB command server;
//!   * `oneios-tool` (akshaynexus/OneiOS) for phone staging, hosted logs and
//!     kernel-panic symbolisation;
//!   * the tegu port's existing host tools for HakiOS's native logs.
//!
//! No transport, format decoder or protocol is reimplemented here.

use clap::{Args, Parser, Subcommand, ValueEnum};
use std::env;
use std::ffi::{OsStr, OsString};
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode, ExitStatus};

const OP10TOOL_ENV: &str = "TEGUTOOL_OP10TOOL";
const ONEIOS_TOOL_ENV: &str = "TEGUTOOL_ONEIOS_TOOL";
const PYTHON_ENV: &str = "TEGUTOOL_PYTHON";
const BASH_ENV: &str = "TEGUTOOL_BASH";
const REPO_ROOT_ENV: &str = "TEGUTOOL_REPO_ROOT";

#[derive(Parser, Debug)]
#[command(
    name = "tegutool",
    version,
    about = "One debug entry point for the Pixel 9a (tegu) iOS port",
    long_about = "One host-side entry point for the Pixel 9a (tegu) port.\n\n\
tegutool only routes to the existing tools: op10tool (iOSPlus10), oneios-tool\n\
(OneiOS), and this repository's native HakiOS log helpers. Run a command with\n\
--help for its own options. Use `tegutool op10tool -- --help` or\n\
`tegutool oneios-tool -- --help` for the complete wrapped CLIs."
)]
struct Cli {
    #[command(subcommand)]
    command: CommandKind,
}

#[derive(Subcommand, Debug)]
enum CommandKind {
    /// Capture or decode a boot log.
    ///
    /// native (default): pull HakiOS's pstore/loader log from Android with
    /// tools/pull-log.sh. usb: pass the arguments to `op10tool bootlog`
    /// (NEGRONI UDP or --file area dump). hosted: pass them to
    /// `oneios-tool phone log`.
    BootLog(BootLogArgs),

    /// Read the live console: native HakiOS usbmux by default, or OneiOS over adb.
    Log(LogArgs),

    /// Fetch the native HakiOS run log, or ask oneios-tool to symbolize panics.
    Panic(PanicArgs),

    /// Talk to op10tool's NEGRONI USB command server (UDP 5141).
    Ctl(RawArgs),

    /// Run oneios-tool's phone commands (status, log, stage image/runtime, ...).
    Phone(RawArgs),

    /// Raw passthrough to op10tool; all arguments are forwarded unchanged.
    #[command(name = "op10tool")]
    Op10Tool(RawArgs),

    /// Raw passthrough to oneios-tool; all arguments are forwarded unchanged.
    #[command(name = "oneios-tool")]
    OneIosTool(RawArgs),

    /// Show which wrapped tools and native-log helpers were found.
    Doctor,
}

#[derive(Args, Debug)]
struct RawArgs {
    #[arg(trailing_var_arg = true, allow_hyphen_values = true)]
    args: Vec<OsString>,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq, ValueEnum)]
enum BootLogSource {
    /// HakiOS native: tools/pull-log.sh (adb, root on Android needed for pstore).
    Native,
    /// NEGRONI: op10tool bootlog [options].
    Usb,
    /// Hosted OneiOS: oneios-tool phone log [options].
    Hosted,
}

#[derive(Args, Debug)]
struct BootLogArgs {
    /// Which already-existing log path to use.
    #[arg(long, value_enum, default_value_t = BootLogSource::Native)]
    source: BootLogSource,

    /// Arguments for the selected wrapped tool. Native takes none.
    #[arg(trailing_var_arg = true, allow_hyphen_values = true)]
    args: Vec<OsString>,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq, ValueEnum)]
enum LogTransport {
    /// Native HakiOS/tegu: existing tools/usbmux-log.py over usbmuxd.
    Usbmux,
    /// Hosted OneiOS: oneios-tool phone log (adb).
    Hosted,
}

#[derive(Args, Debug)]
struct LogArgs {
    /// Which wrapped console path to use.
    #[arg(long, value_enum, default_value_t = LogTransport::Usbmux)]
    transport: LogTransport,

    /// Keep streaming after the current contents (native usbmux is stream-only).
    #[arg(long)]
    follow: bool,

    /// Native usbmux only: port 5, the kernel buffer (-k), instead of the console.
    #[arg(short = 'k', long)]
    kernel: bool,

    /// Also append to this host file (usbmux positional output; OneiOS --save).
    #[arg(long, value_name = "FILE")]
    save: Option<PathBuf>,
}

#[derive(Args, Debug)]
struct PanicArgs {
    /// Fetch the last HakiOS U-Boot/loader/kernel run log via tools/pull-log.sh.
    #[arg(long, conflicts_with = "symbolize")]
    fetch: bool,

    /// Run `oneios-tool log panic` on a saved log; forward --kc/--kernel here.
    #[arg(long, conflicts_with = "fetch")]
    symbolize: bool,

    /// Arguments for `oneios-tool log panic` when --symbolize is selected.
    #[arg(trailing_var_arg = true, allow_hyphen_values = true)]
    args: Vec<OsString>,
}

fn main() -> ExitCode {
    let cli = Cli::parse();
    match run(cli) {
        Ok(code) => code,
        Err(message) => {
            eprintln!("tegutool: errore: {message}");
            ExitCode::from(1)
        }
    }
}

fn run(cli: Cli) -> Result<ExitCode, String> {
    match cli.command {
        CommandKind::Doctor => doctor(),
        CommandKind::Op10Tool(raw) => run_op10tool(raw.args),
        CommandKind::OneIosTool(raw) => run_oneios_tool(raw.args),
        CommandKind::Ctl(raw) => {
            let args = prefixed("ctl", raw.args);
            run_op10tool(args)
        }
        CommandKind::Phone(raw) => {
            let args = if raw.args.is_empty() {
                vec![OsString::from("status")]
            } else {
                raw.args
            };
            run_oneios_tool(prefixed("phone", args))
        }
        CommandKind::BootLog(args) => run_boot_log(args),
        CommandKind::Log(args) => run_log(args),
        CommandKind::Panic(args) => run_panic(args),
    }
}

fn run_boot_log(args: BootLogArgs) -> Result<ExitCode, String> {
    match args.source {
        BootLogSource::Native => {
            if !args.args.is_empty() {
                return Err(
                    "pull-log.sh non accetta argomenti; per op10tool usa --source usb e i suoi flag"
                        .into(),
                );
            }
            let root = repo_root()?;
            let bash = resolve_program("bash", BASH_ENV)?;
            run_external(
                &bash,
                vec![OsString::from("tools/pull-log.sh")],
                Some(&root),
            )
        }
        BootLogSource::Usb => {
            let mut command_args = vec![OsString::from("bootlog")];
            command_args.extend(args.args);
            run_op10tool(command_args)
        }
        BootLogSource::Hosted => {
            let mut command_args = vec![OsString::from("phone"), OsString::from("log")];
            command_args.extend(args.args);
            run_oneios_tool(command_args)
        }
    }
}

fn usbmux_args(kernel: bool, save: Option<&Path>) -> Vec<OsString> {
    let mut args = Vec::new();
    if kernel {
        args.push(OsString::from("-k"));
    }
    if let Some(path) = save {
        args.push(path.as_os_str().to_os_string());
    }
    args
}

fn oneios_log_args(follow: bool, save: Option<&Path>) -> Vec<OsString> {
    let mut args = vec![OsString::from("phone"), OsString::from("log")];
    if follow {
        args.push(OsString::from("--follow"));
    }
    if let Some(path) = save {
        args.push(OsString::from("--save"));
        args.push(path.as_os_str().to_os_string());
    }
    args
}

fn run_log(args: LogArgs) -> Result<ExitCode, String> {
    match args.transport {
        LogTransport::Usbmux => {
            if !args.follow {
                return Err(
                    "usbmux-log.py e' solo in streaming: aggiungi --follow (oppure --transport hosted per OneiOS)"
                        .into(),
                );
            }
            let root = repo_root()?;
            let python = resolve_python()?;
            let mut command_args = vec![OsString::from("tools/usbmux-log.py")];
            command_args.extend(usbmux_args(args.kernel, args.save.as_deref()));
            run_external(&python, command_args, Some(&root))
        }
        LogTransport::Hosted => {
            if args.kernel {
                return Err(
                    "--kernel e' del canale usbmux nativo; per il log iOS ospitato usa --transport hosted e gli argomenti di oneios-tool"
                        .into(),
                );
            }
            run_oneios_tool(oneios_log_args(args.follow, args.save.as_deref()))
        }
    }
}

fn run_panic(args: PanicArgs) -> Result<ExitCode, String> {
    if args.fetch {
        if !args.args.is_empty() {
            return Err(
                "panic --fetch non accetta argomenti; usa --symbolize per oneios-tool log panic"
                    .into(),
            );
        }
        let root = repo_root()?;
        let bash = resolve_program("bash", BASH_ENV)?;
        run_external(
            &bash,
            vec![OsString::from("tools/pull-log.sh")],
            Some(&root),
        )
    } else if args.symbolize {
        if args.args.is_empty() {
            return Err(
                "panic --symbolize richiede LOG e accetta --kc PATH / --kernel PATH".into(),
            );
        }
        let mut command_args = vec![OsString::from("log"), OsString::from("panic")];
        command_args.extend(args.args);
        run_oneios_tool(command_args)
    } else {
        Err(
            "specifica --fetch (log HakiOS nativo) oppure --symbolize LOG [--kc PATH | --kernel PATH]"
                .into(),
        )
    }
}

fn run_op10tool(args: Vec<OsString>) -> Result<ExitCode, String> {
    let tool = resolve_program("op10tool", OP10TOOL_ENV)?;
    run_external(&tool, args, None)
}

fn run_oneios_tool(args: Vec<OsString>) -> Result<ExitCode, String> {
    let tool = resolve_tool_executable("oneios-tool", ONEIOS_TOOL_ENV)?;
    run_external(&tool, args, None)
}

fn prefixed(first: &str, mut rest: Vec<OsString>) -> Vec<OsString> {
    let mut args = Vec::with_capacity(rest.len() + 1);
    args.push(OsString::from(first));
    args.append(&mut rest);
    args
}

fn run_external(
    program: &OsStr,
    args: Vec<OsString>,
    cwd: Option<&Path>,
) -> Result<ExitCode, String> {
    let mut command = Command::new(program);
    command.args(&args);
    if let Some(directory) = cwd {
        command.current_dir(directory);
    }
    let status = command.status().map_err(|error| {
        format!(
            "impossibile eseguire {}: {error}",
            Path::new(program).display()
        )
    })?;
    Ok(exit_code(status))
}

fn exit_code(status: ExitStatus) -> ExitCode {
    match status.code() {
        Some(0) => ExitCode::SUCCESS,
        Some(code) if (code & 0xff) != 0 => ExitCode::from((code & 0xff) as u8),
        _ => ExitCode::from(1),
    }
}

/// A wrapped CLI: environment override first, then the normal executable search.
fn resolve_program(name: &str, env_key: &str) -> Result<OsString, String> {
    if let Some(value) = env::var_os(env_key).filter(|value| !value.is_empty()) {
        return Ok(value);
    }
    if let Some(path) = find_on_path(name) {
        return Ok(path.into_os_string());
    }
    // Let Command produce the OS's normal not-found error if the search failed.
    Ok(OsString::from(name))
}

fn resolve_python() -> Result<OsString, String> {
    if let Some(value) = env::var_os(PYTHON_ENV).filter(|value| !value.is_empty()) {
        return Ok(value);
    }
    find_on_path("python3")
        .or_else(|| find_on_path("python"))
        .map(PathBuf::into_os_string)
        .ok_or_else(|| {
            format!(
                "Python non trovato nel PATH (serve a tools/usbmux-log.py; imposta {PYTHON_ENV})"
            )
        })
}

fn resolve_tool_executable(name: &str, env_key: &str) -> Result<OsString, String> {
    if let Some(value) = env::var_os(env_key).filter(|value| !value.is_empty()) {
        if Path::new(&value).is_file() {
            return Ok(value);
        }
        return Err(format!(
            "{env_key} non punta a un file: {}",
            Path::new(&value).display()
        ));
    }
    if let Some(path) = find_on_path(name) {
        return Ok(path.into_os_string());
    }
    // Let Command produce the OS's normal not-found error if the search failed.
    Ok(OsString::from(name))
}

fn find_on_path(name: &str) -> Option<PathBuf> {
    let path = env::var_os("PATH")?;
    let path_extensions: Vec<String> = if cfg!(windows) {
        env::var("PATHEXT")
            .unwrap_or_else(|_| ".COM;.EXE;.BAT;.CMD".into())
            .split(';')
            .filter(|ext| !ext.is_empty())
            .map(str::to_string)
            .collect()
    } else {
        vec![String::new()]
    };
    for directory in env::split_paths(&path) {
        if directory.as_os_str().is_empty() {
            continue;
        }
        for extension in &path_extensions {
            let candidate = directory.join(format!("{name}{extension}"));
            if candidate.is_file() {
                return Some(candidate);
            }
        }
    }
    None
}

fn is_repo_root(path: &Path) -> bool {
    path.join("tools/usbmux-log.py").is_file() && path.join("mk-first-boot.sh").is_file()
}

fn repo_root() -> Result<PathBuf, String> {
    if let Some(root) = env::var_os(REPO_ROOT_ENV).filter(|value| !value.is_empty()) {
        let root = PathBuf::from(root);
        if is_repo_root(&root) {
            return Ok(root);
        }
        return Err(format!(
            "{REPO_ROOT_ENV} non e' la radice del port (mancano tools/usbmux-log.py o mk-first-boot.sh): {}",
            root.display()
        ));
    }
    if let Ok(cwd) = env::current_dir() {
        if is_repo_root(&cwd) {
            return Ok(cwd);
        }
    }
    if let Ok(executable) = env::current_exe() {
        if let Some(root) = executable.ancestors().find(|path| is_repo_root(path)) {
            return Ok(root.to_path_buf());
        }
    }
    Err(format!(
        "radice del port non trovata: esegui dalla radice del checkout oppure imposta {REPO_ROOT_ENV}"
    ))
}

fn doctor() -> Result<ExitCode, String> {
    let mut missing = false;
    println!("tegutool doctor");
    match repo_root() {
        Ok(root) => println!("  checkout port:          {}", root.display()),
        Err(message) => {
            missing = true;
            println!("  checkout port:          ASSENTE ({message})");
        }
    }

    for (label, name, env_key) in [
        ("op10tool (iOSPlus10)", "op10tool", OP10TOOL_ENV),
        ("oneios-tool (OneiOS)", "oneios-tool", ONEIOS_TOOL_ENV),
    ] {
        let program = env::var_os(env_key)
            .filter(|value| !value.is_empty())
            .or_else(|| find_on_path(name).map(PathBuf::into_os_string));
        match program {
            Some(path) => {
                let version = version_of(&path).unwrap_or_else(|| "versione non leggibile".into());
                println!("  {label}: {} [{version}]", Path::new(&path).display());
            }
            None => {
                missing = true;
                println!("  {label}: ASSENTE (cerca {name} nel PATH o imposta {env_key})");
            }
        }
    }

    match env::var_os(PYTHON_ENV)
        .filter(|value| !value.is_empty())
        .or_else(|| find_on_path("python3").map(PathBuf::into_os_string))
        .or_else(|| find_on_path("python").map(PathBuf::into_os_string))
    {
        Some(path) => println!(
            "  log nativo usbmux:      {} + tools/usbmux-log.py",
            Path::new(&path).display()
        ),
        None => println!("  log nativo usbmux:      Python non trovato (imposta {PYTHON_ENV})"),
    }
    match env::var_os(BASH_ENV)
        .filter(|value| !value.is_empty())
        .or_else(|| find_on_path("bash").map(PathBuf::into_os_string))
    {
        Some(path) => println!(
            "  log nativo pstore:      {} + tools/pull-log.sh",
            Path::new(&path).display()
        ),
        None => println!("  log nativo pstore:      bash non trovato (imposta {BASH_ENV})"),
    }
    if missing {
        Ok(ExitCode::from(1))
    } else {
        Ok(ExitCode::SUCCESS)
    }
}

fn version_of(program: &OsStr) -> Option<String> {
    let output = Command::new(program).arg("--version").output().ok()?;
    let bytes = if output.stdout.is_empty() {
        output.stderr
    } else {
        output.stdout
    };
    let text = String::from_utf8_lossy(&bytes);
    let line = text.lines().next()?.trim();
    if line.is_empty() {
        None
    } else {
        Some(line.to_string())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn ctl_is_raw_passthrough() {
        let cli = Cli::try_parse_from(["tegutool", "ctl", "ping"]).unwrap();
        match cli.command {
            CommandKind::Ctl(raw) => assert_eq!(raw.args, vec![OsString::from("ping")]),
            other => panic!("unexpected command: {other:?}"),
        }
    }

    #[test]
    fn bootlog_usb_forwards_op10tool_flags() {
        let cli = Cli::try_parse_from([
            "tegutool", "boot-log", "--source", "usb", "--file", "area.bin", "--out", "logs",
        ])
        .unwrap();
        match cli.command {
            CommandKind::BootLog(args) => {
                assert_eq!(args.source, BootLogSource::Usb);
                assert_eq!(
                    args.args,
                    vec![
                        OsString::from("--file"),
                        OsString::from("area.bin"),
                        OsString::from("--out"),
                        OsString::from("logs")
                    ]
                );
            }
            other => panic!("unexpected command: {other:?}"),
        }
    }

    #[test]
    fn bootlog_defaults_to_native() {
        let cli = Cli::try_parse_from(["tegutool", "boot-log"]).unwrap();
        match cli.command {
            CommandKind::BootLog(args) => {
                assert_eq!(args.source, BootLogSource::Native);
                assert!(args.args.is_empty());
            }
            other => panic!("unexpected command: {other:?}"),
        }
    }

    #[test]
    fn log_hosted_follow_save() {
        let cli = Cli::try_parse_from([
            "tegutool",
            "log",
            "--transport",
            "hosted",
            "--follow",
            "--save",
            "hosted.log",
        ])
        .unwrap();
        match cli.command {
            CommandKind::Log(args) => {
                assert_eq!(args.transport, LogTransport::Hosted);
                assert!(args.follow);
                assert_eq!(
                    oneios_log_args(args.follow, args.save.as_deref()),
                    vec![
                        OsString::from("phone"),
                        OsString::from("log"),
                        OsString::from("--follow"),
                        OsString::from("--save"),
                        OsString::from("hosted.log"),
                    ]
                );
            }
            other => panic!("unexpected command: {other:?}"),
        }
    }

    #[test]
    fn usbmux_kernel_and_output_map_to_existing_script() {
        let args = usbmux_args(true, Some(Path::new("native.log")));
        assert_eq!(
            args,
            vec![OsString::from("-k"), OsString::from("native.log")]
        );
        assert!(usbmux_args(false, None).is_empty());
    }

    #[test]
    fn panic_symbolize_forwards_to_oneios_log_panic() {
        let cli = Cli::try_parse_from([
            "tegutool",
            "panic",
            "--symbolize",
            "crash.log",
            "--kc",
            "kernel.kc",
        ])
        .unwrap();
        match cli.command {
            CommandKind::Panic(args) => {
                assert!(args.symbolize);
                assert_eq!(
                    args.args,
                    vec![
                        OsString::from("crash.log"),
                        OsString::from("--kc"),
                        OsString::from("kernel.kc")
                    ]
                );
            }
            other => panic!("unexpected command: {other:?}"),
        }
    }

    #[test]
    fn raw_oneios_preserves_hyphen_flags() {
        let cli =
            Cli::try_parse_from(["tegutool", "oneios-tool", "phone", "log", "--follow"]).unwrap();
        match cli.command {
            CommandKind::OneIosTool(raw) => {
                assert_eq!(
                    raw.args,
                    vec![
                        OsString::from("phone"),
                        OsString::from("log"),
                        OsString::from("--follow")
                    ]
                );
            }
            other => panic!("unexpected command: {other:?}"),
        }
    }

    #[test]
    fn prefix_keeps_argument_order() {
        let got = prefixed(
            "ctl",
            vec![
                OsString::from("ping"),
                OsString::from("--host"),
                OsString::from("127.0.0.1"),
            ],
        );
        assert_eq!(got[0], OsString::from("ctl"));
        assert_eq!(got[1], OsString::from("ping"));
        assert_eq!(got[2], OsString::from("--host"));
    }
}
