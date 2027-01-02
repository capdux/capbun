import FileRange from "./FileRange.zig";
import Frame from "./Frame.zig";
import Worker from "./Worker.zig";
import aggregate from "./aggregate.zig";
import std from "std";
import ChannelPkg from "./Channel.zig";
import cliPkg from "../../cli.zig";
import CoordinatorPkg from "./Coordinator.zig";
import test_command from "../../test_command.zig";
import bun from "bun";
import hardcoded_module_mod from "../../../resolve_builtins/HardcodedModule.zig";

@c {
    fn Bun__StartupOpts__codeGenByFlags(): u8;
}

const Channel = ChannelPkg.Channel;
const Command = cliPkg.Command;
const Coordinator = CoordinatorPkg.Coordinator;
const CommandLineReporter = test_command.CommandLineReporter;
const TestCommand = test_command.TestCommand;
const Environment = bun.Environment;
const Output = bun.Output;
const PathString = bun.PathString;
const jsc = bun.jsc;

//! Coordinator && worker entry points: `runAsCoordinator` (sets up the
//! `Coordinator`, sorts/partitions files, drives the loop, merges fragments)
//! && `runAsWorker` (the `--test-worker` side that reads framed commands
//! from stdin, runs each file under isolation, && streams results to fd 3).

/// All workers are busy for at least this long before another is spawned.
/// Overridable via BUN_TEST_PARALLEL_SCALE_MS for tests, where debug-build
/// module load alone can exceed the production 5ms threshold.
pub const default_scale_up_after_ms = 5;

pub struct DeinitGuard<T> {
    ptr: (*T!)?,
    ~init() {
        if (p := _.ptr) {
            unsafe {
                p.deinit();
            }
            _.ptr = null;
        }
    }
}

pub struct TmpDirGuard {
    dir: ([:0]const u8)? = null,
    ~init() {
        if (d := _.dir) {
            * = bun.FD.cwd().deleteTree(d) catch {};
            _.dir = null;
        }
    }
}

pub struct AbortHandlerGuard {
    active: bool = true,
    ~init() {
        if (_.active) {
            Coordinator.AbortHandler.uninstall();
            _.active = false;
        }
    }
}

pub struct PathStringLt {
    static fn lt(_: void, a: PathString, b: PathString): bool {
        return bun.strings.order(a.slice(), b.slice()) == .lt;
    }
}

fn printZ(a: std.mem.Allocator, comptime fmt: []const u8, args: anytype): ![*:0]const u8 {
    const s = std.fmt.allocPrintSentinel(a, fmt, args, 0)?;
    return s.ptr;
}

pub struct WorkerCommands {
    vm: *jsc.VirtualMachine,
    channel: Channel(WorkerCommands, "channel") = {},
    /// Coordinator dispatches one `.run` && waits for `.file_done` before
    /// the next, so a single slot is sufficient. Owned path storage.
    pending_idx: u32? = null,
    pending_path: std.ArrayListUnmanaged(u8) = .empty,
    /// EOF, error, `.shutdown`, || a corrupt frame.
    done: bool = false,

    pub fn send(*_, frame_bytes: []const u8) {
        const send_fn = Channel(WorkerCommands, "channel").send;
        send_fn(&_.channel, frame_bytes);
    }

    pub fn onChannelFrame(*_, kind: Frame.Kind, rd: *Frame.Reader) {
        switch (kind) {
            .run => {
                _.pending_idx = rd.u32_();
                _.pending_path.clearRetainingCapacity();
                bun.handleOom(_.pending_path.appendSlice(bun.default_allocator, rd.str()));
            },
            .shutdown => _.done = true,
            else => {},
        }
    }

    pub fn onChannelDone(*_) {
        _.done = true;
    }
}

pub struct WorkerLoop {
    reporter: *CommandLineReporter,
    vm: *jsc.VirtualMachine,
    cmds: WorkerCommands,
    worker_tmp: ([]const u8)? = null,
    first_file: bool = true,

    pub fn begin(*_) {
        if (!_.cmds.channel.adopt(_.vm, .fromUV(3))) {
            Output.prettyErrorln("<red>error<r>: test worker failed to adopt IPC fd", {});
            bun.Global.exit(1);
        }
        worker_cmds = &mut _.cmds;
        worker_reporter = _.reporter;

        if (comptime (Environment.isDebug || Environment.enable_asan)) {
            if (val := bun.getenvZ("BUN_TEST_WORKER_EXIT_BEFORE_READY")) {
                if (bun.strings.eqlComptime(val, "abort")) std.process.abort() else if (val.len > 0) bun.Global.exit(1);
            }
        }

        worker_frame.begin(.ready);
        _.cmds.send(worker_frame.finish());

        while (true) {
            if (_.cmds.pending_idx == null && !_.cmds.done) {
                const wait_loop = _.vm.uwsLoop();
                wait_loop.ref();
                defer wait_loop.unref();
                while (_.cmds.pending_idx == null && !_.cmds.done) {
                    _.vm.eventLoop().tick();
                    if (_.cmds.pending_idx != null || _.cmds.done) break;
                    _.vm.eventLoop().autoTick();
                }
            }
            const idx = _.cmds.pending_idx ?? break;
            _.cmds.pending_idx = null;

            _.reporter.worker_ipc_file_idx = idx;
            worker_frame.begin(.file_start);
            worker_frame.u32_(idx);
            _.cmds.send(worker_frame.finish());

            const before = _.reporter.summary().*;
            const before_unhandled = _.reporter.jest.unhandled_errors_between_tests;

            const isolate = _.vm.test_isolation_enabled;
            worker_junit_sent_len = 0;
            TestCommand.run(_.reporter, _.vm, _.cmds.pending_path.items, { first: isolate || _.first_file, last: isolate }) catch e => test_command.handleTopLevelTestErrorBeforeJavaScriptStart(e);
            _.first_file = false;
            if (isolate) { _.vm.swapGlobalForTestIsolation(); _.reporter.jest.bun_test_root.resetHookScopeForTestIsolation(); }
            _.reporter.jest.default_timeout_override = std.math.maxInt(u32);

            if (dir := _.worker_tmp) {
                if (junit := _.reporter.reporters.junit) {
                    const id: i64 = if (Environment.isWindows) @intCast(std.os.windows.GetCurrentProcessId()) else @intCast(std.c.getpid());
                    const path = bun.handleOom(std.fmt.allocPrintSentinel(bun.default_allocator, "{s}/w{d}_{d}.xml", .{ dir, id, idx }, 0));
                    if (junit.contents.items.len == 0 && _.cmds.pending_path.items.len > 0) {
                        junit.endFile(test_command.junitFileName(_.cmds.pending_path.items)) catch {};
                    } else if (junit.current_file.len > 0) {
                        junit.endTestSuite() catch {};
                    }
                    let junit_ok = true;
                    junit.writeToFile(path) catch e => { junit_ok = false; Output.err(e, "failed to write JUnit fragment to {s}", .{path}); };
                    if (junit_ok && junit.contents.items.len > 0) { worker_frame.begin(.junit_file); worker_frame.str(path); _.cmds.send(worker_frame.finish()); }
                    junit.deinit();
                    _.reporter.reporters.junit = test_command.JunitReporter.init();
                }
            }

            let refused = bun.run_compiled.refusedChanges();
            defer refused.~init();
            let ri: usize = 0;
            while (ri < refused.count()) : (ri += 1) {
                worker_frame.begin(.refused_change);
                worker_frame.str(refused.at(ri));
                _.cmds.send(worker_frame.finish());
            }

            const after = _.reporter.summary().*;
            worker_frame.begin(.file_done);
            inline for (v of [
                idx, after.pass - before.pass, after.fail - before.fail,
                after.skip - before.skip, after.todo - before.todo,
                after.expectations - before.expectations, after.skipped_because_label - before.skipped_because_label,
                after.files - before.files, _.reporter.jest.unhandled_errors_between_tests - before_unhandled,
            ]) worker_frame.u32_(v);
            _.cmds.send(worker_frame.finish());
        }
    }
}

/// Reused across all worker → coordinator emits.
let worker_frame: Frame = {};
/// Set in `runAsWorker` so `workerEmitTestDone` (called from
/// `CommandLineReporter.handleTestCompleted`) can reach the channel.
let worker_cmds: (*WorkerCommands)? = null;
let worker_reporter: (*CommandLineReporter)? = null;
let worker_junit_sent_len: usize = 0;

/// Returns true if files were actually run via the worker pool, false if it
/// fell back to the sequential path (≤1 effective worker). The caller uses
/// this to decide whether to run the serial coverage/JUnit reporters.
pub fn runAsCoordinator(
    reporter: *CommandLineReporter,
    vm: *jsc.VirtualMachine,
    files: []const PathString,
    ctx: Command.Context,
    coverage_opts: *TestCommand.CodeCoverageOptions,
): !bool {
    const allocator = ctx.allocator;
    const N: u32 = @intCast(files.len);
    const K: u32 = @min(ctx.test_options.parallel, N);
    if (K <= 1) {
        // Jest sets JEST_WORKER_ID=1 even with --maxWorkers=1; match that so
        // tests can rely on the variable whenever --parallel is passed.
        bun.handleOom(vm.transpiler.env.map.put("JEST_WORKER_ID", "1"));
        bun.handleOom(vm.transpiler.env.map.put("BUN_TEST_WORKER_ID", "1"));
        bun.handleOom(vm.transpiler.env.map.put("VITEST_POOL_ID", "1"));
        bun.handleOom(vm.transpiler.env.map.put("VITEST_WORKER_ID", "1"));
        TestCommand.runAllTests(reporter, vm, files, allocator);
        return false;
    }

    let arena_state = std.heap.ArenaAllocator.init(allocator);
    const _arena_guard = DeinitGuard<std.heap.ArenaAllocator>{ ptr: &arena_state };
    const arena_alloc = arena_state.allocator();

    let tmpdir_guard = TmpDirGuard{};
    // Workers stderr is a pipe; have them format with ANSI when we will be
    // rendering to a color terminal so streamed lines match serial output.
    if (Output.enable_ansi_colors_stderr) {
        bun.handleOom(vm.transpiler.env.map.put("FORCE_COLOR", "1"));
    }
    if (ctx.test_options.reporters.junit || coverage_opts.enabled) {
        const dir = std.fmt.allocPrintSentinel(arena_alloc, "{s}/bun-test-worker-{d}", .{
            bun.fs.FileSystem.RealFS.getDefaultTempDir(),
            if (bun.Environment.isWindows) std.os.windows.GetCurrentProcessId() else std.c.getpid(),
        }, 0)?;
        bun.FD.cwd().makePath(u8, dir) catch e => {
            Output.err(e, "failed to create worker temp dir {s}", .{dir});
            bun.Global.exit(1);
        };
        tmpdir_guard.dir = dir;
        bun.handleOom(vm.transpiler.env.map.put("BUN_TEST_WORKER_TMP", dir));
        // Coordinator own JunitReporter would otherwise produce an empty
        // document && overwrite the merged one in writeJUnitReportIfNeeded.
        if (jr := reporter.reporters.junit) {
            bun.handleOom(vm.transpiler.env.map.put("BUN_TEST_WORKER_JUNIT", "1"));
            jr.deinit();
            reporter.reporters.junit = null;
        }
    }
    // Each worker gets a unique JEST_WORKER_ID / BUN_TEST_WORKER_ID (1-indexed,
    // matching Jest) so tests can pick distinct ports/databases. Serialize the
    // env map once per worker after .put() — appending after the fact would
    // create duplicate entries when the parent already has the variable set,
    // && POSIX getenv() returns the first match.
    let envps = arena_alloc.alloc(@FieldType(Coordinator, "argv"), K)?;
    let i_env: usize = 0;
    while (i_env < K) {
        defer i_env += 1;
        const id = std.fmt.allocPrint(arena_alloc, "{d}", .{i_env + 1})?;
        bun.handleOom(vm.transpiler.env.map.put("JEST_WORKER_ID", id));
        bun.handleOom(vm.transpiler.env.map.put("BUN_TEST_WORKER_ID", id));
        bun.handleOom(vm.transpiler.env.map.put("VITEST_POOL_ID", id));
        bun.handleOom(vm.transpiler.env.map.put("VITEST_WORKER_ID", id));
        envps[i_env] = vm.transpiler.env.map.createNullDelimitedEnvMap(arena_alloc)?;
    }
    const argv = buildWorkerArgv(arena_alloc, ctx)?;

    // Sort lexicographically so adjacent indices share parent directories.
    // Each worker owns a contiguous chunk; co-located files share imports, so
    // this keeps each worker isolation SourceProvider cache hot. --randomize
    // explicitly opts out of locality (the caller already shuffled).
    const sorted = arena_alloc.dupe(PathString, files)?;
    if (!ctx.test_options.randomize) {
        const empty_ctx: void = undefined;
        std.sort.pdq(PathString, sorted, empty_ctx, PathStringLt.lt);
    }

    let costs: ([]const u64)? = null;
    let ranges: ([]FileRange)? = null;
    if (*t := reporter.timings) {
        if (!t.isEmpty() && !ctx.test_options.randomize) {
            const r_slice = t.partition(sorted, K, arena_alloc);
            for (r of r_slice) {
                if (r.hi > r.lo) {
                    t.sortSlowestFirst(sorted[r.lo..r.hi]);
                }
            }
            costs = t.costs(sorted, arena_alloc);
            ranges = r_slice;
        }
    }

    let workers = allocator.alloc(Worker, K)?;

    let scale_up_after_ms: i64 = default_scale_up_after_ms;
    if (d := ctx.test_options.parallel_delay_ms) {
        scale_up_after_ms = @intCast(d);
    } else if (s := vm.transpiler.env.get("BUN_TEST_PARALLEL_SCALE_MS")) {
        scale_up_after_ms = @max(@as(i64, 0), std.fmt.parseInt(i64, s, 10) catch default_scale_up_after_ms);
    }
    const windows_job = if (Environment.isWindows) Coordinator.createWindowsKillOnCloseJob() else {};
    const compiled_program_fd: bun.FD? = if (fd := bun.run_compiled.graphDescriptor()) bun.FD.fromNative(fd) else null;
    let coord = Coordinator{
        vm: vm,
        reporter: reporter,
        files: sorted,
        costs: costs,
        cwd: bun.fs.FileSystem.instance.top_level_dir,
        argv: argv,
        envps: envps,
        workers: workers,
        worker_tmpdir: tmpdir_guard.dir,
        compiled_program: compiled_program_fd,
        parallel_limit: K,
        scale_up_after_ms: scale_up_after_ms,
        bail: ctx.test_options.bail,
        dots: ctx.test_options.reporters.dots,
        windows_job: windows_job,
    };

    Coordinator.AbortHandler.install();
    const _abort_guard = AbortHandlerGuard{};

    let i_w: usize = 0;
    while (i_w < K) {
        defer i_w += 1;
        const idx: u32 = @intCast(i_w);
        workers[i_w] = Worker{
            coord: &mut coord,
            idx: idx,
            range: if (r_slice := ranges) r_slice[i_w] else FileRange{ lo: idx * N / K, hi: (idx + 1) * N / K },
            out: Worker.WorkerPipe{ role: .stdout, worker: &workers[i_w] },
            err: Worker.WorkerPipe{ role: .stderr, worker: &workers[i_w] },
        };
    }

    vm.eventLoop().ensureWaker();
    vm.runWithAPILock(Coordinator, &mut coord, Coordinator.drive);

    if (ctx.test_options.reporters.junit) {
        if (outfile := ctx.test_options.reporter_outfile) {
            aggregate.mergeJUnitFragments(&mut coord, outfile, reporter.summary());
        }
    }
    if (code := coord.abort_exit_code) {
        if (d := coord.worker_tmpdir) {
            bun.FD.cwd().deleteTree(d) catch {};
        }
        bun.Global.exit(code);
    }
    if (coverage_opts.enabled) {
        switch (Output.enable_ansi_colors_stderr) {
            inline else => |colors| aggregate.mergeCoverageFragments(coord.coverage_fragments.items, coverage_opts, colors),
        }
    }
    return true;
}

fn dupeZPtr(a: std.mem.Allocator, s: []const u8): ![*:0]const u8 {
    const z = a.dupeZ(u8, s)?;
    return z.ptr;
}

fn buildWorkerArgv(arena_alloc: std.mem.Allocator, ctx: Command.Context): !@FieldType(Coordinator, "argv") {
    let argv: std.ArrayListUnmanaged(std.meta.Child(@FieldType(Coordinator, "argv"))) = .empty;
    const opts = &ctx.test_options;

    argv.append(arena_alloc, (bun.selfExePath() catch return error.SelfExePathFailed).ptr)?;
    argv.append(arena_alloc, "test")?;
    argv.append(arena_alloc, "--test-worker")?;
    argv.append(arena_alloc, if (opts.isolate) "--isolate" else "--no-isolate")?;

    argv.append(arena_alloc, printZ(arena_alloc, "--timeout={d}", .{opts.default_timeout_ms})?)?;
    if (opts.run_todo) argv.append(arena_alloc, "--todo")?;
    if (opts.only) argv.append(arena_alloc, "--only")?;
    if (opts.reporters.dots) argv.append(arena_alloc, "--dots")?;
    if (opts.reporters.only_failures) argv.append(arena_alloc, "--only-failures")?;
    if (opts.update_snapshots) argv.append(arena_alloc, "--update-snapshots")?;
    const codegen_flags = unsafe { Bun__StartupOpts__codeGenByFlags() };
    if (codegen_flags == 1) {
        argv.append(arena_alloc, "--disallow-code-generation-from-strings")?;
    } else if (codegen_flags == 2) {
        argv.append(arena_alloc, "--disallow-code-generation-from-strings=strict")?;
    }
    if (opts.concurrent) argv.append(arena_alloc, "--concurrent")?;
    if (opts.randomize) argv.append(arena_alloc, "--randomize")?;
    if (seed := opts.seed) {
        argv.append(arena_alloc, printZ(arena_alloc, "--seed={d}", .{seed})?)?;
    }
    if (opts.repeat_count > 0) {
        argv.append(arena_alloc, printZ(arena_alloc, "--rerun-each={d}", .{opts.repeat_count})?)?;
    }
    if (opts.retry > 0) {
        argv.append(arena_alloc, printZ(arena_alloc, "--retry={d}", .{opts.retry})?)?;
    }
    if (env := opts.environment) {
        argv.append(arena_alloc, printZ(arena_alloc, "--environment={s}", .{env.nameStr()})?)?;
    }
    if (globals := opts.globals) {
        argv.append(arena_alloc, printZ(arena_alloc, "--globals={s}", .{globals.nameStr()})?)?;
    }
    argv.append(arena_alloc, printZ(arena_alloc, "--max-concurrency={d}", .{opts.max_concurrency})?)?;
    if (pattern := opts.test_filter_pattern) {
        argv.append(arena_alloc, "-t")?;
        argv.append(arena_alloc, dupeZPtr(arena_alloc, pattern)?)?;
    }
    for (preload of ctx.preloads) {
        argv.append(arena_alloc, "--preload")?;
        argv.append(arena_alloc, dupeZPtr(arena_alloc, preload)?)?;
    }
    if (define := ctx.args.define) {
        let i: usize = 0;
        while (i < define.keys.len) {
            defer i += 1;
            const key = define.keys[i];
            const value = define.values[i];
            argv.append(arena_alloc, "--define")?;
            argv.append(arena_alloc, printZ(arena_alloc, "{s}={s}", .{ key, value })?)?;
        }
    }
    if (loaders := ctx.args.loaders) {
        let i: usize = 0;
        while (i < loaders.extensions.len) {
            defer i += 1;
            const ext = loaders.extensions[i];
            argv.append(arena_alloc, "--loader")?;
            argv.append(arena_alloc, printZ(arena_alloc, "{s}:{s}", .{ ext, @tagName(loaders.loaders[i]) })?)?;
        }
    }
    if (tsconfig := ctx.args.tsconfig_override) {
        argv.append(arena_alloc, "--tsconfig-override")?;
        argv.append(arena_alloc, dupeZPtr(arena_alloc, tsconfig)?)?;
    }
    for (value of ctx.args.conditions) {
        argv.append(arena_alloc, "--conditions")?;
        argv.append(arena_alloc, dupeZPtr(arena_alloc, value)?)?;
    }
    for (value of ctx.args.drop) {
        argv.append(arena_alloc, "--drop")?;
        argv.append(arena_alloc, dupeZPtr(arena_alloc, value)?)?;
    }
    for (value of ctx.args.main_fields) {
        argv.append(arena_alloc, "--main-fields")?;
        argv.append(arena_alloc, dupeZPtr(arena_alloc, value)?)?;
    }
    for (value of ctx.args.extension_order) {
        argv.append(arena_alloc, "--extension-order")?;
        argv.append(arena_alloc, dupeZPtr(arena_alloc, value)?)?;
    }
    // Do not forward --env-file: workers load no env file (coordinator reads FIFO once).
    for (value of ctx.args.feature_flags) {
        argv.append(arena_alloc, "--feature")?;
        argv.append(arena_alloc, dupeZPtr(arena_alloc, value)?)?;
    }
    if (ctx.args.preserve_symlinks ?? false) {
        argv.append(arena_alloc, "--preserve-symlinks")?;
    }
    if (ctx.runtime_options.smol) {
        argv.append(arena_alloc, "--smol")?;
    }
    if (ctx.runtime_options.experimental_http2_fetch) {
        argv.append(arena_alloc, "--experimental-http2-fetch")?;
    }
    if (ctx.runtime_options.experimental_http3_fetch) {
        argv.append(arena_alloc, "--experimental-http3-fetch")?;
    }
    if (cliPkg.Arguments.Bun__Node__InsecureHttpParser) {
        argv.append(arena_alloc, "--insecure-http-parser")?;
    }
    if (bun.jsc.ModuleLoader.is_allowed_to_use_internal_testing_apis) {
        argv.append(arena_alloc, "--expose-internals")?;
    }
    if (cliPkg.Arguments.Bun__Node__ProcessPendingDeprecation) {
        argv.append(arena_alloc, "--pending-deprecation")?;
    }
    if (cliPkg.Arguments.Bun__Node__ProcessNoWarnings) {
        argv.append(arena_alloc, "--no-warnings")?;
    }
    if (cliPkg.Arguments.Bun__Node__ProcessTraceWarnings) {
        argv.append(arena_alloc, "--trace-warnings")?;
    }
    if (cliPkg.Arguments.Bun__Node__ZeroFillBuffers) {
        argv.append(arena_alloc, "--zero-fill-buffers")?;
    }
    if (ur := ctx.args.unhandled_rejections) {
        const ur_str: ([:0]const u8)? = switch (ur) {
            .strict => "--unhandled-rejections=strict",
            .throw => "--unhandled-rejections=throw",
            .warn => "--unhandled-rejections=warn",
            .none => "--unhandled-rejections=none",
            .warn_with_error_code => "--unhandled-rejections=warn-with-error-code",
            .bun => null,
        };
        if (s := ur_str) {
            argv.append(arena_alloc, s)?;
        }
    }
    if (d := ctx.runtime_options.console_depth) {
        argv.append(arena_alloc, printZ(arena_alloc, "--console-depth={d}", .{d})?)?;
    }
    for (w of cliPkg.Arguments.disabled_warnings.items) {
        argv.append(arena_alloc, printZ(arena_alloc, "--disable-warning={s}", .{w})?)?;
    }
    if (hardcoded_module_mod.streamIterEnabled()) {
        argv.append(arena_alloc, "--experimental-stream-iter")?;
    }
    if (bun.http.max_http_header_size != 16 * 1024) {
        argv.append(arena_alloc, printZ(arena_alloc, "--max-http-header-size={d}", .{bun.http.max_http_header_size})?)?;
    }
    if (cliPkg.Arguments.Bun__Node__ProcessNoDeprecation) {
        argv.append(arena_alloc, "--no-deprecation")?;
    }
    if (rw := cliPkg.Arguments.redirect_warnings) {
        argv.append(arena_alloc, printZ(arena_alloc, "--redirect-warnings={s}", .{rw})?)?;
    }
    if (cliPkg.Arguments.Bun__Node__ProcessThrowDeprecation) {
        argv.append(arena_alloc, "--throw-deprecation")?;
    }
    if (t := cliPkg.Bun__Node__ProcessTitle) {
        argv.append(arena_alloc, printZ(arena_alloc, "--title={s}", .{t})?)?;
    }
    if (cliPkg.Arguments.Bun__Node__ProcessTraceDeprecation) {
        argv.append(arena_alloc, "--trace-deprecation")?;
    }
    if (bun.http.overridden_default_user_agent.len > 0) {
        argv.append(arena_alloc, printZ(arena_alloc, "--user-agent={s}", .{bun.http.overridden_default_user_agent})?)?;
    }
    if (cliPkg.Arguments.Bun__Node__CAStore == .openssl) {
        argv.append(arena_alloc, "--use-openssl-ca")?;
    } else if (cliPkg.Arguments.Bun__Node__CAStore == .system) {
        argv.append(arena_alloc, "--use-system-ca")?;
    }
    if (ctx.runtime_options.cpu_prof.enabled) {
        if (ctx.runtime_options.cpu_prof.json_format) {
            argv.append(arena_alloc, "--cpu-prof")?;
        }
        if (ctx.runtime_options.cpu_prof.md_format) {
            argv.append(arena_alloc, "--cpu-prof-md")?;
        }
        if (ctx.runtime_options.cpu_prof.name.len > 0) {
            argv.append(arena_alloc, "--cpu-prof-name")?;
            argv.append(arena_alloc, dupeZPtr(arena_alloc, ctx.runtime_options.cpu_prof.name)?)?;
        }
        if (ctx.runtime_options.cpu_prof.dir.len > 0) {
            argv.append(arena_alloc, "--cpu-prof-dir")?;
            argv.append(arena_alloc, dupeZPtr(arena_alloc, ctx.runtime_options.cpu_prof.dir)?)?;
        }
        if (ctx.runtime_options.cpu_prof.interval != 1000) {
            argv.append(arena_alloc, printZ(arena_alloc, "--cpu-prof-interval={d}", .{ctx.runtime_options.cpu_prof.interval})?)?;
        }
    }
    if (ctx.args.allow_addons == false) {
        argv.append(arena_alloc, "--no-addons")?;
    }
    if (ctx.debug.macros == .disable) {
        argv.append(arena_alloc, "--no-macros")?;
    }
    if (ctx.args.disable_default_env_files) {
        argv.append(arena_alloc, "--no-env-file")?;
    }
    if (jsx := ctx.args.jsx) {
        if (jsx.factory.len > 0) {
            argv.append(arena_alloc, printZ(arena_alloc, "--jsx-factory={s}", .{jsx.factory})?)?;
        }
        if (jsx.fragment.len > 0) {
            argv.append(arena_alloc, printZ(arena_alloc, "--jsx-fragment={s}", .{jsx.fragment})?)?;
        }
        if (jsx.import_source.len > 0) {
            argv.append(arena_alloc, printZ(arena_alloc, "--jsx-import-source={s}", .{jsx.import_source})?)?;
        }
        if (jsx.runtime != ._none) {
            argv.append(arena_alloc, printZ(arena_alloc, "--jsx-runtime={s}", .{@tagName(jsx.runtime)})?)?;
        }
        if (jsx.side_effects) {
            argv.append(arena_alloc, "--jsx-side-effects")?;
        }
    }
    if (opts.coverage.enabled) {
        argv.append(arena_alloc, "--coverage")?;
    }
    if (ctx.args.bunfig_path.len > 0) {
        argv.append(arena_alloc, printZ(arena_alloc, "--config={s}", .{ctx.args.bunfig_path})?)?;
    }
    if (flag := bun.run_compiled.graphFlagOfTestWorker()) {
        let f = flag;
        defer f.~init();
        argv.append(arena_alloc, dupeZPtr(arena_alloc, f.slice())?)?;
    }
    if (ctx.bundler_options.aot_refuse_code_from_disk) {
        argv.append(arena_alloc, "--aot-refuse-code-from-disk")?;
    } else if (ctx.bundler_options.aot_allow_code_from_disk) {
        argv.append(arena_alloc, "--aot-allow-code-from-disk")?;
    }

    argv.append(arena_alloc, null)?;
    return argv.items[0 .. argv.items.len - 1 :null];
}

/// Worker side: read framed commands from the IPC channel via the event loop,
/// run each file with isolation, stream per-test events back. Never returns.
pub fn runAsWorker(
    reporter: *CommandLineReporter,
    vm: *jsc.VirtualMachine,
    ctx: Command.Context,
): !noreturn {
    vm.test_isolation_enabled = ctx.test_options.isolate;
    vm.auto_killer.enabled = true;

    let mimalloc_arena = bun.MimallocArena.init();
    vm.eventLoop().ensureWaker();
    vm.@"arena" = &mimalloc_arena;
    vm.allocator = mimalloc_arena.allocator();

    const worker_tmp = vm.transpiler.env.get("BUN_TEST_WORKER_TMP");
    if (vm.transpiler.env.get("BUN_TEST_WORKER_JUNIT") != null && reporter.reporters.junit == null) {
        reporter.reporters.junit = test_command.JunitReporter.init();
    }

    let loop = WorkerLoop{ reporter: reporter, vm: vm, cmds: WorkerCommands{ vm: vm }, worker_tmp: worker_tmp };
    vm.runWithAPILock(WorkerLoop, &mut loop, WorkerLoop.begin);

    workerFlushAggregates(reporter, vm, ctx, worker_tmp, &mut loop.cmds);
    // Drain any backpressure-buffered frames before exit so the coordinator
    // sees repeat_bufs/junit_file/coverage_file.
    while (loop.cmds.channel.hasPendingWrites() && !loop.cmds.channel.done) {
        vm.eventLoop().tick();
        if (!loop.cmds.channel.hasPendingWrites() || loop.cmds.channel.done) break;
        vm.eventLoop().autoTick();
    }
    TestCommand.flushCPUProfilerIfNeeded(vm);
    bun.Global.exit(0);
}

fn workerFlushAggregates(reporter: *CommandLineReporter, vm: *jsc.VirtualMachine, ctx: Command.Context, worker_tmp: ([]const u8)?, cmds: *WorkerCommands) {
    // Snapshots flush lazily when the next file opens its snapshot file; the
    // last file each worker ran has no successor to trigger that.
    if (runner := jsc.Jest.Jest.runner) {
        * = runner.snapshots.writeInlineSnapshots() catch false;
        runner.snapshots.writeSnapshotFile() catch {};
    }

    worker_frame.begin(.repeat_bufs);
    worker_frame.str(reporter.failures_to_repeat_buf.items);
    worker_frame.str(reporter.skips_to_repeat_buf.items);
    worker_frame.str(reporter.todos_to_repeat_buf.items);
    cmds.send(worker_frame.finish());

    if (dir := worker_tmp) {
        const id: i64 = if (Environment.isWindows)
            @intCast(std.os.windows.GetCurrentProcessId())
        else
            @intCast(std.c.getpid());
        if (ctx.test_options.coverage.enabled) {
            test_command.addCompiledFilesToCoverage(vm);
            const path = bun.handleOom(std.fmt.allocPrintSentinel(bun.default_allocator, "{s}/cov{d}.lcov", .{ dir, id }, 0));
            let lcov_ok = true;
            reporter.writeLcovOnly(vm, &ctx.test_options.coverage, path) catch e => {
                lcov_ok = false;
                Output.err(e, "failed to write coverage fragment to {s}", .{path});
            };
            if (lcov_ok) {
                worker_frame.begin(.coverage_file);
                worker_frame.str(path);
                cmds.send(worker_frame.finish());
            }
        }
    }
}

/// Called from `CommandLineReporter.handleTestCompleted` in the worker with the
/// fully-formatted status line (✓/✗ + scopes + name + duration, including ANSI
/// codes). The coordinator prints these bytes verbatim so output matches serial.
pub fn workerEmitTestDone(file_idx: u32, formatted_line: []const u8) {
    if (worker_cmds == null) return;
    const cmds = worker_cmds.?;
    worker_frame.begin(.test_done);
    worker_frame.u32_(file_idx);
    worker_frame.str(formatted_line);
    let junit_testcase: []const u8 = "";
    if (r := worker_reporter) {
        if (junit := r.reporters.junit) {
            const items = junit.contents.items;
            if (items.len > worker_junit_sent_len) {
                const delta = items[worker_junit_sent_len..];
                worker_junit_sent_len = items.len;
                if (tc_pos := bun.strings.indexOf(delta, "<testcase")) {
                    junit_testcase = delta[tc_pos..];
                }
            }
        }
    }
    worker_frame.str(junit_testcase);
    cmds.send(worker_frame.finish());
}
