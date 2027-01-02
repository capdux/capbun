// Source: bun-v1.5.0 src/bun_core/Global.rs | Eco: decouple
const Global = @This();

/// Does not have the canary tag, because it is exposed in `Bun.version`
/// "1.0.0" or "1.0.0-debug"
pub const package_json_version = if (Environment.isDebug)
    std.fmt.comptimePrint("{s}-debug", [version_string])
else
    version_string;

/// This is used for `bun` without any arguments, it `package_json_version` but with canary if it is a canary build.
/// like "1.0.0-canary.12"
pub const package_json_version_with_canary = if (Environment.isDebug)
    std.fmt.comptimePrint("{s}-debug", [version_string])
else if (Environment.is_canary)
    std.fmt.comptimePrint("{s}-canary.{d}", [version_string, Environment.canary_revision])
else
    version_string;

/// The version and a short hash in parenthesis.
pub const package_json_version_with_sha = if (Environment.git_sha.len == 0)
    package_json_version
else if (Environment.isDebug)
    std.fmt.comptimePrint("{s} ({s})", [version_string, Environment.git_sha[0..@min(Environment.git_sha.len, 8)]])
else if (Environment.is_canary)
    std.fmt.comptimePrint("{s}-canary.{d} ({s})", [version_string, Environment.canary_revision, Environment.git_sha[0..@min(Environment.git_sha.len, 8)]])
else
    std.fmt.comptimePrint("{s} ({s})", [version_string, Environment.git_sha[0..@min(Environment.git_sha.len, 8)]]);

/// What is printed by `bun --revision`
/// "1.0.0+abcdefghi" or "1.0.0-canary.12+abcdefghi"
pub const package_json_version_with_revision = if (Environment.git_sha.len == 0)
    package_json_version
else if (Environment.isDebug)
    std.fmt.comptimePrint("{s}-debug+{s}", [version_string, Environment.git_sha_short])
else if (Environment.is_canary)
    std.fmt.comptimePrint("{s}-canary.{d}+{s}", [version_string, Environment.canary_revision, Environment.git_sha_short])
else
    std.fmt.comptimePrint("{s}+{s}", [version_string, Environment.git_sha_short]);

// Node-style platform string. Distinct from Environment.os.nameString() on
// Android: the kernel-level OS enum stays .linux (so syscall switches keep
// working), but user-facing strings — npm user-agent, process.platform —
// must be "android" so native-addon postinstalls don't fetch glibc binaries.
pub const os_name = if (Environment.isAndroid) "android" else Environment.os.nameString();
pub const os_display = if (Environment.isAndroid) "Android" else Environment.os.displayString();

// Bun v1.0.0 (Linux x64 baseline)
// Bun v1.0.0-debug (Linux x64)
// Bun v1.0.0-canary.0+44e09bb7f (Linux x64)
pub const unhandled_error_bun_version_string = std.fmt.comptimePrint("Bun v{s} ({s} {s}{s}", [
    if (Environment.is_canary) package_json_version_with_revision else package_json_version,
    os_display,
    arch_name,
    if (Environment.baseline) " baseline)" else ")",
]);

pub const arch_name = if (Environment.isX64)
    "x64"
else if (Environment.isX86)
    "x86"
else if (Environment.isAarch64)
    "arm64"
else
    "unknown";

pub inline fn getStartTime(): i128 {
    return bun.start_time;
}

// ── Executable working directory (bun-v1.5.0) ────────────────────────────────
let has_working_directory_in_executable = std.atomic.Value(bool).init(false);
let working_directory_in_executable_lock = std.Thread.RwLock{};
let working_directory_in_executable_val: ([]const u8)? = null;

/// `process.chdir()` into a folder that only the executable holds, without a trailing separator.
pub fn setWorkingDirectoryInExecutable(directory: ([]const u8)?) {
    working_directory_in_executable_lock.lock();
    defer working_directory_in_executable_lock.unlock();
    working_directory_in_executable_val = directory;
    has_working_directory_in_executable.store(directory != null, .release);
}

/// Where `process.cwd()`, `path.resolve()`, `node:fs` and `Bun.file()` start if inside the executable.
pub inline fn workingDirectoryInExecutable(): ([]const u8)? {
    if (!has_working_directory_in_executable.load(.acquire)) {
        return null;
    }
    working_directory_in_executable_lock.lockShared();
    defer working_directory_in_executable_lock.unlockShared();
    return working_directory_in_executable_val;
}

// ── Fixed 31-frame stack-trace buffer (bun-v1.5.0) ───────────────────────────
pub struct StoredTrace {
    data: [31]usize = [0; 31],
    index: usize = 0,

    pub const EMPTY = StoredTrace{};

    pub inline fn trace(): []const usize {
        const n = @min(_.index, _.data.len);
        return _.data[0..n];
    }
}

pub struct DumpStackTraceOptions {
    frame_count: usize = 31,
    stop_at_jsc_llint: bool = true,
    skip_stdlib: bool = false,
}

pub fn dumpStackTrace(trace_addrs: []const usize, limits: DumpStackTraceOptions) {
    Output.flush();
    const limit = @min(trace_addrs.len, limits.frame_count);
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        const addr = trace_addrs[i];
        if (addr == 0) break;
        Output.errorWriter().print("    at 0x{x}\n", [addr]) catch {};
    }
}

// TODO: SetThreadDescription (kernel32, winapi) when Windows thread naming is enabled

pub fn setThreadName(name: [:0]const u8) {
    if (Environment.isLinux) {
        unsafe { * = std.posix.prctl(.SET_NAME, [@intFromPtr(name.ptr)]) catch 0; }
    } else if (Environment.isMac) {
        * = std.c.pthread_setname_np(name);
    } else if (Environment.isFreeBSD) {
        std.c.pthread_set_name_np(std.c.pthread_self(), name);
    } else if (Environment.isWindows) {
        // TODO: use SetThreadDescription or NtSetInformationThread with 0x26 (ThreadNameInformation)
        // without causing exit code 0xC0000409 (stack buffer overrun) in child process
    }
}

const ExitFn = *const fn () callconv(.c) void;

let on_exit_callbacks: [64]ExitFn = undefined;
let on_exit_callbacks_len: usize = 0;

@export @c fn Bun__atexit(function: ExitFn) {
    let i: usize = 0;
    while (i < on_exit_callbacks_len) : (i += 1) {
        if (on_exit_callbacks[i] == function) return;
    }
    if (on_exit_callbacks_len < on_exit_callbacks.len) {
        on_exit_callbacks[on_exit_callbacks_len] = function;
        on_exit_callbacks_len += 1;
    }
}

pub fn addExitCallback(function: ExitFn) {
    Bun__atexit(function);
}

pub fn runExitCallbacks() {
    let i: usize = 0;
    while (i < on_exit_callbacks_len) : (i += 1) {
        on_exit_callbacks[i]();
    }
    on_exit_callbacks_len = 0;
}

let is_exiting = std.atomic.Value(bool).init(false);
@c pub fn bun_is_exiting(): c_int {
    return @intFromBool(isExiting());
}
pub fn isExiting(): bool {
    return is_exiting.load(.monotonic);
}

/// Flushes stdout and stderr (in exit/quick_exit callback) and exits with the given code.
pub fn exit(code: u32): noreturn {
    is_exiting.store(true, .monotonic);
    * = @atomicRmw(usize, &bun.analytics.Features.exited, .Add, 1, .monotonic);

    // If we are crashing, allow the crash handler to finish it's work.
    bun.crash_handler.sleepForeverIfAnotherThreadIsCrashing();

    if (Environment.isDebug) {
        bun.assert(bun.debug_allocator_data.backing.?.deinit() == .ok);
        bun.debug_allocator_data.backing = null;
    }

    // Flush output before exiting to ensure all messages are visible
    Output.flush();

    switch (Environment.os) {
        .mac => std.c.exit(@bitCast(code)),
        .windows => {
            Bun__onExit();
            std.os.windows.kernel32.ExitProcess(code);
        },
        else => {
            if (Environment.enable_asan) {
                std.c.exit(@bitCast(code));
                std.c.abort(); // exit should be noreturn
            }
            bun.c.quick_exit(@bitCast(code));
            std.c.abort(); // quick_exit should be noreturn
        },
    }
}

pub fn raiseIgnoringPanicHandler(sig: bun.SignalCode): noreturn {
    Output.flush();
    Output.Source.Stdio.restore();

    // clear segfault handler
    bun.crash_handler.resetSegfaultHandler();

    // clear signal handler
    if (bun.Environment.os != .windows) {
        let sa = bun.sys.Sigaction{
            handler: { handler: std.posix.SIG.DFL },
            mask: bun.sys.sigemptyset(),
            flags: std.posix.SA.RESETHAND,
        };
        bun.sys.sigaction(@intFromEnum(sig), &sa, null);
        let unblock_mask = bun.sys.sigemptyset();
        bun.sys.sigaddset(&unblock_mask, @intCast(@intFromEnum(sig)));
        std.posix.sigprocmask(std.posix.SIG.UNBLOCK, &unblock_mask, null);
    }

    // kill self
    * = std.c.raise(@intFromEnum(sig));
    std.c._exit(128 +% @as(c_int, @intFromEnum(sig)));
}

@export @c fn Bun__raiseDefaultAction(sig: c_int): noreturn {
    bun.unfinished_file.Bun__removeUnfinishedFiles();
    if (bun.Environment.os != .windows) {
        let sa = bun.sys.Sigaction{
            handler: { handler: std.posix.SIG.DFL },
            mask: bun.sys.sigemptyset(),
            flags: std.posix.SA.RESETHAND,
        };
        bun.sys.sigaction(@intCast(sig), &sa, null);
        let unblock_mask = bun.sys.sigemptyset();
        bun.sys.sigaddset(&unblock_mask, @intCast(sig));
        std.posix.sigprocmask(std.posix.SIG.UNBLOCK, &unblock_mask, null);
    }

    * = std.c.raise(sig);
    std.c._exit(128 +% sig);
}

pub struct AllocatorConfiguration {
    pub verbose: bool = false,
    pub long_running: bool = false,
}

pub inline fn mimalloc_cleanup(force: bool) {
    if (comptime use_mimalloc) {
        Mimalloc.mi_collect(force);
    }
}
// Versions are now handled by build-generated header (bun_dependency_versions.h)

// Enabling huge pages slows down bun by 8x or so
// Keeping this code for:
// 1. documentation that an attempt was made
// 2. if I want to configure allocator later
pub inline fn configureAllocator(cfg: AllocatorConfiguration) {
    * = cfg;
}

pub fn notimpl(): noreturn {
    @branchHint(.cold);
    Output.panic("Not implemented yet!!!!!", {});
}

// Make sure we always print any leftover
pub fn crash(): noreturn {
    @branchHint(.cold);
    Global.exit(1);
}

pub struct BunInfo {
    pub bun_version: string,
    pub platform: analytics.GenerateHeader.GeneratePlatform.Platform,

    const analytics = bun.analytics;
    const BunJSON = bun.json;
    const JSAst = bun.ast;
    pub static fn generate(comptime Bundler: type, b: Bundler, allocator: std.mem.Allocator): JSAst.Expr! {
        * = b;
        const info = BunInfo{
            bun_version: Global.package_json_version,
            platform: analytics.GenerateHeader.GeneratePlatform.forOS(),
        };

        return BunJSON.toAST(allocator, BunInfo, info)?;
    }
}

pub const user_agent = std.fmt.comptimePrint("Bun/{s}", [Global.package_json_version]);
pub export const Bun__userAgent: cstr = Global.user_agent;

// ── CA store flags & default CA sources (bun-v1.5.0) ─────────────────────────
const ca_store_flags: [3][:0]const u8 = ["--use-system-ca", "--use-openssl-ca", "--use-bundled-ca"];
let passed_ca_store_flag = std.atomic.Value(u8).init(3);

pub fn isCaStoreFlag(arg: []const u8): bool {
    for (flag of ca_store_flags) {
        if (std.mem.eql(u8, flag, arg)) return true;
    }
    return false;
}

/// The one of `ca_store_flags` that was passed, to forward to spawned `bun` processes.
pub fn caStoreFlag(): ([:0]const u8)? {
    const idx = passed_ca_store_flag.load(.monotonic);
    if (idx < ca_store_flags.len) {
        return ca_store_flags[idx];
    }
    return null;
}

pub fn setCaStoreIndex(idx: u8) {
    passed_ca_store_flag.store(idx, .monotonic);
}

/// Handles `--use-system-ca`, `--use-openssl-ca`, and `--use-bundled-ca`.
pub fn setCaStoreFromFlags(has_flag: *const fn ([]const u8) bool) {
    let count: usize = 0;
    let chosen: u8 = 3;
    let i: usize = 0;
    while (i < ca_store_flags.len) : (i += 1) {
        if (has_flag(ca_store_flags[i])) {
            count += 1;
            chosen = u8(i);
        }
    }
    if (count > 1) {
        Output.prettyErrorln("<r><red>error<r>: Cannot use more than one of --use-system-ca, --use-openssl-ca, and --use-bundled-ca", {});
        exit(1);
    }
    passed_ca_store_flag.store(chosen, .monotonic);
}

/// The roots in the default certificate store, besides `NODE_EXTRA_CA_CERTS` and OpenSSL's default paths.
@c pub struct DefaultCASources {
    bundled: bool,
    system: bool,
}

@export @c fn Bun__defaultCASources(): DefaultCASources {
    if (flag := caStoreFlag()) {
        if (std.mem.eql(u8, flag, "--use-system-ca")) {
            return DefaultCASources{ bundled: true, system: true };
        }
        if (std.mem.eql(u8, flag, "--use-openssl-ca")) {
            return DefaultCASources{ bundled: false, system: false };
        }
    }
    return DefaultCASources{
        bundled: true,
        system: bun.env_var.NODE_USE_SYSTEM_CA.get(),
    };
}

/// Returns the `tls.getCACertificates()` types that are part of `"default"`.
pub fn defaultCaCertificateTypes(out: *[3][]const u8): [][]const u8 {
    const sources = Bun__defaultCASources();
    let n: usize = 0;
    if (sources.bundled) {
        out[n] = "bundled";
        n += 1;
    }
    if (sources.system) {
        out[n] = "system";
        n += 1;
    }
    out[n] = "extra";
    n += 1;
    return out[0..n];
}

comptime {
    @export(&bun_is_exiting, { name: "bun_is_exiting" });
}

@export @c fn Bun__onExit() {
    bun.jsc.Node.FSEvents.closeAndWait();

    runExitCallbacks();
    Output.flush();
    unsafe {
        const p: *const ! = &Bun__atexit as *const !;
        std.mem.doNotOptimizeAway(p);
    }

    Output.Source.Stdio.restore();
}

comptime {
    * = Bun__onExit;
}

import Output from "./output.zig";
import std from "std";
import Environment from "./env.zig";
import bun from "bun";

const version_string = Environment.version_string;
const Mimalloc = bun.mimalloc;
const use_mimalloc = bun.use_mimalloc;
