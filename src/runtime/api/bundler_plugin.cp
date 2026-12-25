// Source: bun-v1.5.0 src/runtime/api/bundler_plugin.rs | Eco: bun-only

//! What `BundlerPlugin.ts` asks about a request, or adds to it, before it answers.

pub type JSValue = i64;
pub type JSGlobalObjectHandle = *!?;
pub type JsLocalHandle = *!?;
pub type JsScopeHandle = *!?;
pub type PluginHandle = *!?;
pub type ResolveHandle = *!?;
pub type LoadHandle = *!?;
pub type BundleV2Handle = *!?;
pub type LogHandle = *!?;
pub type PluginMessagesHandle = *!?;
pub type PluginMessageHandle = *!?;
pub type PluginLocationHandle = *!?;
pub type WithHandle = *!?;
pub type PluginResolutionHandle = *!?;

pub const BAKE_BUILD_ID: u32 = 0;

pub err BundlerPluginError {
    JsException,
}

pub enum LogKind: u8 {
    Err = 0,
    Warn = 1,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)?,
    len: usize,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct LocationFields {
    has_location: bool,
    file: RawSlice,
    namespace: RawSlice,
    line_text: RawSlice,
    has_length: bool,
    length: f64,
    has_line: bool,
    line: f64,
    has_column: bool,
    column: f64,
}

@c pub struct ResolvedInfo {
    found: bool,
    path: RawSlice,
    namespace: RawSlice,
    suffix: RawSlice,
    external: bool,
    is_side_effect_free: bool,
}

pub @c {
    /// Null once the request is answered or cancelled.
    fn JSBundlerPlugin__heldRequest(plugin: JSValue, id: u64, is_load: bool): *!?;
    fn JSBundlerPlugin__releasePluginData(plugin: JSValue, build_id: u32);

    fn Bun__BP__freeBytes(ptr: ([*]u8!)?, len: usize);
    fn Bun__BP__jsLocalToJs(local: JsLocalHandle): JSValue;
    fn Bun__BP__jsScopeGlobal(scope: JsScopeHandle): JSGlobalObjectHandle;
    fn Bun__BP__jsValueFromPlugin(plugin: PluginHandle): JSValue;
    fn Bun__BP__jsValueGetProperty(
        val: JSValue,
        global: JSGlobalObjectHandle,
        key_ptr: ([*]const u8!)?,
        key_len: usize,
        out_val: *JSValue!,
        out_found: *bool!,
    ): bool;
    fn Bun__BP__jsValueCallNoArgs(
        fn_val: JSValue,
        global: JSGlobalObjectHandle,
        this_val: JSValue,
    ): bool;

    fn Bun__BP__pluginMessagesFromJs(
        global: JSGlobalObjectHandle,
        val: JSValue,
        out_msgs: *PluginMessagesHandle!,
    ): bool;
    fn Bun__BP__pluginMessagesDrop(msgs: PluginMessagesHandle);
    fn Bun__BP__pluginMessagesListLen(msgs: PluginMessagesHandle, is_errors: bool): usize;
    fn Bun__BP__pluginMessagesEntryIsText(msgs: PluginMessagesHandle, is_errors: bool, idx: usize): bool;
    fn Bun__BP__pluginMessagesEntryText(
        msgs: PluginMessagesHandle,
        is_errors: bool,
        idx: usize,
        out: *RawSlice!,
    );
    fn Bun__BP__pluginMessagesEntryLocation(
        msgs: PluginMessagesHandle,
        is_errors: bool,
        idx: usize,
        out: *LocationFields!,
    );
    fn Bun__BP__pluginMessagesEntryNoteCount(msgs: PluginMessagesHandle, is_errors: bool, idx: usize): usize;
    fn Bun__BP__pluginMessagesEntryNoteText(
        msgs: PluginMessagesHandle,
        is_errors: bool,
        idx: usize,
        note_idx: usize,
        out: *RawSlice!,
    );
    fn Bun__BP__pluginMessagesEntryNoteLocation(
        msgs: PluginMessagesHandle,
        is_errors: bool,
        idx: usize,
        note_idx: usize,
        out: *LocationFields!,
    );

    fn Bun__BP__logInit(): LogHandle;
    fn Bun__BP__logDrop(log: LogHandle);
    fn Bun__BP__logAddMsg(
        log: LogHandle,
        kind: u8,
        text_ptr: ([*]const u8!)?,
        text_len: usize,
        has_loc: bool,
        file_ptr: ([*]const u8!)?,
        file_len: usize,
        ns_ptr: ([*]const u8!)?,
        ns_len: usize,
        line_text_ptr: ([*]const u8!)?,
        line_text_len: usize,
        length: usize,
        line: i32,
        column: i32,
    ): usize;
    fn Bun__BP__logAddNoteToMsg(
        log: LogHandle,
        msg_idx: usize,
        text_ptr: ([*]const u8!)?,
        text_len: usize,
        has_loc: bool,
        file_ptr: ([*]const u8!)?,
        file_len: usize,
        ns_ptr: ([*]const u8!)?,
        ns_len: usize,
        line_text_ptr: ([*]const u8!)?,
        line_text_len: usize,
        length: usize,
        line: i32,
        column: i32,
    );
    fn Bun__BP__logToJsArray(
        log: LogHandle,
        global: JSGlobalObjectHandle,
        out_val: *JSValue!,
    ): bool;
    fn Bun__BP__logHasErrors(log: LogHandle): bool;
    fn Bun__BP__logAddCouldNotResolve(log: LogHandle, path_ptr: ([*]const u8!)?, path_len: usize);

    fn Bun__BP__resolveBundle(req: ResolveHandle): BundleV2Handle;
    fn Bun__BP__loadBundle(req: LoadHandle): BundleV2Handle;
    fn Bun__BP__resolveAppendLog(req: ResolveHandle, log: LogHandle);
    fn Bun__BP__loadAppendLog(req: LoadHandle, log: LogHandle);
    fn Bun__BP__resolveImportAttributes(req: ResolveHandle): WithHandle;
    fn Bun__BP__loadImportAttributes(req: LoadHandle): WithHandle;
    fn Bun__BP__loadIsRedundantType(req: LoadHandle, ptr: ([*]const u8!)?, len: usize): bool;
    fn Bun__BP__loadSetReadsAttributes(req: LoadHandle);
    fn Bun__BP__loadSuffix(req: LoadHandle, out: *RawBytes!);
    fn Bun__BP__resolvePluginDataIndex(req: ResolveHandle, out_idx: *u32!): bool;
    fn Bun__BP__loadPluginDataIndex(req: LoadHandle, out_idx: *u32!): bool;
    fn Bun__BP__bundleTakeFreePluginData(bundle: BundleV2Handle, out_idx: *u32!): bool;
    fn Bun__BP__resolveSetReturnedData(req: ResolveHandle, idx: u32);
    fn Bun__BP__loadSetReturnedData(req: LoadHandle, idx: u32);
    fn Bun__BP__bundleBuildId(bundle: BundleV2Handle): u32;
    fn Bun__BP__resolveForPlugin(
        is_load: bool,
        req: *!?,
        resolve_dir_ptr: ([*]const u8!)?,
        resolve_dir_len: usize,
        path_ptr: ([*]const u8!)?,
        path_len: usize,
        kind: u8,
        log: LogHandle,
        out: *ResolvedInfo!,
    );
    fn Bun__BP__buildPluginResolution(
        resolved: *const ResolvedInfo!,
        log: LogHandle,
    ): PluginResolutionHandle;
}

fn sliceFromRaw(raw: RawSlice): []const u8 {
    if (raw.len == 0) return "";
    if (p := raw.ptr) {
        return unsafe { p[0..raw.len] };
    }
    return "";
}

fn ptrOrNull(s: []const u8): ([*]const u8!)? {
    return if (s.len == 0) null else s.ptr;
}

/// Owned `Log` handle with deterministic RAII cleanup.
pub struct LogGuard {
    handle: LogHandle = null,

    static fn create(): LogGuard {
        return LogGuard{ handle: unsafe { Bun__BP__logInit() } };
    }

    fn take(*_): LogHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__BP__logDrop(h); }
        }
    }
}

struct PluginMessagesGuard {
    handle: PluginMessagesHandle = null,

    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__BP__pluginMessagesDrop(h); }
        }
    }
}

/// Owned byte buffer with deterministic RAII cleanup.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,

    static fn fromRaw(raw: RawBytes): OwnedBytes {
        return OwnedBytes{ ptr: raw.ptr, len: raw.len };
    }

    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len] };
        }
        return "";
    }

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__BP__freeBytes(p, n); }
        }
    }
}

enum HeldRequestKind: u8 {
    Resolve = 0,
    Load = 1,
}

struct HeldRequest {
    kind: HeldRequestKind = .Resolve,
    ptr: *!? = null,

    fn bundle(): BundleV2Handle {
        return switch (_.kind) {
            .Resolve => unsafe { Bun__BP__resolveBundle(_.ptr) },
            .Load => unsafe { Bun__BP__loadBundle(_.ptr) },
        };
    }
}

fn acquireRequest(plugin: JsLocalHandle, id: u64): HeldRequest? {
    const js_plugin = unsafe { Bun__BP__jsLocalToJs(plugin) };
    // SAFETY: a held request is the box that `dispatch` handed to this thread, and only its answer takes it back.
    const resolve_ptr = unsafe { JSBundlerPlugin__heldRequest(js_plugin, id, false) };
    if (resolve_ptr != null) {
        return HeldRequest{ kind: .Resolve, ptr: resolve_ptr };
    }
    const load_ptr = unsafe { JSBundlerPlugin__heldRequest(js_plugin, id, true) };
    if (load_ptr != null) {
        return HeldRequest{ kind: .Load, ptr: load_ptr };
    }
    return null;
}

struct ComputedLocation {
    length: usize = 0,
    line: i32 = 0,
    column: i32 = 1,
}

fn computeLocation(loc: LocationFields): ComputedLocation {
    // esbuild's columns start at 0. The caret is printed that far to the right.
    let col: f64 = if (loc.has_column && loc.column > 0.0) loc.column else 0.0;
    if (loc.line_text.len > 0) {
        const max_col = @as(f64, @floatFromInt(loc.line_text.len));
        if (col > max_col) {
            col = max_col;
        }
    }
    let line_val: f64 = if (loc.has_line) loc.line else 0.0;
    if (line_val < 0.0) line_val = 0.0;
    if (line_val > 1.0e9) line_val = 1.0e9;

    let len_val: f64 = if (loc.has_length && loc.length > 0.0) loc.length else 0.0;
    const len_u32 = @as(u32, @intFromFloat(len_val));
    const line_i32 = @as(i32, @intFromFloat(line_val));
    const col_i32 = @as(i32, @intFromFloat(col + 1.0));
    return ComputedLocation{
        length: @as(usize, len_u32),
        line: line_i32,
        column: col_i32,
    };
}

fn appendListToLog(log: LogHandle, messages: PluginMessagesHandle, is_errors: bool) {
    const kind: u8 = if (is_errors) @intFromEnum(LogKind.Err) else @intFromEnum(LogKind.Warn);
    const count = unsafe { Bun__BP__pluginMessagesListLen(messages, is_errors) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        let text_raw = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__BP__pluginMessagesEntryText(messages, is_errors, i, &text_raw); }
        const text = sliceFromRaw(text_raw);

        if (unsafe { Bun__BP__pluginMessagesEntryIsText(messages, is_errors, i) }) {
            * = unsafe {
                Bun__BP__logAddMsg(
                    log,
                    kind,
                    ptrOrNull(text),
                    text.len,
                    false,
                    null,
                    0,
                    null,
                    0,
                    null,
                    0,
                    0,
                    0,
                    0,
                )
            };
        } else {
            let loc = LocationFields{
                has_location: false,
                file: RawSlice{ ptr: null, len: 0 },
                namespace: RawSlice{ ptr: null, len: 0 },
                line_text: RawSlice{ ptr: null, len: 0 },
                has_length: false,
                length: 0.0,
                has_line: false,
                line: 0.0,
                has_column: false,
                column: 0.0,
            };
            unsafe { Bun__BP__pluginMessagesEntryLocation(messages, is_errors, i, &loc); }
            const cl = computeLocation(loc);
            const msg_idx = unsafe {
                Bun__BP__logAddMsg(
                    log,
                    kind,
                    ptrOrNull(text),
                    text.len,
                    loc.has_location,
                    loc.file.ptr,
                    loc.file.len,
                    loc.namespace.ptr,
                    loc.namespace.len,
                    loc.line_text.ptr,
                    loc.line_text.len,
                    cl.length,
                    cl.line,
                    cl.column,
                )
            };

            const note_count = unsafe { Bun__BP__pluginMessagesEntryNoteCount(messages, is_errors, i) };
            let j: usize = 0;
            while (j < note_count) : (j += 1) {
                let note_text_raw = RawSlice{ ptr: null, len: 0 };
                unsafe { Bun__BP__pluginMessagesEntryNoteText(messages, is_errors, i, j, &note_text_raw); }
                const note_text = sliceFromRaw(note_text_raw);
                let note_loc = LocationFields{
                    has_location: false,
                    file: RawSlice{ ptr: null, len: 0 },
                    namespace: RawSlice{ ptr: null, len: 0 },
                    line_text: RawSlice{ ptr: null, len: 0 },
                    has_length: false,
                    length: 0.0,
                    has_line: false,
                    line: 0.0,
                    has_column: false,
                    column: 0.0,
                };
                unsafe { Bun__BP__pluginMessagesEntryNoteLocation(messages, is_errors, i, j, &note_loc); }
                const ncl = computeLocation(note_loc);
                unsafe {
                    Bun__BP__logAddNoteToMsg(
                        log,
                        msg_idx,
                        ptrOrNull(note_text),
                        note_text.len,
                        note_loc.has_location,
                        note_loc.file.ptr,
                        note_loc.file.len,
                        note_loc.namespace.ptr,
                        note_loc.namespace.len,
                        note_loc.line_text.ptr,
                        note_loc.line_text.len,
                        ncl.length,
                        ncl.line,
                        ncl.column,
                    );
                }
            }
        }
    }
}

fn toLog(messages: PluginMessagesHandle): LogGuard {
    const log = LogGuard.create();
    appendListToLog(log.handle, messages, false);
    appendListToLog(log.handle, messages, true);
    return move log;
}

/// What the `onStart` callbacks returned.
pub fn startMessages(global: JSGlobalObjectHandle, plugin: PluginHandle): LogGuard!BundlerPluginError {
    const plugin_val = unsafe { Bun__BP__jsValueFromPlugin(plugin) };
    const key = "startMessages";
    let prop_val: JSValue = 0;
    let found = false;
    if (!unsafe { Bun__BP__jsValueGetProperty(plugin_val, global, key.ptr, key.len, &prop_val, &found) }) {
        return error.JsException;
    }
    if (!found) {
        return LogGuard.create();
    }
    let msgs_handle: PluginMessagesHandle = null;
    if (!unsafe { Bun__BP__pluginMessagesFromJs(global, prop_val, &msgs_handle) }) {
        return error.JsException;
    }
    const msgs_guard = PluginMessagesGuard{ handle: msgs_handle };
    return toLog(msgs_guard.handle);
}

/// For a build that failed before it started. For any other, `runOnEndCallbacks` does this.
pub fn dispose(global: JSGlobalObjectHandle, plugin: JSValue)!BundlerPluginError {
    const key = "dispose";
    let fn_val: JSValue = 0;
    let found = false;
    if (!unsafe { Bun__BP__jsValueGetProperty(plugin, global, key.ptr, key.len, &fn_val, &found) }) {
        return error.JsException;
    }
    if (found) {
        if (!unsafe { Bun__BP__jsValueCallNoArgs(fn_val, global, plugin) }) {
            return error.JsException;
        }
    }
}

pub fn toBuildMessages(
    cx: JsScopeHandle,
    messages: PluginMessagesHandle,
): JSValue!BundlerPluginError {
    const log = toLog(messages);
    const global = unsafe { Bun__BP__jsScopeGlobal(cx) };
    let out_val: JSValue = 0;
    if (!unsafe { Bun__BP__logToJsArray(log.handle, global, &out_val) }) {
        return error.JsException;
    }
    return out_val;
}

pub fn addMessages(plugin: JsLocalHandle, id: u64, messages: PluginMessagesHandle) {
    const log = toLog(messages);
    if (req := acquireRequest(plugin, id)) {
        switch (req.kind) {
            .Resolve => unsafe { Bun__BP__resolveAppendLog(req.ptr, log.handle); },
            .Load => unsafe { Bun__BP__loadAppendLog(req.ptr, log.handle); },
        }
    }
}

pub fn importAttributes(plugin: JsLocalHandle, id: u64): WithHandle {
    let result: WithHandle = null;
    if (req := acquireRequest(plugin, id)) {
        result = switch (req.kind) {
            .Resolve => unsafe { Bun__BP__resolveImportAttributes(req.ptr) },
            .Load => unsafe { Bun__BP__loadImportAttributes(req.ptr) },
        };
    }
    return result;
}

pub fn isRedundantType(plugin: JsLocalHandle, id: u64, value: []const u8): bool {
    if (req := acquireRequest(plugin, id)) {
        if (req.kind == .Load) {
            return unsafe { Bun__BP__loadIsRedundantType(req.ptr, ptrOrNull(value), value.len) };
        }
    }
    return false;
}

pub fn noteAttributesAreRead(plugin: JsLocalHandle, id: u64) {
    if (req := acquireRequest(plugin, id)) {
        if (req.kind == .Load) {
            unsafe { Bun__BP__loadSetReadsAttributes(req.ptr); }
        }
    }
}

pub fn suffix(plugin: JsLocalHandle, id: u64): OwnedBytes {
    if (req := acquireRequest(plugin, id)) {
        if (req.kind == .Load) {
            let raw = RawBytes{ ptr: null, len: 0 };
            unsafe { Bun__BP__loadSuffix(req.ptr, &raw); }
            return OwnedBytes.fromRaw(raw);
        }
    }
    return OwnedBytes{};
}

pub fn pluginDataIndex(plugin: JsLocalHandle, id: u64): u32? {
    if (req := acquireRequest(plugin, id)) {
        let idx: u32 = 0;
        const found = switch (req.kind) {
            .Resolve => unsafe { Bun__BP__resolvePluginDataIndex(req.ptr, &idx) },
            .Load => unsafe { Bun__BP__loadPluginDataIndex(req.ptr, &idx) },
        };
        if (found) return idx;
    }
    return null;
}

/// Where the `pluginData` of the answer goes: in a free place, or else at `end`.
pub fn placePluginData(plugin: JsLocalHandle, id: u64, end: u32): u32 {
    if (req := acquireRequest(plugin, id)) {
        const bundle = req.bundle();
        let idx: u32 = end;
        let free_idx: u32 = 0;
        if (unsafe { Bun__BP__bundleTakeFreePluginData(bundle, &free_idx) }) {
            idx = free_idx;
        }
        switch (req.kind) {
            .Resolve => unsafe { Bun__BP__resolveSetReturnedData(req.ptr, idx); },
            .Load => unsafe { Bun__BP__loadSetReturnedData(req.ptr, idx); },
        }
        return idx;
    }
    return end;
}

let next_build_id_atomic: std.atomic.Value(u32) = std.atomic.Value(u32).init(BAKE_BUILD_ID + 1);

pub fn nextBuildId(): u32 {
    // Relaxed: an id only has to be unique, and publishes no other memory.
    return next_build_id_atomic.fetchAdd(1, .monotonic);
}

pub fn buildId(plugin: JsLocalHandle, id: u64): u32? {
    if (req := acquireRequest(plugin, id)) {
        return unsafe { Bun__BP__bundleBuildId(req.bundle()) };
    }
    return null;
}

/// For the plugins of a server, which outlast its builds.
pub fn releasePluginData(plugin: PluginHandle, build_id: u32) {
    const val = unsafe { Bun__BP__jsValueFromPlugin(plugin) };
    unsafe { JSBundlerPlugin__releasePluginData(val, build_id); }
}

pub fn resolve(
    plugin: JsLocalHandle,
    id: u64,
    path: []const u8,
    resolve_dir: []const u8,
    kind: u8,
): PluginResolutionHandle {
    const log = LogGuard.create();
    let resolved = ResolvedInfo{
        found: false,
        path: RawSlice{ ptr: null, len: 0 },
        namespace: RawSlice{ ptr: null, len: 0 },
        suffix: RawSlice{ ptr: null, len: 0 },
        external: false,
        is_side_effect_free: false,
    };
    if (req := acquireRequest(plugin, id)) {
        unsafe {
            Bun__BP__resolveForPlugin(
                req.kind == .Load,
                req.ptr,
                ptrOrNull(resolve_dir),
                resolve_dir.len,
                ptrOrNull(path),
                path.len,
                kind,
                log.handle,
                &resolved,
            );
        }
    }
    if (!resolved.found && !unsafe { Bun__BP__logHasErrors(log.handle) }) {
        unsafe { Bun__BP__logAddCouldNotResolve(log.handle, ptrOrNull(path), path.len); }
    }
    return unsafe { Bun__BP__buildPluginResolution(&resolved, log.handle) };
}
