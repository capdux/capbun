// Source: bun-v1.5.0 src/sema/standalone/main.rs | Eco: standalone
//! Standalone CLI entry point (`bun-sema cli | each | baselines`).

pub enum Layout: u8 { Plain, Agent, Pretty }
pub enum TaskSize: u8 { ByCost, OneFile, Unlimited }
pub enum Incremental: u8 { Afresh, AsConfigured }
pub enum FlagError: u8 { Unknown, MissingOrInvalid }

pub struct RejectedFlag { flag: []const u8, kind: FlagError }

pub struct PlanOptions {
    task_size: TaskSize = .ByCost,
    discards_first_visits: bool = false,
    reports_only_requested_paths: bool = false,
    times_files: bool = false,
    incremental: Incremental = .AsConfigured,
}

pub struct Style {
    layout: Layout = .Pretty,
    color: bool = true,
    cwd: []const u8 = "",
    case_sensitivity: bool = true,
    github_annotations: bool = false,
    width: u32 = 80,
    show_all: bool = false,
}

pub struct CheckReport {
    is_ok: bool = true,
    case_sensitivity: bool = true,
    files_loaded: usize = 0,
    files_checked: usize = 0,
    files_reused: usize = 0,
    load_secs: f64 = 0.0,
    check_secs: f64 = 0.0,
}

pub struct CliRequest {
    cwd: []const u8 = "",
    threads: usize = 0,
    lib_dir: []const u8 = "",
    order: usize = 1,
    plan_options: PlanOptions = PlanOptions{},
    stops_like_tsc: bool = true,
    uses_typescript_wording: bool = false,
    ends_the_process: bool = true,
}

pub struct FlushGuard {
    ctx: *!? = null,
    flush_fn: *const fn (*!?),
    active: bool = true,

    ~init() {
        if (_.active) {
            _.flush_fn(_.ctx);
            _.active = false;
        }
    }
}

pub struct RunningJob { pid: i32, number: usize }

pub struct RunningJobs {
    items: []RunningJob = [],
    len: usize = 0,

    fn push(*_, job: RunningJob) {
        if (_.len == _.items.len) {
            const new_cap: usize = if (_.items.len == 0) 16 else _.items.len * 2;
            const next = unsafe { std.heap.c_allocator.alloc(RunningJob, new_cap) catch return };
            if (_.len > 0) {
                @memcpy(next[0.._.len], _.items[0.._.len]);
                unsafe { std.heap.c_allocator.free(_.items); }
            }
            _.items = next;
        }
        _.items[_.len] = job;
        _.len += 1;
    }

    fn swap_remove_pid(*_, pid: i32): usize? {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (_.items[i].pid == pid) {
                const number = _.items[i].number;
                _.len -= 1;
                if (i < _.len) _.items[i] = _.items[_.len];
                return number;
            }
        }
        return null;
    }

    ~init() {
        if (_.items.len > 0) {
            unsafe { std.heap.c_allocator.free(_.items); }
            _.items = [];
            _.len = 0;
        }
    }
}

fn has_flag(args: []const []const u8, flag: []const u8): bool {
    for (a of args) {
        if (std.mem.eql(u8, a, flag)) return true;
    }
    return false;
}

fn find_prefix(args: []const []const u8, prefix: []const u8): ([]const u8)? {
    for (a of args) {
        if (a.len >= prefix.len && std.mem.eql(u8, a[0..prefix.len], prefix)) {
            return a[prefix.len..];
        }
    }
    return null;
}

fn parse_usize_or(raw: ([]const u8)?, fallback: usize): usize {
    if (s := raw) return std.fmt.parseInt(usize, s, 10) catch fallback;
    return fallback;
}

fn parse_u32_or(raw: ([]const u8)?, fallback: u32): u32 {
    if (s := raw) return std.fmt.parseInt(u32, s, 10) catch fallback;
    return fallback;
}

pub struct StandaloneApp {
    ctx: *!? = null,
    stdio_init_fn: *const fn (*!?),
    stdio_flush_fn: *const fn (*!?),
    set_stack_size_fn: *const fn (*!?, usize),
    getenv_fn: *const fn (*!?, []const u8) ([]const u8)?,
    current_dir_fn: *const fn (*!?) []const u8,
    parse_cli_rejected_fn: *const fn (*!?, []const []const u8, []const u8) []const RejectedFlag,
    error_line_fn: *const fn (*!?, []const u8),
    check_and_format_fn: *const fn (*!?, CliRequest, Style, bool) CheckReport,
    terminal_width_fn: *const fn (*!?) u32,
    peak_memory_fn: *const fn (*!?) u64,
    run_baselines_fn: *const fn (*!?, []const []const u8) bool,
    read_stdin_line_fn: *const fn (*!?) ([]const u8)?,
    fork_fn: *const fn (*!?) i32,
    wait_any_fn: *const fn (*!?, *i32) i32,
    alarm_fn: *const fn (*!?, u32),
    chdir_and_redirect_fn: *const fn (*!?, []const u8, []const u8, usize) bool,
    write_status_file_fn: *const fn (*!?, []const u8, usize, i32),
    exit_fn: *const fn (*!?, i32),

    /// Main entry point: initializes stdio, installs RAII flush guard, configures 7 MiB stack.
    fn entry(*_, args: []const []const u8) {
        _.stdio_init_fn(_.ctx);
        const guard = FlushGuard{ ctx: _.ctx, flush_fn: _.stdio_flush_fn };
        * = guard;
        _.set_stack_size_fn(_.ctx, @as(usize, 7) << 20);
        _.run(args);
    }

    fn run(*_, args: []const []const u8) {
        if (args.len == 0) {
            _.error_line_fn(_.ctx, "usage: bun-sema cli | each | baselines");
            return;
        }
        const cmd = args[0];
        const rest = args[1..];
        if (std.mem.eql(u8, cmd, "cli")) {
            _.run_cli(args, rest);
        } else if (std.mem.eql(u8, cmd, "each")) {
            _.run_each(args);
        } else if (std.mem.eql(u8, cmd, "baselines")) {
            if (!_.run_baselines_fn(_.ctx, rest)) _.exit_fn(_.ctx, 1);
        } else {
            _.error_line_fn(_.ctx, "usage: bun-sema cli | each | baselines");
        }
    }

    fn run_cli(*_, args: []const []const u8, rest: []const []const u8) {
        const cwd = _.current_dir_fn(_.ctx);
        const rejected = _.parse_cli_rejected_fn(_.ctx, rest, cwd);
        for (item of rejected) {
            if (item.kind != .Unknown) _.error_line_fn(_.ctx, item.flag);
        }
        const lib_dir = _.getenv_fn(_.ctx, "BUN_SEMA_TS_LIB") ?? "";
        let task_size: TaskSize = .ByCost;
        if (ts := find_prefix(args, "--task-size=")) {
            if (std.mem.eql(u8, ts, "one-file")) task_size = .OneFile
            else if (std.mem.eql(u8, ts, "unlimited")) task_size = .Unlimited
            else {
                _.error_line_fn(_.ctx, ts);
                _.exit_fn(_.ctx, 1);
                return;
            }
        }
        const plan = PlanOptions{
            task_size: task_size,
            discards_first_visits: has_flag(args, "--discard-first-visits"),
            reports_only_requested_paths: has_flag(args, "--no-follow-imports"),
            times_files: has_flag(args, "--timing"),
            incremental: if (has_flag(args, "--force")) .Afresh else .AsConfigured,
        };
        const req = CliRequest{
            cwd: cwd,
            threads: parse_usize_or(find_prefix(args, "--threads="), 0),
            lib_dir: lib_dir,
            order: parse_usize_or(find_prefix(args, "--order="), 1),
            plan_options: plan,
            stops_like_tsc: !has_flag(args, "--every-stage"),
            uses_typescript_wording: false,
            ends_the_process: true,
        };
        if (req.order != 1) _.error_line_fn(_.ctx, "order");
        const layout: Layout = if (has_flag(args, "--plain")) .Plain else if (has_flag(args, "--agent")) .Agent else .Pretty;
        const style = Style{
            layout: layout,
            color: !has_flag(args, "--no-color") && !has_flag(args, "--plain") && !has_flag(args, "--agent"),
            cwd: cwd,
            case_sensitivity: true,
            github_annotations: has_flag(args, "--github"),
            width: parse_u32_or(find_prefix(args, "--width="), _.terminal_width_fn(_.ctx)),
            show_all: has_flag(args, "--all"),
        };
        const report = _.check_and_format_fn(_.ctx, req, style, plan.times_files);
        if (plan.times_files) {
            * = _.peak_memory_fn(_.ctx);
        }
        _.exit_fn(_.ctx, if (report.is_ok) 0 else 1);
    }

    fn wait_for_one(*_, running: *RunningJobs, out_dir: []const u8) {
        let status: i32 = 0;
        const pid = _.wait_any_fn(_.ctx, *status);
        if (number := running.swap_remove_pid(pid)) {
            _.write_status_file_fn(_.ctx, out_dir, number, status);
        }
    }

    fn run_each(*_, args: []const []const u8) {
        const out_dir = find_prefix(args, "--out=") ?? "";
        const jobs = parse_usize_or(find_prefix(args, "--jobs="), 8);
        const limit = parse_u32_or(find_prefix(args, "--limit="), 60);
        let running = RunningJobs{};
        let number: usize = 0;
        while (line := _.read_stdin_line_fn(_.ctx)) {
            if (running.len == jobs) _.wait_for_one(*running, out_dir);
            const pid = _.fork_fn(_.ctx);
            if (pid != 0) {
                running.push(RunningJob{ pid: pid, number: number });
                number += 1;
                continue;
            }
            if (!_.chdir_and_redirect_fn(_.ctx, line, out_dir, number)) {
                _.exit_fn(_.ctx, 127);
                return;
            }
            _.alarm_fn(_.ctx, limit);
            _.exit_fn(_.ctx, 0);
            return;
        }
        while (running.len > 0) _.wait_for_one(*running, out_dir);
    }
}
