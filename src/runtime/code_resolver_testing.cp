// Source: bun-v1.5.0 src/runtime/code_resolver_testing.rs | Eco: bun-only

//! Code resolver host (`DiskWithBuiltinModules`) and test harness for `resolve_computed_specifier` and `describe_code_graph`.

pub type JsScopeHandle = *!?;
pub type JsGlobalHandle = *!?;
pub type VmHandle = *!?;
pub type DiskHandle = *!?;
pub type FileFinderHandle = *!?;
pub type SessionHandle = *!?;
pub type CodeOptionsHandle = *!?;
pub type ResolverHandle = *!?;
pub type JsonHandle = *!?;
pub type LoadedProgramHandle = *!?;
pub type LoadFailureHandle = *!?;

/// Must equal `MAX_FOLDED_STRING_BYTES` in `src/aot/load/fold_inputs.rs`.
pub const MAX_FOLDED_STRING_BYTES: usize = 1 << 16;

pub enum CodeImportKind: u8 {
    EntryPoint = 0,
    Import = 1,
    Require = 2,
}

pub enum ScriptKind: u8 {
    Js = 0,
    Jsx = 1,
    Ts = 2,
    Tsx = 3,
    Json = 4,
    Unknown = 255,
}

pub enum HostResolutionTag: u8 {
    Unclaimed = 0,
    Module = 1,
}

pub struct HostResolution {
    tag: HostResolutionTag = .Unclaimed,
    module_id: u32 = 0,

    static fn unclaimed(): HostResolution {
        return HostResolution{ tag: .Unclaimed, module_id: 0 };
    }

    static fn module(id: u32): HostResolution {
        return HostResolution{ tag: .Module, module_id: id };
    }
}

pub err ResolverTestError {
    OutOfMemory,
    InvalidKind,
    NotInDirectory,
    JsThrown,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)?,
    len: usize,
}

pub @c {
    fn Bun__CodeResTest__allocBytes(len: usize): ([*]u8!)?;
    fn Bun__CodeResTest__freeBytes(ptr: ([*]u8!)?, len: usize);

    fn Bun__CodeResTest__hasCompiler(): bool;
    fn Bun__CodeResTest__scopeGlobal(cx: JsScopeHandle): JsGlobalHandle;
    fn Bun__CodeResTest__globalVm(global: JsGlobalHandle): VmHandle;
    fn Bun__CodeResTest__globalThrow(global: JsGlobalHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__CodeResTest__vmTopLevelDir(vm: VmHandle, out: *RawBytes!);
    fn Bun__CodeResTest__vmPreserveSymlinks(vm: VmHandle): bool;
    fn Bun__CodeResTest__getThreadCount(): usize;

    fn Bun__CodeResTest__fromNative(path_ptr: ([*]const u8!)?, path_len: usize, out: *RawBytes!): bool;
    fn Bun__CodeResTest__toNative(path_ptr: ([*]const u8!)?, path_len: usize, out: *RawBytes!): bool;
    fn Bun__CodeResTest__parentDir(path_ptr: ([*]const u8!)?, path_len: usize, out: *RawBytes!);
    fn Bun__CodeResTest__basename(path_ptr: ([*]const u8!)?, path_len: usize, out: *RawBytes!);
    fn Bun__CodeResTest__inside(
        dir_ptr: ([*]const u8!)?,
        dir_len: usize,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        out: *RawBytes!,
    ): bool;

    fn Bun__CodeResTest__diskHostNew(
        vm: VmHandle,
        threads: usize,
        wd_ptr: ([*]const u8!)?,
        wd_len: usize,
        conds_ptr: ([*]const u8!)?,
        conds_len: usize,
    ): DiskHandle;
    fn Bun__CodeResTest__diskHostDrop(host: DiskHandle);
    fn Bun__CodeResTest__diskHostRealpath(host: DiskHandle, path_ptr: ([*]const u8!)?, path_len: usize, out: *RawBytes!): bool;
    fn Bun__CodeResTest__diskHostIsDir(host: DiskHandle, path_ptr: ([*]const u8!)?, path_len: usize): bool;
    fn Bun__CodeResTest__diskHostThreads(host: DiskHandle): usize;
    fn Bun__CodeResTest__diskHostScriptKind(host: DiskHandle, path_ptr: ([*]const u8!)?, path_len: usize): u8;
    fn Bun__CodeResTest__diskHostModuleName(host: DiskHandle, module_id: u32, out: *RawBytes!): bool;
    fn Bun__CodeResTest__diskHostResolveRuntimeModule(
        host: DiskHandle,
        spec_ptr: ([*]const u8!)?,
        spec_len: usize,
        out_id: *u32!,
    ): bool;

    fn Bun__CodeResTest__sessionNew(): SessionHandle;
    fn Bun__CodeResTest__sessionDrop(session: SessionHandle);
    fn Bun__CodeResTest__codeOptionsFromVm(vm: VmHandle, root_ptr: ([*]const u8!)?, root_len: usize): CodeOptionsHandle;
    fn Bun__CodeResTest__codeOptionsForGraph(
        vm: VmHandle,
        wd_ptr: ([*]const u8!)?,
        wd_len: usize,
        conds_ptr: ([*]const u8!)?,
        conds_len: usize,
    ): CodeOptionsHandle;
    fn Bun__CodeResTest__codeOptionsDrop(opts: CodeOptionsHandle);

    fn Bun__CodeResTest__resolveComputedToJson(
        session: SessionHandle,
        host: DiskHandle,
        code_opts: CodeOptionsHandle,
        importer_ptr: ([*]const u8!)?,
        importer_len: usize,
        dir_ptr: ([*]const u8!)?,
        dir_len: usize,
        prefix_ptr: ([*]const u8!)?,
        prefix_len: usize,
        suffix_ptr: ([*]const u8!)?,
        suffix_len: usize,
        kind: u8,
        out_json: *RawBytes!,
    ): bool;

    fn Bun__CodeResTest__describeCodeGraphToJson(
        session: SessionHandle,
        host: DiskHandle,
        code_opts: CodeOptionsHandle,
        entry_points_ptr: ([*]const u8!)?,
        entry_points_len: usize,
        defines_ptr: ([*]const u8!)?,
        defines_len: usize,
        features_ptr: ([*]const u8!)?,
        features_len: usize,
        max_folded_string_bytes: usize,
        out_json: *RawBytes!,
    ): bool;
}

fn rawSlice(raw: RawBytes): []const u8 {
    if (raw.len == 0) return "";
    if (p := raw.ptr) {
        return unsafe { p[0..raw.len] };
    }
    return "";
}

/// Owned byte buffer with deterministic RAII deallocation.
pub struct OwnedBytes {
    raw: RawBytes = RawBytes{ ptr: null, len: 0 },

    static fn concat2(a: []const u8, b: []const u8): OwnedBytes? {
        const total = a.len + b.len;
        if (total == 0) return OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
        const ptr = unsafe { Bun__CodeResTest__allocBytes(total) };
        if (p := ptr) {
            if (a.len > 0) unsafe { @memcpy(p[0..a.len], a); }
            if (b.len > 0) unsafe { @memcpy(p[a.len..total], b); }
            return OwnedBytes{ raw: RawBytes{ ptr: p, len: total } };
        }
        return null;
    }

    fn slice(): []const u8 {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    ~init() {
        if (p := _.raw.ptr) {
            const n = _.raw.len;
            _.raw.ptr = null;
            _.raw.len = 0;
            unsafe { Bun__CodeResTest__freeBytes(p, n); }
        }
    }
}

/// Owned `DiskWithBuiltinModules` host handle with deterministic RAII deallocation.
pub struct DiskWithBuiltinModules {
    handle: DiskHandle = null,

    static fn create(
        vm: VmHandle,
        thread_count: usize,
        working_directory: []const u8,
        conditions: []const u8,
    ): DiskWithBuiltinModules {
        const eff_threads = if (thread_count == 0) unsafe { Bun__CodeResTest__getThreadCount() } else thread_count;
        const wd_ptr: ([*]const u8!)? = if (working_directory.len == 0) null else working_directory.ptr;
        const c_ptr: ([*]const u8!)? = if (conditions.len == 0) null else conditions.ptr;
        const h = unsafe {
            Bun__CodeResTest__diskHostNew(
                vm,
                eff_threads,
                wd_ptr,
                working_directory.len,
                c_ptr,
                conditions.len,
            )
        };
        return DiskWithBuiltinModules{ handle: h };
    }

    fn realpath(path: []const u8): OwnedBytes? {
        let out = RawBytes{ ptr: null, len: 0 };
        const p: ([*]const u8!)? = if (path.len == 0) null else path.ptr;
        if (!unsafe { Bun__CodeResTest__diskHostRealpath(_.handle, p, path.len, &out) }) {
            return null;
        }
        return OwnedBytes{ raw: out };
    }

    fn isDir(path: []const u8): bool {
        const p: ([*]const u8!)? = if (path.len == 0) null else path.ptr;
        return unsafe { Bun__CodeResTest__diskHostIsDir(_.handle, p, path.len) };
    }

    fn threads(): usize {
        return unsafe { Bun__CodeResTest__diskHostThreads(_.handle) };
    }

    fn scriptKind(path: []const u8): ScriptKind? {
        const p: ([*]const u8!)? = if (path.len == 0) null else path.ptr;
        const raw = unsafe { Bun__CodeResTest__diskHostScriptKind(_.handle, p, path.len) };
        if (raw == 0) return .Js;
        if (raw == 1) return .Jsx;
        if (raw == 2) return .Ts;
        if (raw == 3) return .Tsx;
        if (raw == 4) return .Json;
        if (hasKnownExtension(path)) return null;
        return .Jsx;
    }

    fn resolveCode(kind: CodeImportKind, specifier: []const u8): HostResolution {
        if (kind == .EntryPoint) return HostResolution.unclaimed();
        return _.resolveRuntimeModule(specifier);
    }

    fn resolveRuntimeModule(specifier: []const u8): HostResolution {
        let id: u32 = 0;
        const p: ([*]const u8!)? = if (specifier.len == 0) null else specifier.ptr;
        if (unsafe { Bun__CodeResTest__diskHostResolveRuntimeModule(_.handle, p, specifier.len, &id) }) {
            return HostResolution.module(id);
        }
        return HostResolution.unclaimed();
    }

    fn moduleName(module_id: u32): []const u8 {
        let out = RawBytes{ ptr: null, len: 0 };
        if (!unsafe { Bun__CodeResTest__diskHostModuleName(_.handle, module_id, &out) }) return "";
        if (out.len == 0) return "";
        if (p := out.ptr) return unsafe { p[0..out.len] };
        return "";
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__CodeResTest__diskHostDrop(h); }
        }
    }
}

pub struct OwnedSession {
    handle: SessionHandle = null,

    static fn create(): OwnedSession {
        return OwnedSession{ handle: unsafe { Bun__CodeResTest__sessionNew() } };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__CodeResTest__sessionDrop(h); }
        }
    }
}

pub struct OwnedCodeOptions {
    handle: CodeOptionsHandle = null,

    static fn fromVm(vm: VmHandle, root: []const u8): OwnedCodeOptions {
        const p: ([*]const u8!)? = if (root.len == 0) null else root.ptr;
        return OwnedCodeOptions{ handle: unsafe { Bun__CodeResTest__codeOptionsFromVm(vm, p, root.len) } };
    }

    static fn forGraph(vm: VmHandle, wd: []const u8, conditions: []const u8): OwnedCodeOptions {
        const wp: ([*]const u8!)? = if (wd.len == 0) null else wd.ptr;
        const cp: ([*]const u8!)? = if (conditions.len == 0) null else conditions.ptr;
        return OwnedCodeOptions{
            handle: unsafe { Bun__CodeResTest__codeOptionsForGraph(vm, wp, wd.len, cp, conditions.len) },
        };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__CodeResTest__codeOptionsDrop(h); }
        }
    }
}

fn hasSuffix(text: []const u8, suffix: []const u8): bool {
    if (text.len < suffix.len) return false;
    return std.mem.eql(u8, text[text.len - suffix.len..], suffix);
}

fn hasKnownExtension(path: []const u8): bool {
    return hasSuffix(path, ".js")
        || hasSuffix(path, ".mjs")
        || hasSuffix(path, ".cjs")
        || hasSuffix(path, ".jsx")
        || hasSuffix(path, ".ts")
        || hasSuffix(path, ".mts")
        || hasSuffix(path, ".cts")
        || hasSuffix(path, ".tsx")
        || hasSuffix(path, ".json");
}

pub fn kindName(kind: CodeImportKind): string {
    return switch (kind) {
        .Import => "import",
        .Require => "require",
        .EntryPoint => "entry_point",
    };
}

pub fn resolveComputedSpecifier(
    cx: JsScopeHandle,
    importer_argument: []const u8,
    prefix_argument: []const u8,
    suffix_argument: []const u8,
    kind_argument: []const u8,
): (OwnedBytes?)!ResolverTestError {
    if (!unsafe { Bun__CodeResTest__hasCompiler() }) {
        return null;
    }
    const global = unsafe { Bun__CodeResTest__scopeGlobal(cx) };
    let kind: CodeImportKind = .Import;
    if (std.mem.eql(u8, kind_argument, "import")) {
        kind = .Import;
    } else if (std.mem.eql(u8, kind_argument, "require")) {
        kind = .Require;
    } else {
        if (msg := OwnedBytes.concat2(kind_argument, " is not \"import\" or \"require\"")) {
            const s = msg.slice();
            unsafe { Bun__CodeResTest__globalThrow(global, s.ptr, s.len); }
        }
        return error.InvalidKind;
    }

    const vm = unsafe { Bun__CodeResTest__globalVm(global) };
    let req_imp_raw = RawBytes{ ptr: null, len: 0 };
    const imp_ptr: ([*]const u8!)? = if (importer_argument.len == 0) null else importer_argument.ptr;
    if (!unsafe { Bun__CodeResTest__fromNative(imp_ptr, importer_argument.len, &req_imp_raw) }) {
        return error.OutOfMemory;
    }
    const requested_importer = OwnedBytes{ raw: req_imp_raw };
    const req_imp_s = requested_importer.slice();

    let req_dir_raw = RawBytes{ ptr: null, len: 0 };
    const rip: ([*]const u8!)? = if (req_imp_s.len == 0) null else req_imp_s.ptr;
    unsafe { Bun__CodeResTest__parentDir(rip, req_imp_s.len, &req_dir_raw); }
    const requested_directory = rawSlice(req_dir_raw);

    const host = DiskWithBuiltinModules.create(vm, 0, requested_directory, "");
    let directory = OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
    if (rp := host.realpath(requested_directory)) {
        directory = move rp;
    } else {
        return error.OutOfMemory;
    }
    const dir_s = directory.slice();
    if (!host.isDir(dir_s)) {
        if (msg := OwnedBytes.concat2(importer_argument, " is not in a directory")) {
            const s = msg.slice();
            unsafe { Bun__CodeResTest__globalThrow(global, s.ptr, s.len); }
        }
        return error.NotInDirectory;
    }

    const code = OwnedCodeOptions.fromVm(vm, dir_s);
    const session = OwnedSession.create();

    let base_raw = RawBytes{ ptr: null, len: 0 };
    unsafe { Bun__CodeResTest__basename(rip, req_imp_s.len, &base_raw); }
    const base_s = rawSlice(base_raw);

    let inside_raw = RawBytes{ ptr: null, len: 0 };
    const dp: ([*]const u8!)? = if (dir_s.len == 0) null else dir_s.ptr;
    const bp: ([*]const u8!)? = if (base_s.len == 0) null else base_s.ptr;
    if (!unsafe { Bun__CodeResTest__inside(dp, dir_s.len, bp, base_s.len, &inside_raw) }) {
        return error.OutOfMemory;
    }
    const importer_inside = OwnedBytes{ raw: inside_raw };
    const imp_in_s = importer_inside.slice();

    let out_json = RawBytes{ ptr: null, len: 0 };
    const iip: ([*]const u8!)? = if (imp_in_s.len == 0) null else imp_in_s.ptr;
    const pref_ptr: ([*]const u8!)? = if (prefix_argument.len == 0) null else prefix_argument.ptr;
    const suff_ptr: ([*]const u8!)? = if (suffix_argument.len == 0) null else suffix_argument.ptr;
    if (!unsafe {
        Bun__CodeResTest__resolveComputedToJson(
            session.handle,
            host.handle,
            code.handle,
            iip,
            imp_in_s.len,
            dp,
            dir_s.len,
            pref_ptr,
            prefix_argument.len,
            suff_ptr,
            suffix_argument.len,
            @intFromEnum(kind),
            &out_json,
        )
    }) {
        return error.OutOfMemory;
    }
    return OwnedBytes{ raw: out_json };
}

pub fn describeCodeGraph(
    cx: JsScopeHandle,
    entry_points_argument: []const u8,
    conditions_argument: []const u8,
    threads_arg: i32,
    defines_argument: []const u8,
    features_argument: []const u8,
    working_directory_argument: []const u8,
): (OwnedBytes?)!ResolverTestError {
    if (!unsafe { Bun__CodeResTest__hasCompiler() }) {
        return null;
    }
    const session = OwnedSession.create();
    const threads: usize = if (threads_arg > 0) usize(threads_arg) else 0;
    const global = unsafe { Bun__CodeResTest__scopeGlobal(cx) };
    const vm = unsafe { Bun__CodeResTest__globalVm(global) };

    let wd_source = working_directory_argument;
    if (wd_source.len == 0) {
        let top_raw = RawBytes{ ptr: null, len: 0 };
        unsafe { Bun__CodeResTest__vmTopLevelDir(vm, &top_raw); }
        if (top_raw.len > 0) {
            if (p := top_raw.ptr) wd_source = unsafe { p[0..top_raw.len] };
        }
    }

    let wd_raw = RawBytes{ ptr: null, len: 0 };
    const wdp: ([*]const u8!)? = if (wd_source.len == 0) null else wd_source.ptr;
    if (!unsafe { Bun__CodeResTest__fromNative(wdp, wd_source.len, &wd_raw) }) {
        return error.OutOfMemory;
    }
    const working_directory = OwnedBytes{ raw: wd_raw };
    const wd_s = working_directory.slice();

    const code = OwnedCodeOptions.forGraph(vm, wd_s, conditions_argument);
    const host = DiskWithBuiltinModules.create(vm, threads, wd_s, conditions_argument);

    let out_json = RawBytes{ ptr: null, len: 0 };
    const ep_ptr: ([*]const u8!)? = if (entry_points_argument.len == 0) null else entry_points_argument.ptr;
    const def_ptr: ([*]const u8!)? = if (defines_argument.len == 0) null else defines_argument.ptr;
    const feat_ptr: ([*]const u8!)? = if (features_argument.len == 0) null else features_argument.ptr;
    if (!unsafe {
        Bun__CodeResTest__describeCodeGraphToJson(
            session.handle,
            host.handle,
            code.handle,
            ep_ptr,
            entry_points_argument.len,
            def_ptr,
            defines_argument.len,
            feat_ptr,
            features_argument.len,
            MAX_FOLDED_STRING_BYTES,
            &out_json,
        )
    }) {
        return error.OutOfMemory;
    }
    return OwnedBytes{ raw: out_json };
}
