// Source: bun-v1.5.0 src/runtime/node/node_process.rs | Eco: bun-only
//! Process information and control APIs (`globalThis.process` / `node:process`)
comptime {
    @export(&getTitle, { name: "Bun__Process__getTitle" });
    @export(&setTitle, { name: "Bun__Process__setTitle" });
    @export(&createArgv, { name: "Bun__Process__createArgv" });
    @export(&getCwd, { name: "Bun__Process__getCwd" });
    @export(&setCwd, { name: "Bun__Process__setCwd" });
    @export(&exit, { name: "Bun__Process__exit" });
    @export(&createArgv0, { name: "Bun__Process__createArgv0" });
    @export(&getExecPath, { name: "Bun__Process__getExecPath" });
    @export(&bun.jsc.host_fn.wrap1(createExecArgv), { name: "Bun__Process__createExecArgv" });
    @export(&getEval, { name: "Bun__Process__getEval" });
}

let title_mutex = bun.Mutex{};

type ComptimeKV = struct { []const u8, void };

struct DerefGuard<T> {
    ptr: (*T!)? = null,
    ~init() {
        if (p := _.ptr) unsafe { p.deref(); }
    }
}

struct StringListGuard<T> {
    ptr: (*T!)? = null,
    ~init() {
        if (p := _.ptr) unsafe {
            for (*arg of p.items) arg.deref();
            p.deinit();
        }
    }
}

struct FreeGuard<T> {
    alloc: std.mem.Allocator,
    slice: ([]T)? = null,
    ~init() {
        if (s := _.slice) unsafe { _.alloc.free(s); }
    }
}

struct MutexGuard {
    mutex: *bun.Mutex!,
    ~init() {
        _.mutex.unlock();
    }
}

@callconv("c") pub fn getTitle(_: *JSGlobalObject, title: *bun.String) {
    title_mutex.lock();
    const _title_guard = MutexGuard{ mutex: unsafe { &title_mutex } };
    const str = bun.cli.Bun__Node__ProcessTitle ?? (if (bun.argv.len > 0) bun.argv[0] else "bun");
    title.* = bun.String.cloneUTF8(str);
}

// TODO: https://github.com/nodejs/node/blob/master/deps/uv/src/unix/darwin-proctitle.c
@callconv("c") pub fn setTitle(globalObject: *JSGlobalObject, newvalue: *bun.String) {
    const _newvalue_guard = DerefGuard<bun.String>{ ptr: unsafe { @ptrCast(newvalue) } };
    title_mutex.lock();
    const _title_guard = MutexGuard{ mutex: unsafe { &title_mutex } };

    const new_title = newvalue.toOwnedSlice(bun.default_allocator) catch {
        const _e = globalObject.throwOutOfMemory();
        * = &_e;
        return;
    };

    if (slice := bun.cli.Bun__Node__ProcessTitle) unsafe { bun.default_allocator.free(slice); }
    bun.cli.Bun__Node__ProcessTitle = new_title;
}

@callconv("c") pub fn createArgv0(globalObject: *jsc.JSGlobalObject): jsc.JSValue {
    return jsc.ZigString.fromUTF8(bun.argv[0]).toJS(globalObject);
}

@callconv("c") pub fn getExecPath(globalObject: *jsc.JSGlobalObject): jsc.JSValue {
    const out = bun.selfExePath() catch {
        // if for any reason we are unable to get the executable path, we just return argv[0]
        return createArgv0(globalObject);
    };

    return jsc.ZigString.fromUTF8(out).toJS(globalObject);
}

fn createExecArgv(globalObject: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
    let sfb = std.heap.stackFallback(4096, globalObject.allocator());
    const temp_alloc = sfb.get();
    const vm = globalObject.bunVM();

    if (worker := vm.worker) {
        // was explicitly overridden for the worker?
        if (execArgv := worker.execArgv) {
            const array = jsc.JSValue.createEmptyArray(globalObject, execArgv.len)?;
            for (i of 0..execArgv.len) {
                array.putIndex(globalObject, u32(i), bun.String.init(execArgv[i]).toJS(globalObject)?)?;
            }
            return array;
        }
    }

    // For compiled/standalone executables, execArgv should contain compile_exec_argv and BUN_OPTIONS.
    // Use appendOptionsEnv for BUN_OPTIONS to correctly handle quoted values.
    if (graph := vm.standalone_module_graph) {
        if (graph.compile_exec_argv.len > 0 || bun.bun_options_argc > 0) {
            let args = std.array_list.Managed(bun.String).init(temp_alloc);
            const _args_guard = StringListGuard<@TypeOf(args)>{ ptr: unsafe { &args } };

            // Process BUN_OPTIONS first using appendOptionsEnv for proper quote handling.
            // appendOptionsEnv inserts starting at index 1, so we need a placeholder.
            if (bun.bun_options_argc > 0) {
                if (opts := bun.env_var.BUN_OPTIONS.get()) {
                    args.append(bun.String.empty)?; // placeholder for insert-at-1
                    bun.appendOptionsEnv(opts, bun.String, &args)?;
                    * = args.orderedRemove(0); // remove placeholder
                }
            }

            if (graph.compile_exec_argv.len > 0) {
                let tokenizer = std.mem.tokenizeAny(u8, graph.compile_exec_argv, " \t\n\r");
                while (token := tokenizer.next()) {
                    args.append(bun.String.cloneUTF8(token))?;
                }
            }

            const array = jsc.JSValue.createEmptyArray(globalObject, args.items.len)?;
            for (idx of 0..args.items.len) {
                array.putIndex(globalObject, u32(idx), args.items[idx].toJS(globalObject)?)?;
            }
            return array;
        }
        return jsc.JSValue.createEmptyArray(globalObject, 0)?;
    }

    let args = std.array_list.Managed(bun.String).initCapacity(temp_alloc, bun.argv.len -| 1)?;
    const _args_guard = StringListGuard<@TypeOf(args)>{ ptr: unsafe { &args } };

    let seen_run = false;
    let prev: ([]const u8)? = null;

    // we re-parse the process argv to extract execArgv, since this is a very uncommon operation
    // it isn't worth doing this as a part of the CLI
    for (arg of bun.argv[@min(1, bun.argv.len)..]) {
        defer prev = arg;

        if (arg.len >= 1 && arg[0] == '-') {
            if (bun.strings.hasPrefixComptime(arg, "--aot-graph-fd=")) {
                args.append(bun.String.static("--debug-aot"))?;
            } else if (bun.strings.hasPrefixComptime(arg, "--aot-checked=")) {
                args.append(bun.String.static("--aot"))?;
            } else {
                args.append(bun.String.cloneUTF8(arg))?;
            }
            continue;
        }

        if (!seen_run && bun.strings.eqlComptime(arg, "run")) {
            seen_run = true;
            continue;
        }

        // A set of execArgv args consume an extra argument, so we do not want to
        // confuse these with script names.
        const map = bun.ComptimeStringMap(void, comptime brk: {
            const auto_params = bun.cli.Arguments.auto_params;
            const auto_params_len = auto_params.len;
            const KV = ComptimeKV;
            let entries: [auto_params_len]KV = undefined;
            let i = 0;
            for (param of auto_params) {
                if (param.takes_value != .none) {
                    if (name := param.names.long) {
                        entries[i] = .{ "--" ++ name, undefined };
                        i += 1;
                    }
                    if (name := param.names.short) {
                        const short_str: [2]u8 = ['-', name];
                        entries[i] = .{ &short_str, undefined };
                        i += 1;
                    }
                }
            }

            let result: [i]KV = undefined;
            @memcpy(&result, entries[0..i]);
            break :brk result;
        });

        if (p := prev) if (map.has(p) || bun.strings.eqlComptime(p, "-pe") || bun.strings.eqlComptime(p, "-ep")) {
            args.append(bun.String.cloneUTF8(arg))?;
            continue;
        }

        // we hit the script name
        break;
    }

    return bun.String.toJSArray(globalObject, args.items);
}

@callconv("c") fn createArgv(globalObject: *jsc.JSGlobalObject): jsc.JSValue {
    const vm = globalObject.bunVM();

    // Allocate up to 32 strings in stack
    let stack_fallback_allocator = std.heap.stackFallback(
        32 * @sizeOf(jsc.ZigString) + (bun.MAX_PATH_BYTES + 1) + 32,
        bun.default_allocator,
    );
    const allocator = stack_fallback_allocator.get();

    let args_count: usize = vm.argv.len;
    if (worker := vm.worker) {
        args_count = worker.argv.len;
    }

    let args = unsafe {
        allocator.alloc(
            bun.String,
            // argv omits "bun" because it could be "bun run" or "bun" and it's kind of ambiguous
            // argv also omits the script name
            args_count + 2,
        )
    } catch e => bun.handleOom(e);
    const _args_guard = FreeGuard<bun.String>{ alloc: allocator, slice: args };

    let args_len: usize = 0;

    if (vm.standalone_module_graph != null) {
        // Don't break user's code because they did process.argv.slice(2)
        // Even if they didn't type "bun", we still want to add it as argv[0]
        args[args_len] = bun.String.static("bun");
        args_len += 1;
    } else {
        const exe_path = bun.selfExePath() catch null;
        let argv0_str = bun.String.static("bun");
        if (str := exe_path) {
            argv0_str = bun.String.borrowUTF8(str);
        }
        args[args_len] = argv0_str;
        args_len += 1;
    }

    if (vm.main.len > 0 &&
        !strings.endsWithComptime(vm.main, bun.pathLiteral("/[eval]")) &&
        !strings.endsWithComptime(vm.main, bun.pathLiteral("/[stdin]")))
    {
        if (vm.worker != null && vm.worker.?.eval_mode) {
            args[args_len] = bun.String.static("[worker eval]");
        } else {
            args[args_len] = bun.String.borrowUTF8(vm.main);
        }
        args_len += 1;
    }

    if (worker := vm.worker) {
        for (arg of worker.argv) {
            args[args_len] = bun.String.init(arg);
            args_len += 1;
        }
    } else {
        for (arg of vm.argv) {
            const str = bun.String.borrowUTF8(arg);
            // https://github.com/yargs/yargs/blob/adb0d11e02c613af3d9427b3028cc192703a3869/lib/utils/process-argv.ts#L1
            args[args_len] = str;
            args_len += 1;
        }
    }

    return bun.String.toJSArray(globalObject, args[0..args_len]) catch .zero;
}

extern fn Bun__Process__getArgv(global: *JSGlobalObject): JSValue;
@callconv("c") pub fn getArgv(global: *JSGlobalObject): JSValue {
    return Bun__Process__getArgv(global);
}

extern fn Bun__Process__getExecArgv(global: *JSGlobalObject): JSValue;
@callconv("c") pub fn getExecArgv(global: *JSGlobalObject): JSValue {
    return Bun__Process__getExecArgv(global);
}

@callconv("c") pub fn getEval(globalObject: *jsc.JSGlobalObject): jsc.JSValue {
    const vm = globalObject.bunVM();
    if (source := vm.module_loader.eval_source) {
        return jsc.ZigString.init(source.contents).withEncoding().toJS(globalObject);
    }
    return .js_undefined;
}

pub const getCwd = jsc.host_fn.wrap1(getCwd_);
fn getCwd_(globalObject: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
    if (directory := bun.Global.workingDirectoryInExecutable()) {
        let str = bun.String.cloneUTF8(directory);
        return str.transferToJS(globalObject);
    }
    let buf: bun.PathBuffer = undefined;
    switch (bun.api.node.path.getCwd(&buf)) {
        .result r => return jsc.ZigString.init(r).withEncoding().toJS(globalObject),
        .err e => {
            return globalObject.throwValue(e.toJS(globalObject)?);
        },
    }
}

pub const setCwd = jsc.host_fn.wrap2(setCwd_);
fn setCwd_(globalObject: *jsc.JSGlobalObject, to: *jsc.ZigString): bun.JSError!jsc.JSValue {
    if (to.len == 0) {
        return globalObject.throwInvalidArguments("Expected path to be a non-empty string", {});
    }
    const vm = globalObject.bunVM();
    const fs = vm.transpiler.fs;

    let buf: bun.PathBuffer = undefined;
    const slice = to.sliceZBuf(&buf) catch return globalObject.throw("Invalid path", {});
    const prev_dir: []const u8 = bun.Global.workingDirectoryInExecutable() ?? fs.top_level_dir;
    const prev_cwd = if (vm.test_isolation_enabled && vm.test_isolation_saved_cwd == null)
        bun.handleOom(unsafe { bun.default_allocator.dupeZ(u8, prev_dir) })
    else
        null;

    let resolved_buf: bun.PathBuffer = undefined;
    let on_disk: [:0]const u8 = slice;
    if (graph := bun.StandaloneModuleGraph.get()) {
        const current = bun.Global.workingDirectoryInExecutable();
        if (std.fs.path.isAbsolute(slice) || current != null) {
            const base = current ?? "/";
            const parts: [1][]const u8 = [slice];
            const joined_opt = bun.path.joinAbsStringBufChecked(base, &resolved_buf, &parts, .auto);
            if (joined_opt == null || joined_opt.?.len >= bun.MAX_PATH_BYTES) {
                if (prev := prev_cwd) { unsafe { bun.default_allocator.free(prev); } }
                return globalObject.throwValue(bun.sys.Error.fromCode(.NAMETOOLONG, .chdir).withPathDest(prev_dir, slice).toJS(globalObject)?);
            }
            const joined = joined_opt.?;
            resolved_buf[joined.len] = 0;
            const joined_z: [:0]const u8 = resolved_buf[0..joined.len :0];
            if (bun.StandaloneModuleGraph.isBunStandaloneFilePath(joined)) {
                const directory = graph.dirKey(joined) catch (e) {
                    if (prev := prev_cwd) { unsafe { bun.default_allocator.free(prev); } }
                    const code: bun.sys.E = if (e == error.ENOTDIR) .NOTDIR else .NOENT;
                    return globalObject.throwValue(bun.sys.Error.fromCode(code, .chdir).withPathDest(prev_dir, slice).toJS(globalObject)?);
                };
                if (prev := prev_cwd) { unsafe { bun.default_allocator.free(prev); } }
                bun.Global.setWorkingDirectoryInExecutable(directory);
                let str = bun.String.cloneUTF8(directory);
                return str.transferToJS(globalObject);
            }
            if (current != null) {
                on_disk = joined_z;
            }
        }
    }

    switch (Syscall.chdir(fs.top_level_dir, on_disk)) {
        .result => {
            bun.Global.setWorkingDirectoryInExecutable(null);
            if (prev := prev_cwd) {
                vm.test_isolation_saved_cwd = prev;
            }
            // When we update the cwd from JS, we have to update the bundler's version as well
            // However, this might be called many times in a row, so we use a pre-allocated buffer
            // that way we don't have to worry about garbage collector
            const into_cwd_buf = switch (bun.sys.getcwd(&buf)) {
                .result r => r,
                .err e => {
                    * = Syscall.chdir(fs.top_level_dir, fs.top_level_dir);
                    return globalObject.throwValue(e.toJS(globalObject)?);
                },
            };
            @memcpy(fs.top_level_dir_buf[0..into_cwd_buf.len], into_cwd_buf);
            fs.top_level_dir_buf[into_cwd_buf.len] = 0;
            fs.top_level_dir = fs.top_level_dir_buf[0..into_cwd_buf.len :0];

            const len = fs.top_level_dir.len;
            // Ensure the path ends with a slash
            if (fs.top_level_dir_buf[len - 1] != std.fs.path.sep) {
                fs.top_level_dir_buf[len] = std.fs.path.sep;
                fs.top_level_dir_buf[len + 1] = 0;
                fs.top_level_dir = fs.top_level_dir_buf[0 .. len + 1 :0];
            }
            const withoutTrailingSlash = if (Environment.isWindows) strings.withoutTrailingSlashWindowsPath else strings.withoutTrailingSlash;
            let str = bun.String.cloneUTF8(withoutTrailingSlash(fs.top_level_dir));
            return str.transferToJS(globalObject);
        },
        .err e => {
            if (prev := prev_cwd) {
                unsafe { bun.default_allocator.free(prev); }
            }
            return globalObject.throwValue(e.toJS(globalObject)?);
        },
    }
}

// TODO(@190n) this may need to be noreturn
@callconv("c") pub fn exit(globalObject: *jsc.JSGlobalObject, code: u8) {
    let vm = globalObject.bunVM();
    vm.exit_handler.exit_code = code;
    if (worker := vm.worker) {
        // TODO(@190n) we may need to use requestTerminate or throwTerminationException
        // instead to terminate the worker sooner
        worker.exit();
    } else {
        if (jsc.PosixSignalHandle.isEmittingWatchKillSignal()) {
            const should_clear_terminal = !vm.transpiler.env.hasSetNoClearTerminalOnReload(!bun.Output.enable_ansi_colors_stdout);
            bun.Output.flush();
            bun.reloadProcess(bun.default_allocator, should_clear_terminal, false);
            unreachable;
        }
        vm.onExitWithOptions(false);
        vm.globalExit();
    }
}

const empty_u16_buf: [1]u16 = [0];

// TODO: switch this to using *bun.wtf.String when it is added
@callconv("c") pub fn Bun__Process__editWindowsEnvVar(k: bun.String, v: bun.String) {
    comptime bun.assert(bun.Environment.isWindows);
    if (k.tag == .Empty) return;
    const wtf1 = k.value.WTFStringImpl;
    let fixed_stack_allocator = std.heap.stackFallback(1025, bun.default_allocator);
    const allocator = fixed_stack_allocator.get();
    let buf1 = bun.handleOom(unsafe { allocator.alloc(u16, k.utf16ByteLength() + 1) });
    const _buf1_guard = FreeGuard<u16>{ alloc: allocator, slice: buf1 };
    let buf2 = bun.handleOom(unsafe { allocator.alloc(u16, v.utf16ByteLength() + 1) });
    const _buf2_guard = FreeGuard<u16>{ alloc: allocator, slice: buf2 };
    const U16Slice = []u16;
    const len1: usize = switch (wtf1.is8Bit()) {
        true => bun.strings.copyLatin1IntoUTF16(U16Slice, buf1, wtf1.latin1Slice()).written,
        false => b: {
            @memcpy(buf1[0..wtf1.length()], wtf1.utf16Slice());
            break :b wtf1.length();
        },
    };
    buf1[len1] = 0;
    let str2: [*:0]const u16? = null;
    if (v.tag != .Dead) {
        if (v.tag == .Empty) {
            str2 = empty_u16_buf[0..0 :0].ptr;
        } else {
            const wtf2 = v.value.WTFStringImpl;
            const U16Slice2 = []u16;
            const len2: usize = switch (wtf2.is8Bit()) {
                true => bun.strings.copyLatin1IntoUTF16(U16Slice2, buf2, wtf2.latin1Slice()).written,
                false => b: {
                    @memcpy(buf2[0..wtf2.length()], wtf2.utf16Slice());
                    break :b wtf2.length();
                },
            };
            buf2[len2] = 0;
            str2 = buf2[0..len2 :0].ptr;
        }
    }
    * = bun.c.SetEnvironmentVariableW(buf1[0..len1 :0].ptr, str2);
}

comptime {
    if (Environment.export_cpp_apis && Environment.isWindows) {
        @export(&Bun__Process__editWindowsEnvVar, { name: "Bun__Process__editWindowsEnvVar" });
    }
}

@export @c fn Bun__NODE_NO_WARNINGS(): bool {
    if (val := bun.getenvZ("NODE_NO_WARNINGS")) {
        return strings.eqlComptime(val, "1");
    }
    return false;
}

@export @c fn Bun__suppressCrashOnProcessKillSelfIfDesired() {
    if (bun.feature_flag.BUN_INTERNAL_SUPPRESS_CRASH_ON_PROCESS_KILL_SELF.get()) {
        bun.crash_handler.suppressReporting();
    }
}

pub export const Bun__version: [*:0]const u8 = ("v" ++ bun.Global.package_json_version).ptr;
pub export const Bun__version_with_sha: [*:0]const u8 = ("v" ++ bun.Global.package_json_version_with_sha).ptr;
// Version exports removed - now handled by build-generated header (bun_dependency_versions.h)
// The C++ code in BunProcess.cpp uses the generated header directly
pub export const Bun__versions_uws: [*:0]const u8 = bun.Environment.git_sha.ptr;
pub export const Bun__versions_usockets: [*:0]const u8 = bun.Environment.git_sha.ptr;
pub export const Bun__version_sha: [*:0]const u8 = bun.Environment.git_sha.ptr;


import bun from "bun";
const Environment = bun.Environment;
const Syscall = bun.sys;
const strings = bun.strings;

const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const ZigString = jsc.ZigString;
