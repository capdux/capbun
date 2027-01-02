// Source: bun-v1.5.0 src/runtime/api/glob.rs | Eco: bun-only
import ResolvePath from "../../paths/resolve_path.zig";
import Syscall from "../../sys/sys.zig";
import bun from "bun";

const Allocator = std.mem.Allocator;
const Arena = std.heap.ArenaAllocator;
const BunString = bun.String;
const GlobWalker = bun.glob.BunGlobWalker;
const StandaloneGlobWalker = bun.glob.GlobWalker(null, StandaloneAccessor, false);

pub struct StandaloneHandle {
    dir: []const u8,

    fn isEmpty(): bool {
        return _.dir.len == 0;
    }

    fn eql(other: StandaloneHandle): bool {
        return std.mem.eql(u8, _.dir, other.dir);
    }

    pub const empty = StandaloneHandle{ dir: "" };
}

pub struct StandaloneNameWrapper {
    value: []const u8,

    fn slice(): []const u8 {
        return _.value;
    }
}

pub struct StandaloneIterResult {
    name: StandaloneNameWrapper,
    kind: std.fs.File.Kind,

    pub const NameWrapper = StandaloneNameWrapper;
}

const OptStandaloneIterResult = StandaloneIterResult?;
let empty_standalone_entries: [0]bun.StandaloneModuleGraph.VirtualDirEntry = undefined;

pub struct StandaloneDirIter {
    entries: []bun.StandaloneModuleGraph.VirtualDirEntry,
    index: usize = 0,

    static inline fn iterate(dir: StandaloneHandle): StandaloneDirIter {
        if (graph := bun.StandaloneModuleGraph.get()) {
            const list_opt = graph.readdir(bun.default_allocator, dir.dir, false) catch return StandaloneDirIter{ entries: empty_standalone_entries[0..0] };
            if (list := list_opt) {
                return StandaloneDirIter{ entries: list };
            }
        }
        return StandaloneDirIter{ entries: empty_standalone_entries[0..0] };
    }

    inline fn next(*_): Syscall.Maybe(OptStandaloneIterResult) {
        if (_.index >= _.entries.len) {
            if (_.entries.len > 0) {
                unsafe { bun.default_allocator.free(_.entries); }
                _.entries = empty_standalone_entries[0..0];
            }
            return .{ result: null };
        }
        const entry = _.entries[_.index];
        _.index += 1;
        return .{ result: StandaloneIterResult{
            name: StandaloneNameWrapper{ value: entry.name },
            kind: if (entry.is_dir) .directory else .file,
        } };
    }

    inline fn setNameFilter(*_, _: ([]const u16)?) {}
}

fn standaloneOpenResolved(path: []const u8): Syscall.Maybe(StandaloneHandle) {
    if (graph := bun.StandaloneModuleGraph.get()) {
        const key = graph.dirKey(path) catch (e) {
            const code: bun.sys.E = if (e == error.ENOTDIR) .NOTDIR else .NOENT;
            return .{ err: bun.sys.Error.fromCode(code, .open).withPath(path) };
        };
        return .{ result: StandaloneHandle{ dir: key } };
    }
    return .{ err: bun.sys.Error.fromCode(.NOENT, .open).withPath(path) };
}

pub struct StandaloneAccessor {
    static fn open(path: [:0]const u8): !Syscall.Maybe(StandaloneHandle) {
        return standaloneOpenResolved(path);
    }

    static fn openat(handle: StandaloneHandle, path: [:0]const u8): !Syscall.Maybe(StandaloneHandle) {
        if (ResolvePath.Platform.auto.isAbsolute(path)) {
            return standaloneOpenResolved(path);
        }
        let buf: bun.PathBuffer = undefined;
        const parts: [2][]const u8 = [ handle.dir, path ];
        const joined = ResolvePath.joinStringBuf(&buf, &parts, .auto);
        return standaloneOpenResolved(joined);
    }

    static fn statat(handle: StandaloneHandle, path: [:0]const u8): Syscall.Maybe(bun.Stat) {
        let buf: bun.PathBuffer = undefined;
        let resolved: []const u8 = path;
        if (!ResolvePath.Platform.auto.isAbsolute(path)) {
            const parts: [2][]const u8 = [ handle.dir, path ];
            resolved = ResolvePath.joinStringBuf(&buf, &parts, .auto);
        }
        if (graph := bun.StandaloneModuleGraph.get()) {
            if (st := graph.stat(resolved)) {
                return .{ result: st };
            }
        }
        return .{ err: bun.sys.Error.fromCode(.NOENT, .fstatat).withPath(resolved) };
    }

    static fn lstatat(handle: StandaloneHandle, path: [:0]const u8): Syscall.Maybe(bun.Stat) {
        return statat(handle, path);
    }

    static fn close(_: StandaloneHandle): (Syscall.Error)? {
        return null;
    }

    static fn getcwd(path_buf: *bun.PathBuffer): Syscall.Maybe([]const u8) {
        if (dir := bun.Global.workingDirectoryInExecutable()) {
            if (dir.len <= path_buf.len) {
                @memcpy(path_buf[0..dir.len], dir);
                return .{ result: path_buf[0..dir.len] };
            }
        }
        return .{ err: bun.sys.Error.fromCode(.NOENT, .getcwd) };
    }

    pub const count_fds = false;
    pub const Handle = StandaloneHandle;
    pub const DirIter = StandaloneDirIter;
}

pub union(enum) AnyGlobWalker {
    fs: *GlobWalker,
    standalone: *StandaloneGlobWalker,

    fn walk(*_): !Syscall.Maybe(void) {
        return switch (_) {
            .fs w => w.walk(),
            .standalone w => w.walk(),
        };
    }

    fn matchedPathsKeys(*_): []const BunString {
        return switch (_) {
            .fs w => w.matchedPaths.keys(),
            .standalone w => w.matchedPaths.keys(),
        };
    }

    fn deinit(*_, alloc: Allocator) {
        switch (_) {
            .fs w => {
                w.deinit(true);
                unsafe { alloc.destroy(w); }
            },
            .standalone w => {
                w.deinit(true);
                unsafe { alloc.destroy(w); }
            },
        }
    }
}
const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const ZigString = jsc.ZigString;
const ArgumentsSlice = jsc.CallFrame.ArgumentsSlice;

const MAX_PATH_BYTES_2 = bun.MAX_PATH_BYTES * 2;

pub struct DeinitGuard<T> {
    ptr: (*T)?,
    ~init() {
        if (p := _.ptr) {
            p.deinit();
        }
    }
}

pub struct DerefGuard<T> {
    ptr: (*T)?,
    ~init() {
        if (p := _.ptr) {
            p.deref();
        }
    }
}

pub struct DestroyGuard<T> {
    alloc: Allocator,
    ptr: (*T)?,
    ~init() {
        if (p := _.ptr) {
            unsafe { _.alloc.destroy(p); }
        }
    }
}

pub struct GlobWalkerGuard {
    alloc: Allocator,
    walker: AnyGlobWalker?,
    ~init() {
        if (*w := _.walker) {
            w.deinit(_.alloc);
        }
    }
}

pub struct ScanOpts {
    cwd: ([]const u8)? = null,
    dot: bool = false,
    absolute: bool = false,
    only_files: bool = true,
    follow_symlinks: bool = false,
    error_on_broken_symlinks: bool = false,

    static fn parseCWD(globalThis: *JSGlobalObject, allocator: std.mem.Allocator, cwdVal: jsc.JSValue, absolute: bool, comptime fnName: string): bun.JSError![]const u8 {
        let cwd_string: bun.String = (bun.String.fromJS(cwdVal, globalThis))?;
        let _cwd_guard = DerefGuard<bun.String>{ ptr: unsafe { &cwd_string } };
        if (cwd_string.isEmpty()) return "";

        const cwd_str: []const u8 = cwd_str: {
            let cwd_utf8 = cwd_string.toUTF8WithoutRef(allocator);
            if (std.mem.indexOfScalar(u8, cwd_utf8.slice(), 0) != null) {
                let _utf8_guard = DeinitGuard<@TypeOf(cwd_utf8)>{ ptr: unsafe { &cwd_utf8 } };
                return globalThis.ERR(.INVALID_ARG_VALUE, "The argument 'cwd' must be a string without null bytes. Received {f}", [ bun.fmt.quote(cwd_utf8.slice()) ]).throw();
            }

            // If its absolute return as is
            if (ResolvePath.Platform.auto.isAbsolute(cwd_utf8.slice())) {
                const cloned = cwd_utf8.cloneIfBorrowed(allocator)?;
                break :cwd_str cloned.slice();
            }

            let _utf8_guard = DeinitGuard<@TypeOf(cwd_utf8)>{ ptr: unsafe { &cwd_utf8 } };
            if (cwd_utf8.slice().len > bun.MAX_PATH_BYTES) {
                return globalThis.throw("{s}: invalid `cwd`, longer than {d} bytes", [ fnName, bun.MAX_PATH_BYTES ]);
            }
            let path_buf2: [MAX_PATH_BYTES_2]u8 = undefined;

            if (!absolute) {
                let joined: []const u8 = undefined;
                if (dir := bun.Global.workingDirectoryInExecutable()) {
                    const parts_exe: [2][]const u8 = [ dir, cwd_utf8.slice() ];
                    joined = ResolvePath.joinStringBuf(&path_buf2, &parts_exe, .auto);
                } else {
                    const parts: [1][]const u8 = [ cwd_utf8.slice() ];
                    joined = ResolvePath.joinStringBuf(&path_buf2, &parts, .auto);
                }
                break :cwd_str unsafe { (allocator.dupe(u8, joined))? };
            }

            // Convert to an absolute path
            let path_buf: bun.PathBuffer = undefined;
            let cwd: []const u8 = undefined;
            if (dir := bun.Global.workingDirectoryInExecutable()) {
                cwd = dir;
            } else {
                cwd = switch (bun.sys.getcwd((&path_buf))) {
                    .result c => c,
                    .err e => {
                        const errJs = e.toJS(globalThis)?;
                        return globalThis.throwValue(errJs);
                    },
                };
            }

            const joined = ResolvePath.joinStringBuf(&path_buf2, &[
                cwd,
                cwd_utf8.slice(),
            ], .auto);
            break :cwd_str unsafe { (allocator.dupe(u8, joined))? };
        };

        if (cwd_str.len > bun.MAX_PATH_BYTES) {
            return globalThis.throw("{s}: invalid `cwd`, longer than {d} bytes", [ fnName, bun.MAX_PATH_BYTES ]);
        }

        return cwd_str;
    }

    static fn fromJS(globalThis: *JSGlobalObject, arguments: *ArgumentsSlice, comptime fnName: []const u8, arena_alloc: *Arena): bun.JSError!ScanOpts? {
        const optsObjOpt = arguments.nextEat();
        if (optsObjOpt == null) return null;
        const optsObj: JSValue = optsObjOpt.?;
        let out = ScanOpts{};
        if (optsObj.isUndefinedOrNull()) return out;
        if (optsObj.isString() || optsObj.isStringObjectLike()) {
            const result = parseCWD(globalThis, arena_alloc.allocator(), optsObj, out.absolute, fnName)?;
            if (result.len > 0) {
                out.cwd = result;
            }
            return out;
        }
        if (!optsObj.isObject()) {
            return globalThis.ERR(.INVALID_ARG_TYPE, "GlobScanOptions must be an object", {}).throw();
        }

        if (only_files := optsObj.getOwn(globalThis, "onlyFiles")?) {
            if (!only_files.isUndefinedOrNull()) {
                out.only_files = only_files.toBoolean();
            }
        }

        if (error_on_broken_symlinks := optsObj.getOwn(globalThis, "throwErrorOnBrokenSymlink")?) {
            if (!error_on_broken_symlinks.isUndefinedOrNull()) {
                out.error_on_broken_symlinks = error_on_broken_symlinks.toBoolean();
            }
        }

        if (follow_symlinks := optsObj.getOwn(globalThis, "followSymlinks")?) {
            if (!follow_symlinks.isUndefinedOrNull()) {
                out.follow_symlinks = follow_symlinks.toBoolean();
            }
        }

        if (absolute := optsObj.getOwn(globalThis, "absolute")?) {
            if (!absolute.isUndefinedOrNull()) {
                out.absolute = absolute.toBoolean();
            }
        }

        let cwd_val: jsc.JSValue? = null;
        if (cwdVal := optsObj.getOwn(globalThis, "cwd")?) {
            if (!cwdVal.isUndefinedOrNull()) {
                if (!cwdVal.isString() && !cwdVal.isStringObjectLike()) {
                    return globalThis.ERR(.INVALID_ARG_TYPE, "GlobScanOptions.cwd must be a string", {}).throw();
                }
                cwd_val = cwdVal;
            }
        }

        if (dot := optsObj.getOwn(globalThis, "dot")?) {
            if (!dot.isUndefinedOrNull()) {
                out.dot = dot.toBoolean();
            }
        }

        if (cwdVal := cwd_val) {
            const result = parseCWD(globalThis, arena_alloc.allocator(), cwdVal, out.absolute, fnName)?;
            if (result.len > 0) {
                out.cwd = result;
            }
        }

        return out;
    }
}

pub union(enum) WalkTaskErr {
    syscall: Syscall.Error,
    unknown: anyerror,

    fn toJS(globalThis: *JSGlobalObject): bun.JSError!JSValue {
        return switch (_) {
            .syscall e => e.toJS(globalThis)?,
            .unknown e => ZigString.fromBytes(@errorName(e)).toJS(globalThis),
        };
    }
}



pub struct WalkTask {
    walker: AnyGlobWalker,
    alloc: Allocator,
    e: WalkTaskErr? = null,
    global: *jsc.JSGlobalObject,
    has_pending_activity: *std.atomic.Value(usize),

    pub const Err = WalkTaskErr;
    pub const AsyncGlobWalkTask = jsc.ConcurrentPromiseTask(WalkTask);

    static fn globWalkResultToJS(globWalk: *AnyGlobWalker, globalThis: *JSGlobalObject): bun.JSError!JSValue {
        const keys = globWalk.matchedPathsKeys();
        if (keys.len == 0) {
            return jsc.JSValue.createEmptyArray(globalThis, 0);
        }

        return BunString.toJSArray(globalThis, keys);
    }

    static fn create(
        globalThis: *jsc.JSGlobalObject,
        alloc: Allocator,
        globWalker: AnyGlobWalker,
        has_pending_activity: *std.atomic.Value(usize),
    ): !*AsyncGlobWalkTask {
        const walkTask = unsafe { alloc.create(WalkTask)? };
        walkTask.* = WalkTask{
            walker: globWalker,
            alloc: alloc,
            global: globalThis,
            has_pending_activity: has_pending_activity,
        };
        return AsyncGlobWalkTask.createOnJSThread(alloc, globalThis, walkTask);
    }

    fn run(*_) {
        defer decrPendingActivityFlag(_.has_pending_activity);
        const result = _.walker.walk() catch err_val => {
            _.e = WalkTaskErr{ unknown: err_val };
            return;
        };
        switch (result) {
            .err e => {
                _.e = WalkTaskErr{ syscall: e };
            },
            .result => {},
        }
    }

    fn then(*_, promise: *jsc.JSPromise): bun.JSTerminated!void {
        let _self_guard = DeinitGuard<WalkTask>{ ptr: _ };

        if (task_err := _.e) {
            let mut_err = task_err;
            (promise.rejectWithAsyncStack(_.global, mut_err.toJS(_.global)))?;
            return;
        }

        const jsStrings = (WalkTask.globWalkResultToJS(&_.walker, _.global)) catch {
            return promise.reject(_.global, error.JSError);
        };
        promise.resolve(_.global, jsStrings)?;
    }

    fn deinit(*_) {
        _.walker.deinit(_.alloc);
        unsafe {
            _.alloc.destroy(_);
        }
    }
}



fn incrPendingActivityFlag(has_pending_activity: *std.atomic.Value(usize)) {
    * = has_pending_activity.fetchAdd(1, .seq_cst);
}

fn decrPendingActivityFlag(has_pending_activity: *std.atomic.Value(usize)) {
    * = has_pending_activity.fetchSub(1, .seq_cst);
}

@root struct Glob {
    pub const js = jsc.Codegen.JSGlob;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;

    pattern: []const u8,
    has_pending_activity: std.atomic.Value(usize) = std.atomic.Value(usize).init(0),

    fn makeGlobWalker(
        *_,
        globalThis: *JSGlobalObject,
        arguments: *ArgumentsSlice,
        comptime fnName: []const u8,
        alloc: Allocator,
        arena_alloc: *Arena,
    ): bun.JSError!AnyGlobWalker? {
        if (std.mem.indexOfScalar(u8, _.pattern, 0) != null) {
            return globalThis.ERR(.INVALID_ARG_VALUE, "The argument 'pattern' must be a string without null bytes. Received {f}", [ bun.fmt.quote(_.pattern) ]).throw();
        }
        const matchOptsOpt = (ScanOpts.fromJS(globalThis, arguments, fnName, arena_alloc))?;
        if (matchOptsOpt == null) return null;
        const matchOpts = matchOptsOpt.?;
        const cwd = matchOpts.cwd ?? bun.Global.workingDirectoryInExecutable();
        const dot = matchOpts.dot;
        const absolute = matchOpts.absolute;
        const follow_symlinks = matchOpts.follow_symlinks;
        const error_on_broken_symlinks = matchOpts.error_on_broken_symlinks;
        const only_files = matchOpts.only_files;

        const pattern_is_absolute = ResolvePath.Platform.auto.isAbsolute(_.pattern);
        let in_standalone_graph = false;
        if (graph := bun.StandaloneModuleGraph.get()) {
            if (pattern_is_absolute) {
                const literal = std.mem.indexOfAny(u8, _.pattern, "*?[{") ?? _.pattern.len;
                const folder = std.mem.lastIndexOfAny(u8, _.pattern[0..literal], "/\\") ?? 0;
                in_standalone_graph = bun.StandaloneModuleGraph.isBunStandaloneFilePath(_.pattern) || graph.findDir(_.pattern[0..folder]);
            } else if (c := cwd) {
                in_standalone_graph = bun.StandaloneModuleGraph.isBunStandaloneFilePath(c) || graph.findDir(c);
            }
        }

        if (in_standalone_graph) {
            let sw = unsafe { alloc.create(StandaloneGlobWalker)? };
            let _sw_guard = DestroyGuard<StandaloneGlobWalker>{ alloc: alloc, ptr: sw };
            sw.* = StandaloneGlobWalker{};
            if (cwd_ := cwd) {
                switch ((sw.initWithCwd(
                    arena_alloc,
                    _.pattern,
                    cwd_,
                    dot,
                    absolute,
                    follow_symlinks,
                    error_on_broken_symlinks,
                    only_files,
                ))?) {
                    .err e => {
                        return globalThis.throwValue((e.toJS(globalThis))?);
                    },
                    else => {},
                }
                _sw_guard.ptr = null;
                return AnyGlobWalker{ standalone: sw };
            }
            switch ((sw.init(
                arena_alloc,
                _.pattern,
                dot,
                absolute,
                follow_symlinks,
                error_on_broken_symlinks,
                only_files,
            ))?) {
                .err e => {
                    return globalThis.throwValue((e.toJS(globalThis))?);
                },
                else => {},
            }
            _sw_guard.ptr = null;
            return AnyGlobWalker{ standalone: sw };
        }

        let globWalker = unsafe { alloc.create(GlobWalker)? };
        let _walker_guard = DestroyGuard<GlobWalker>{ alloc: alloc, ptr: globWalker };
        globWalker.* = GlobWalker{};

        if (cwd != null) {
            switch ((globWalker.initWithCwd(
                arena_alloc,
                _.pattern,
                cwd.?,
                dot,
                absolute,
                follow_symlinks,
                error_on_broken_symlinks,
                only_files,
            ))?) {
                .err e => {
                    return globalThis.throwValue((e.toJS(globalThis))?);
                },
                else => {},
            }
            _walker_guard.ptr = null;
            return AnyGlobWalker{ fs: globWalker };
        }

        switch ((globWalker.init(
            arena_alloc,
            _.pattern,
            dot,
            absolute,
            follow_symlinks,
            error_on_broken_symlinks,
            only_files,
        ))?) {
            .err e => {
                return globalThis.throwValue((e.toJS(globalThis))?);
            },
            else => {},
        }
        _walker_guard.ptr = null;
        return AnyGlobWalker{ fs: globWalker };
    }

    static fn constructor(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!*Glob {
        const arguments_ = callframe.arguments_old(1);
        let arguments = jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments_.slice());
        let _args_guard = DeinitGuard<ArgumentsSlice>{ ptr: unsafe { &arguments } };
        const pat_arg_opt = arguments.nextEat();
        if (pat_arg_opt == null) {
            return globalThis.ERR(.INVALID_ARG_TYPE, "pattern must be a string", {}).throw();
        }
        const pat_arg: JSValue = pat_arg_opt.?;

        if (!pat_arg.isString()) {
            return globalThis.ERR(.INVALID_ARG_TYPE, "pattern must be a string", {}).throw();
        }

        const pat_slice = pat_arg.toSliceClone(globalThis)?;
        const pat_str: []const u8 = pat_slice.slice();

        return bun.new(Glob, Glob{ pattern: pat_str });
    }

    @callconv("c")
    static fn finalize(client: *Glob) {
        unsafe { bun.default_allocator.free(client.pattern); }
        bun.destroy(client);
    }

    @callconv("c")
    static fn hasPendingActivity(client: *Glob): bool {
        return client.has_pending_activity.load(.seq_cst) > 0;
    }

    static fn __scan(client: *Glob, globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const alloc = bun.default_allocator;

        const arguments_ = callframe.arguments_old(1);
        let arguments = jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments_.slice());
        let _args_guard = DeinitGuard<ArgumentsSlice>{ ptr: unsafe { &arguments } };

        let arena_alloc = std.heap.ArenaAllocator.init(alloc);
        const globWalkerOpt = client.makeGlobWalker(globalThis, unsafe { &arguments }, "scan", alloc, unsafe { &arena_alloc }) catch e => {
            arena_alloc.deinit();
            return e;
        };
        if (globWalkerOpt == null) {
            arena_alloc.deinit();
            return jsc.JSValue.js_undefined;
        }
        let globWalker = globWalkerOpt.?;

        incrPendingActivityFlag(&client.has_pending_activity);
        let task = WalkTask.create(globalThis, alloc, globWalker, &client.has_pending_activity) catch {
            decrPendingActivityFlag(&client.has_pending_activity);
            globWalker.deinit(alloc);
            return globalThis.throwOutOfMemory();
        };
        task.schedule();

        return task.promise.value();
    }

    static fn __scanSync(client: *Glob, globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const alloc = bun.default_allocator;

        const arguments_ = callframe.arguments_old(1);
        let arguments = jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments_.slice());
        let _args_guard = DeinitGuard<ArgumentsSlice>{ ptr: unsafe { &arguments } };

        let arena_alloc = std.heap.ArenaAllocator.init(alloc);
        const globWalkerOpt = client.makeGlobWalker(globalThis, unsafe { &arguments }, "scanSync", alloc, unsafe { &arena_alloc }) catch e => {
            arena_alloc.deinit();
            return e;
        };
        if (globWalkerOpt == null) {
            arena_alloc.deinit();
            return jsc.JSValue.js_undefined;
        }
        let globWalker = globWalkerOpt.?;
        let _walker_guard = GlobWalkerGuard{ alloc: alloc, walker: globWalker };

        switch ((globWalker.walk())?) {
            .err e => {
                return globalThis.throwValue((e.toJS(globalThis))?);
            },
            .result => {},
        }

        const matchedPaths = WalkTask.globWalkResultToJS(&globWalker, globalThis);

        return matchedPaths;
    }

    static fn match(client: *Glob, globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const alloc = bun.default_allocator;
        let arena_alloc = Arena.init(alloc);
        let _arena_guard = DeinitGuard<Arena>{ ptr: unsafe { &arena_alloc } };

        const arguments_ = callframe.arguments_old(1);
        let arguments = jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments_.slice());
        let _args_guard = DeinitGuard<ArgumentsSlice>{ ptr: unsafe { &arguments } };
        const str_arg_opt = arguments.nextEat();
        if (str_arg_opt == null) {
            return globalThis.ERR(.INVALID_ARG_TYPE, "str must be a string", {}).throw();
        }
        const str_arg = str_arg_opt.?;

        if (!str_arg.isString()) {
            return globalThis.ERR(.INVALID_ARG_TYPE, "str must be a string", {}).throw();
        }

        let str = str_arg.toSlice(globalThis, arena_alloc.allocator())?;
        let _str_guard = DeinitGuard<@TypeOf(str)>{ ptr: unsafe { &str } };

        return jsc.JSValue.jsBoolean(bun.glob.match(client.pattern, str.slice()).matches());
    }
}
