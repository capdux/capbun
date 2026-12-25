// Source: bun-v1.5.0 src/bundler/aot/native_plugins.rs | Eco: decouple
//! Native `onBeforeParse` plugin hook execution for AOT compilation.

import ism from "../input_source_map.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;

pub err NativePluginError { Failed }

pub enum SourceOrigin: u8 { File = 0, Plugin = 1 }

pub enum Loader: u8 { Js = 0, Jsx = 1, Ts = 2, Tsx = 3, Css = 4, Json = 5, File = 6, Other = 7 }

pub enum LoadedKind: u8 { Source = 0, Deferred = 1, NotFound = 2 }

pub struct Loaded {
    kind: LoadedKind = .NotFound,
    contents: OwnedBytes = OwnedBytes.init(),
    loader: Loader = .Js,
    origin: SourceOrigin = .File,
    resolve_dir: OwnedBytes = OwnedBytes.init(),
    static fn source(data: []const u8, loader: Loader, origin: SourceOrigin): Loaded {
        return Loaded{
            kind: .Source,
            contents: OwnedBytes.fromSlice(data),
            loader: loader,
            origin: origin,
            resolve_dir: OwnedBytes.init(),
        };
    }
    static fn deferred(): Loaded { return Loaded{ kind: .Deferred }; }
    static fn notFound(): Loaded { return Loaded{ kind: .NotFound }; }
    ~init() { _.contents.~init(); _.resolve_dir.~init(); }
}

pub struct ModuleName {
    namespace: []const u8 = "file",
    path: []const u8 = "",
}

pub struct PluginLog {
    errors: usize = 0,
    messages: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    fn hasErrors(): bool { return _.errors > 0; }
    fn addError(*_, msg: []const u8) {
        _.errors += 1;
        _.messages.append(OwnedBytes.fromSlice(msg));
    }
    fn appendTo(*_, dst: *PluginLog) {
        dst.errors += _.errors;
        for (m of _.messages.slice()) { dst.messages.append(OwnedBytes.fromSlice(m.slice())); }
        _.errors = 0;
        _.messages.~init();
        _.messages = OwnedList<OwnedBytes>.init();
    }
    ~init() { _.messages.~init(); }
}

pub struct NativePluginContext {
    has_on_before_parse: bool = false,
    bundle_ptr: *!? = null,
}

pub struct PluginParseTask {
    path: []const u8 = "",
    namespace: []const u8 = "file",
    carrier: *!? = null,
    contents: []const u8 = "",
    loader: Loader = .Js,
}

pub enum PluginHookStatus: u8 { OkUnchanged = 0, OkFromPlugin = 1, Error = 2 }

pub struct PluginHookResult {
    status: PluginHookStatus = .OkUnchanged,
    contents: OwnedBytes = OwnedBytes.init(),
    error_name: []const u8 = "",
    ~init() { _.contents.~init(); }
}

pub const GetCodeForParseTaskFn = *const fn (*PluginParseTask, *PluginLog, *Loader) PluginHookResult;

pub fn hasBeforeParsePlugins(context: NativePluginContext): bool {
    return context.has_on_before_parse;
}

pub fn createTask(
    context: NativePluginContext,
    module: ModuleName,
    contents: []const u8,
    loader: Loader,
): PluginParseTask {
    return PluginParseTask{
        path: module.path,
        namespace: module.namespace,
        carrier: context.bundle_ptr,
        contents: contents,
        loader: loader,
    };
}

fn formatPluginError(error_name: []const u8, path: []const u8): OwnedBytes {
    let out = OwnedBytes.fromSlice(error_name);
    out.appendSlice(" in a native plugin for \"");
    out.appendSlice(path);
    out.push('"');
    return move out;
}

fn runPlugins(
    task: *PluginParseTask,
    initial_loader: Loader,
    log: *PluginLog,
    hook_fn: GetCodeForParseTaskFn?,
): (Loaded?)!NativePluginError {
    if (hook_fn == null) return null;
    const cb = hook_fn.?;
    let active_loader = initial_loader;
    let res = cb(task, log, *active_loader);
    if (res.status == .OkFromPlugin) {
        return Loaded{
            kind: .Source,
            contents: move res.contents,
            loader: active_loader,
            origin: .Plugin,
            resolve_dir: OwnedBytes.init(),
        };
    }
    if (res.status == .OkUnchanged) return null;
    if (!log.hasErrors()) {
        const msg = formatPluginError(res.error_name, task.path);
        log.addError(msg.slice());
    }
    return error.Failed;
}

pub fn runBeforeParse(
    context: NativePluginContext,
    module: ModuleName,
    move loaded: Loaded,
    log: *PluginLog,
    hook_fn: GetCodeForParseTaskFn?,
): Loaded!NativePluginError {
    if (loaded.kind == .Source && loaded.origin == .File && hasBeforeParsePlugins(context)) {
        // `get_code_for_parse_task` blames the plugin for every error that is already in its log.
        let plugin_log = PluginLog{};
        let task = createTask(context, module, loaded.contents.slice(), loaded.loader);
        const changed = runPlugins(*task, loaded.loader, *plugin_log, hook_fn);
        plugin_log.appendTo(log);
        const opt_loaded = changed?;
        if (replacement := opt_loaded) {
            return move replacement;
        }
    }
    return move loaded;
}

/// Self-check verifying that builds without native plugins leave inputs untouched.
pub fn verifyWithoutNativePlugins(): bool {
    const ctx = NativePluginContext{ has_on_before_parse: false, bundle_ptr: null };
    if (hasBeforeParsePlugins(ctx)) return false;
    const mod_name = ModuleName{ namespace: "file", path: "/project/a.ts" };
    let log = PluginLog{};
    const src = Loaded.source("let a;", .Ts, .Plugin);
    const r1 = runBeforeParse(ctx, mod_name, move src, *log, null) catch return false;
    if (r1.kind != .Source || r1.origin != .Plugin || !std.mem.eql(u8, r1.contents.slice(), "let a;")) return false;
    const r2 = runBeforeParse(ctx, mod_name, Loaded.deferred(), *log, null) catch return false;
    if (r2.kind != .Deferred) return false;
    const r3 = runBeforeParse(ctx, mod_name, Loaded.notFound(), *log, null) catch return false;
    if (r3.kind != .NotFound) return false;
    return !log.hasErrors();
}
