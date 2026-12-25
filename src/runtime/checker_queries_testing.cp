// Source: bun-v1.5.0 src/runtime/checker_queries_testing.rs | Eco: bun-only

//! Describes AOT checker queries and diagnostics for a given TypeScript entry point.

pub type JsScopePtr = *!?;
pub type JsGlobalObjectPtr = *!?;
pub type BunVmPtr = *!?;
pub type SessionPtr = *!?;
pub type HostPtr = *!?;
pub type LoadedProgramPtr = *!?;
pub type FilesPtr = *!?;
pub type RolesPtr = *!?;
pub type BuiltinTypesPtr = *!?;
pub type NamedValuesPtr = *!?;
pub type CheckedResultPtr = *!?;
pub type LoadFailurePtr = *!?;
pub type BytesBufPtr = *!?;

pub err JsError {
    PendingException,
}

pub enum Denotation: u8 {
    Exact = 0,
    View = 1,
}

pub struct BuiltinClassIndex {
    value: u32 = 0,
}

pub struct BuiltinTypePath {
    class: BuiltinClassIndex,
    type_name: u32,
    has_module: bool,
    names: []const string,
    denotation: Denotation,
}

@c pub struct CBuiltinTypePath {
    class_index: u32,
    type_name: u32,
    names_ptr: [*]const string!,
    names_len: usize,
    denotation: u8,
}

@c pub struct BuildDiagnosticInfo {
    has_file: bool = false,
    file_id: u32 = 0,
    line: u32 = 0,
    code: u32 = 0,
    class_ptr: ([*]const u8!)? = null,
    class_len: usize = 0,
    effect_ptr: ([*]const u8!)? = null,
    effect_len: usize = 0,
    text_ptr: ([*]const u8!)? = null,
    text_len: usize = 0,
}

const NAMES_MAP: [1]string = [ "Map" ];
const NAMES_READONLY_MAP: [1]string = [ "ReadonlyMap" ];
const NAMES_SET: [1]string = [ "Set" ];
const NAMES_READONLY_SET: [1]string = [ "ReadonlySet" ];
const NAMES_PROMISE: [1]string = [ "Promise" ];
const NAMES_PROMISE_LIKE: [1]string = [ "PromiseLike" ];
const NAMES_ERROR: [1]string = [ "Error" ];
const NAMES_REGEXP: [1]string = [ "RegExp" ];
const NAMES_DATE: [1]string = [ "Date" ];
const NAMES_REQUEST: [1]string = [ "Request" ];
const NAMES_INTL_DTF: [2]string = [ "Intl", "DateTimeFormat" ];

fn globalTypePath(
    class_idx: u32,
    type_name: u32,
    names: []const string,
    denotation: Denotation,
): BuiltinTypePath {
    return BuiltinTypePath{
        class: BuiltinClassIndex{ value: class_idx },
        type_name: type_name,
        has_module: false,
        names: names,
        denotation: denotation,
    };
}

pub const TYPE_PATHS: [11]BuiltinTypePath = [
    globalTypePath(0, 0, NAMES_MAP[0..], .Exact),
    globalTypePath(0, 1, NAMES_READONLY_MAP[0..], .View),
    globalTypePath(1, 0, NAMES_SET[0..], .Exact),
    globalTypePath(1, 1, NAMES_READONLY_SET[0..], .View),
    globalTypePath(2, 0, NAMES_PROMISE[0..], .Exact),
    globalTypePath(2, 1, NAMES_PROMISE_LIKE[0..], .View),
    globalTypePath(3, 0, NAMES_ERROR[0..], .Exact),
    globalTypePath(4, 0, NAMES_REGEXP[0..], .Exact),
    globalTypePath(5, 0, NAMES_DATE[0..], .Exact),
    globalTypePath(6, 0, NAMES_REQUEST[0..], .Exact),
    globalTypePath(7, 0, NAMES_INTL_DTF[0..], .Exact),
];

pub @c {
    fn Bun__aot__hasCompiler(): bool;
    fn Bun__JsScope__global(cx: JsScopePtr): JsGlobalObjectPtr;
    fn Bun__JSGlobalObject__bunVm(global: JsGlobalObjectPtr): BunVmPtr;
    fn Bun__JSGlobalObject__throwMessage(global: JsGlobalObjectPtr, ptr: [*]const u8!, len: usize);

    fn Bun__BytesBuf__create(): BytesBufPtr;
    fn Bun__BytesBuf__append(buf: BytesBufPtr, ptr: [*]const u8!, len: usize);
    fn Bun__BytesBuf__appendByte(buf: BytesBufPtr, byte: u8);
    fn Bun__BytesBuf__appendU32(buf: BytesBufPtr, value: u32);
    fn Bun__BytesBuf__ptr(buf: BytesBufPtr): ([*]const u8!)?;
    fn Bun__BytesBuf__len(buf: BytesBufPtr): usize;
    fn Bun__BytesBuf__drop(buf: BytesBufPtr);

    fn Bun__SemaSession__create(): SessionPtr;
    fn Bun__SemaSession__drop(session: SessionPtr);

    fn Bun__CheckerTestHost__create(
        vm: BunVmPtr,
        requested_threads: usize,
        entry_ptr: [*]const u8!,
        entry_len: usize,
        out_root_buf: BytesBufPtr,
    ): HostPtr;
    fn Bun__CheckerTestHost__threads(host: HostPtr): usize;
    fn Bun__CheckerTestHost__drop(host: HostPtr);

    fn Bun__SemaDriver__loadProgram(
        session: SessionPtr,
        host: HostPtr,
        entry_ptr: [*]const u8!,
        entry_len: usize,
        root_ptr: [*]const u8!,
        root_len: usize,
        threads: usize,
        out_failure: *LoadFailurePtr!,
    ): LoadedProgramPtr;
    fn Bun__SemaDriver__loadedFiles(loaded: LoadedProgramPtr): FilesPtr;
    fn Bun__SemaDriver__loadedDiagCount(loaded: LoadedProgramPtr): usize;
    fn Bun__SemaDriver__loadedDiagAt(loaded: LoadedProgramPtr, idx: usize, out_diag: *BuildDiagnosticInfo!): bool;
    fn Bun__SemaDriver__loadedDrop(loaded: LoadedProgramPtr);

    fn Bun__SemaDriver__failureFirstDiag(failure: LoadFailurePtr, out_diag: *BuildDiagnosticInfo!): bool;
    fn Bun__SemaDriver__failureDrop(failure: LoadFailurePtr);

    fn Bun__SemaDriver__decideRoles(
        loaded: LoadedProgramPtr,
        host: HostPtr,
        threads: usize,
    ): RolesPtr;
    fn Bun__SemaDriver__rolesDiagCount(roles: RolesPtr): usize;
    fn Bun__SemaDriver__rolesDiagAt(roles: RolesPtr, idx: usize, out_diag: *BuildDiagnosticInfo!): bool;
    fn Bun__SemaDriver__rolesDrop(roles: RolesPtr);

    fn Bun__SemaDriver__computeBuiltinTypes(
        files: FilesPtr,
        paths: [*]const CBuiltinTypePath!,
        paths_len: usize,
    ): BuiltinTypesPtr;
    fn Bun__SemaDriver__builtinTypesDrop(builtin_types: BuiltinTypesPtr);

    fn Bun__SemaDriver__nameValuesOfUnlinkedFiles(files: FilesPtr): NamedValuesPtr;
    fn Bun__SemaDriver__namedValuesDrop(named_values: NamedValuesPtr);

    fn Bun__SemaDriver__checkAndLowerQueries(
        loaded: LoadedProgramPtr,
        host: HostPtr,
        roles: RolesPtr,
        builtin_types: BuiltinTypesPtr,
        named_values: NamedValuesPtr,
        root_ptr: [*]const u8!,
        root_len: usize,
        out_description: BytesBufPtr,
    ): CheckedResultPtr;
    fn Bun__SemaDriver__checkedDiagCount(checked: CheckedResultPtr): usize;
    fn Bun__SemaDriver__checkedDiagAt(checked: CheckedResultPtr, idx: usize, out_diag: *BuildDiagnosticInfo!): bool;
    fn Bun__SemaDriver__checkedDrop(checked: CheckedResultPtr);

    fn Bun__SemaFiles__moduleName(
        files: FilesPtr,
        file_id: u32,
        out_ptr: *([*]const u8!)?!,
        out_len: *usize!,
    ): bool;
}

/// RAII owning byte buffer backed by the runtime allocator.
pub struct OwnedBytesBuf {
    raw: BytesBufPtr = null,

    static fn create(): OwnedBytesBuf {
        const ptr = unsafe { Bun__BytesBuf__create() };
        return OwnedBytesBuf{ raw: ptr };
    }

    fn handle(): BytesBufPtr {
        return _.raw;
    }

    fn asSlice(): string {
        if (_.raw == null) {
            return "";
        }
        const ptr = unsafe { Bun__BytesBuf__ptr(_.raw) };
        const n = unsafe { Bun__BytesBuf__len(_.raw) };
        if (ptr == null || n == 0) {
            return "";
        }
        return unsafe { ptr.?[0..n] };
    }

    fn appendSlice(*_, data: string) {
        if (_.raw == null || data.len == 0) {
            return;
        }
        unsafe {
            Bun__BytesBuf__append(_.raw, data.ptr, data.len);
        }
    }

    fn appendByte(*_, byte: u8) {
        if (_.raw == null) {
            return;
        }
        unsafe {
            Bun__BytesBuf__appendByte(_.raw, byte);
        }
    }

    fn appendU32(*_, value: u32) {
        if (_.raw == null) {
            return;
        }
        unsafe {
            Bun__BytesBuf__appendU32(_.raw, value);
        }
    }

    fn hasSuffix(suffix: u8): bool {
        const s = _.asSlice();
        if (s.len == 0) {
            return false;
        }
        return s[s.len - 1] == suffix;
    }

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__BytesBuf__drop(_.raw);
            }
            _.raw = null;
        }
    }
}

struct SessionGuard {
    raw: SessionPtr = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__SemaSession__drop(_.raw);
            }
            _.raw = null;
        }
    }
}

struct HostGuard {
    raw: HostPtr = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__CheckerTestHost__drop(_.raw);
            }
            _.raw = null;
        }
    }
}

struct LoadFailureGuard {
    raw: LoadFailurePtr = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__SemaDriver__failureDrop(_.raw);
            }
            _.raw = null;
        }
    }
}

struct LoadedProgramGuard {
    raw: LoadedProgramPtr = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__SemaDriver__loadedDrop(_.raw);
            }
            _.raw = null;
        }
    }
}

struct RolesGuard {
    raw: RolesPtr = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__SemaDriver__rolesDrop(_.raw);
            }
            _.raw = null;
        }
    }
}

struct BuiltinTypesGuard {
    raw: BuiltinTypesPtr = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__SemaDriver__builtinTypesDrop(_.raw);
            }
            _.raw = null;
        }
    }
}

struct NamedValuesGuard {
    raw: NamedValuesPtr = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__SemaDriver__namedValuesDrop(_.raw);
            }
            _.raw = null;
        }
    }
}

struct CheckedResultGuard {
    raw: CheckedResultPtr = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__SemaDriver__checkedDrop(_.raw);
            }
            _.raw = null;
        }
    }
}

fn stripPrefix(name: string, prefix: string): string {
    if (prefix.len == 0 || name.len < prefix.len) {
        return name;
    }
    if (std.mem.eql(u8, name[0..prefix.len], prefix)) {
        return name[prefix.len..];
    }
    return name;
}

fn sliceFromRaw(ptr: ([*]const u8!)?, len: usize): string {
    if (ptr == null || len == 0) {
        return "";
    }
    return unsafe { ptr.?[0..len] };
}

fn writeDiagnostic(
    reported: BuildDiagnosticInfo,
    files: FilesPtr,
    root: string,
    out: *OwnedBytesBuf,
) {
    if (reported.has_file) {
        let name_ptr: ([*]const u8!)? = null;
        let name_len: usize = 0;
        const ok = unsafe { Bun__SemaFiles__moduleName(files, reported.file_id, &name_ptr, &name_len) };
        if (ok) {
            const full_name = sliceFromRaw(name_ptr, name_len);
            out.appendSlice(stripPrefix(full_name, root));
        }
        out.appendByte(':');
        out.appendU32(reported.line);
    } else {
        out.appendSlice("-:0");
    }
    out.appendSlice(" diagnostic TS");
    out.appendU32(reported.code);
    out.appendSlice(" = ");
    out.appendSlice(sliceFromRaw(reported.class_ptr, reported.class_len));
    out.appendByte(' ');
    out.appendSlice(sliceFromRaw(reported.effect_ptr, reported.effect_len));
    out.appendByte('\n');
}

fn throwLoadFailure(global: JsGlobalObjectPtr, failure: LoadFailurePtr): JsError {
    let diag = BuildDiagnosticInfo{};
    const has_first = unsafe { Bun__SemaDriver__failureFirstDiag(failure, &diag) };
    if (has_first && diag.text_ptr != null && diag.text_len > 0) {
        unsafe {
            Bun__JSGlobalObject__throwMessage(global, diag.text_ptr.?, diag.text_len);
        }
    } else {
        const fallback = "cannot resolve the entry point";
        unsafe {
            Bun__JSGlobalObject__throwMessage(global, fallback.ptr, fallback.len);
        }
    }
    return error.PendingException;
}

fn buildCTypePaths(): [11]CBuiltinTypePath {
    let out: [11]CBuiltinTypePath = undefined;
    let i: usize = 0;
    while (i < 11) : (i += 1) {
        const tp = TYPE_PATHS[i];
        out[i] = CBuiltinTypePath{
            class_index: tp.class.value,
            type_name: tp.type_name,
            names_ptr: tp.names.ptr,
            names_len: tp.names.len,
            denotation: @intFromEnum(tp.denotation),
        };
    }
    return out;
}

pub fn describeCheckerQueries(
    cx: JsScopePtr,
    entry_point: string,
    threads_opt: i32?,
): (OwnedBytesBuf?)!JsError {
    if (!unsafe { Bun__aot__hasCompiler() }) {
        return null;
    }

    const global = unsafe { Bun__JsScope__global(cx) };
    const session = SessionGuard{ raw: unsafe { Bun__SemaSession__create() } };

    let requested_threads: usize = 0;
    if (t := threads_opt) {
        if (t > 0) {
            requested_threads = t as usize;
        }
    }

    let root = OwnedBytesBuf.create();
    const vm = unsafe { Bun__JSGlobalObject__bunVm(global) };
    const host = HostGuard{
        raw: unsafe {
            Bun__CheckerTestHost__create(
                vm,
                requested_threads,
                entry_point.ptr,
                entry_point.len,
                root.handle(),
            )
        },
    };

    const host_threads = unsafe { Bun__CheckerTestHost__threads(host.raw) };
    const threads: usize = if (host_threads > 0) host_threads else 1;
    if (!root.hasSuffix('/')) {
        root.appendByte('/');
    }
    const root_slice = root.asSlice();

    let failure_ptr: LoadFailurePtr = null;
    const loaded_raw = unsafe {
        Bun__SemaDriver__loadProgram(
            session.raw,
            host.raw,
            entry_point.ptr,
            entry_point.len,
            root_slice.ptr,
            root_slice.len,
            threads,
            &failure_ptr,
        )
    };
    if (loaded_raw == null) {
        const failure = LoadFailureGuard{ raw: failure_ptr };
        return throwLoadFailure(global, failure.raw);
    }
    const loaded = LoadedProgramGuard{ raw: loaded_raw };
    const files = unsafe { Bun__SemaDriver__loadedFiles(loaded.raw) };

    const roles = RolesGuard{
        raw: unsafe { Bun__SemaDriver__decideRoles(loaded.raw, host.raw, threads) },
    };

    const c_paths = buildCTypePaths();
    const builtin_types = BuiltinTypesGuard{
        raw: unsafe { Bun__SemaDriver__computeBuiltinTypes(files, &c_paths[0], c_paths.len) },
    };

    const named_values = NamedValuesGuard{
        raw: unsafe { Bun__SemaDriver__nameValuesOfUnlinkedFiles(files) },
    };

    let description = OwnedBytesBuf.create();
    const checked = CheckedResultGuard{
        raw: unsafe {
            Bun__SemaDriver__checkAndLowerQueries(
                loaded.raw,
                host.raw,
                roles.raw,
                builtin_types.raw,
                named_values.raw,
                root_slice.ptr,
                root_slice.len,
                description.handle(),
            )
        },
    };

    const loaded_diag_count = unsafe { Bun__SemaDriver__loadedDiagCount(loaded.raw) };
    let i: usize = 0;
    while (i < loaded_diag_count) : (i += 1) {
        let diag = BuildDiagnosticInfo{};
        if (unsafe { Bun__SemaDriver__loadedDiagAt(loaded.raw, i, &diag) }) {
            writeDiagnostic(diag, files, root_slice, *description);
        }
    }

    const roles_diag_count = unsafe { Bun__SemaDriver__rolesDiagCount(roles.raw) };
    i = 0;
    while (i < roles_diag_count) : (i += 1) {
        let diag = BuildDiagnosticInfo{};
        if (unsafe { Bun__SemaDriver__rolesDiagAt(roles.raw, i, &diag) }) {
            writeDiagnostic(diag, files, root_slice, *description);
        }
    }

    const checked_diag_count = unsafe { Bun__SemaDriver__checkedDiagCount(checked.raw) };
    i = 0;
    while (i < checked_diag_count) : (i += 1) {
        let diag = BuildDiagnosticInfo{};
        if (unsafe { Bun__SemaDriver__checkedDiagAt(checked.raw, i, &diag) }) {
            writeDiagnostic(diag, files, root_slice, *description);
        }
    }

    return move description;
}
