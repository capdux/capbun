// Source: bun-v1.5.0 src/sema/program/code_graph.rs | Eco: standalone
//! Module compilation roles, resolved code-graph answers, reachability traversal, and CodeView queries.

pub type Atom = u32;
pub type FileId = u32;

pub enum ScriptKind: u8 { Js, Jsx, Ts, Tsx }
pub union(enum) FileKind { Declaration: void, Json: void, Code: ScriptKind }

pub enum FileRole: u8 {
    Checked,
    Inferred,
    TypesOnly,

    static fn ofTree(kind: FileKind): FileRole {
        return switch (kind) {
            .Declaration => .TypesOnly,
            .Json => .Inferred,
            .Code sk => switch (sk) {
                .Js, .Jsx => .Inferred,
                .Ts, .Tsx => .Checked,
            },
        };
    }
}

pub struct HostModuleId { id: u32 = 0 }
pub struct HostLoader { id: u8 = 0 }
pub enum ExternalKind: u8 { Explicit, Dynamic, Implicit }
pub enum CodeFailure: u8 { NotFound, Ignored, External, Unsupported }
pub enum ComputedUnknown: u8 { Dynamic, Unresolved, TooMany }
pub enum DeclaredModuleType: u8 { None, CommonJs, Esm }
pub enum ModuleFormat: u8 { Unknown, CommonJs, Esm }
pub enum JsxMode: u8 { Preserve, Classic, Automatic }
pub enum Naming: u8 { Sure, Guess, GuessThatMayBeLeftOut }

pub union(enum) DeclaredSideEffects {
    Unspecified: void,
    None: void,
    All: void,
    Patterns: []const []const u8,
}

pub struct EnclosingPackage { name: []const u8 = "", dir: []const u8 = "" }
pub struct TranspileSettings { minify_syntax: bool = false, keep_names: bool = false }
pub struct JsxSettings { development: bool = false, automatic: bool = false }
pub union(enum) ComputedTarget { File: FileId, HostModule: HostModuleId }
pub struct ComputedSpelling { atom: Atom, target: ComputedTarget }
pub struct ComputedModulesData { files: []const FileId, host_modules: []const HostModuleId, spellings: []const ComputedSpelling }
pub struct ComputedAllData { cause: ComputedUnknown, host_modules: []const HostModuleId }
pub union(enum) ComputedTargets { Modules: ComputedModulesData, All: ComputedAllData }
pub struct ExternalAnswer { specifier: Atom, kind: ExternalKind }

pub union(enum) CodeAnswer {
    File: FileId,
    HostModule: HostModuleId,
    External: ExternalAnswer,
    Erased: void,
    Computed: *const ComputedTargets!,
    NotFound: CodeFailure,
}

pub struct ModuleFormats {
    none_fmt: ModuleFormat = .Unknown,
    cjs_fmt: ModuleFormat = .CommonJs,
    esm_fmt: ModuleFormat = .Esm,

    fn get(declared: DeclaredModuleType): ModuleFormat {
        return switch (declared) {
            .None => _.none_fmt,
            .CommonJs => _.cjs_fmt,
            .Esm => _.esm_fmt,
        };
    }
}

pub struct FileAnalysis {
    module_format: ModuleFormat = .Unknown,
    module_formats: ModuleFormats = ModuleFormats{},
}

pub struct CompiledModule {
    analysis: FileAnalysis = FileAnalysis{},
    code_answers: []const CodeAnswer = [],
    implied_answers: []const CodeAnswer = [],
    settings: *const TranspileSettings!? = null,
    jsx: *const JsxSettings!? = null,
    jsx_mode: JsxMode = .Preserve,
    declared_module_type: DeclaredModuleType = .None,
    type_where_imported: DeclaredModuleType = .None,
    runs_inside_require: bool = false,
    is_package_type_module: bool = false,
    package: EnclosingPackage? = null,
    side_effects: DeclaredSideEffects = .Unspecified,
    host_module: HostModuleId? = null,
    loader: HostLoader = HostLoader{},
    is_aot_source: bool = false,
    is_in_node_modules: bool = false,
}

pub struct CodeAnswerPair { code_answers: []const CodeAnswer, implied_answers: []const CodeAnswer }

pub struct CodeViewVTable {
    atoms: *const fn (*!?) *!?,
    hir: *const fn (*!?, FileId) *!?,
    bound: *const fn (*!?, FileId) *!?,
    analysis: *const fn (*!?, FileId) *const FileAnalysis!,
    answers: *const fn (*!?, FileId) CodeAnswerPair?,
    file_name: *const fn (*!?, FileId) []const u8,
    entry_points: *const fn (*!?) []const FileId,
    compiled_files: *const fn (*!?) []const FileId,
    is_only_asked_whether_more_is_named: *const fn (*!?) bool,
    files_that_guesses_alone_bring: *const fn (*!?) []const FileId,
    host_payload: *const fn (*!?, FileId) *!?,
}

pub struct CodeView {
    ctx: *!?,
    vtable: *const CodeViewVTable!,

    fn answers(file: FileId): CodeAnswerPair? { return unsafe { _.vtable.answers(_.ctx, file) }; }
    fn fileName(file: FileId): []const u8 { return unsafe { _.vtable.file_name(_.ctx, file) }; }
    fn entryPoints(): []const FileId { return unsafe { _.vtable.entry_points(_.ctx) }; }
    fn compiledFiles(): []const FileId { return unsafe { _.vtable.compiled_files(_.ctx) }; }
    fn isOnlyAskedWhetherMoreIsNamed(): bool { return unsafe { _.vtable.is_only_asked_whether_more_is_named(_.ctx) }; }
    fn filesThatGuessesAloneBring(): []const FileId { return unsafe { _.vtable.files_that_guesses_alone_bring(_.ctx) }; }
    fn hostPayload(file: FileId): *!? { return unsafe { _.vtable.host_payload(_.ctx, file) }; }
}

pub struct NamingLoad {
    file: FileId,
    written_in: FileId,
    requires: bool,
    naming: Naming,

    fn mayBeLeftOut(): bool { return _.naming == .GuessThatMayBeLeftOut; }
}

pub struct NamedByEntry { path: []const u8, load: NamingLoad? }

pub struct EntryPointsFound {
    paths: []const []const u8 = [],
    dropped: []const []const u8 = [],
    named_by: []const NamedByEntry = [],
    is_more_named: bool = false,
}

pub type FindsEntryPointsFn = *const fn (*!?, CodeView) EntryPointsFound;

pub struct CodeGraph {
    is_compile_build: bool = false,
    entry_points: []const FileId = [],
    compiled_files: []const FileId = [],
    is_compiled: []const bool = [],
    host_modules: []const HostModuleId = [],
    host_payloads: []const (*!?) = [],

    static fn empty(): CodeGraph { return CodeGraph{}; }
}

pub struct ModuleNode {
    file_name: []const u8 = "",
    role: FileRole = .Inferred,
    compiled: *const CompiledModule!? = null,
    edges: []const FileId = [],
    code_edges: []const FileId = [],
}

pub struct ReachedBitmap {
    ptr: ([*]bool)? = null,
    len: usize = 0,

    fn get(idx: usize): bool {
        if (idx >= _.len) return false;
        if (p := _.ptr) return unsafe { p[idx] };
        return false;
    }

    fn set(*_, idx: usize, val: bool) {
        if (idx >= _.len) return;
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[idx] = val; }
        }
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.page_allocator.free(p[0.._.len]); }
            _.ptr = null;
            _.len = 0;
        }
    }
}

pub struct Files {
    modules: []const ModuleNode = [],
    code_graph: CodeGraph = CodeGraph.empty(),

    fn module(file: FileId): *const ModuleNode! {
        return unsafe { &_.modules[usize(file)] };
    }

    fn reachedFrom(roots: []const FileId): ReachedBitmap {
        const count = _.modules.len;
        if (count == 0) return ReachedBitmap{};
        let reached_buf = unsafe { std.heap.page_allocator.alloc(bool, count) catch return ReachedBitmap{} };
        for (i in 0..count) {
            reached_buf[i] = false;
        }
        let stack = unsafe { std.heap.page_allocator.alloc(FileId, count) catch {
            std.heap.page_allocator.free(reached_buf);
            return ReachedBitmap{};
        } };
        defer unsafe { std.heap.page_allocator.free(stack); }
        let top: usize = 0;
        for (root of roots) {
            const idx = usize(root);
            if (idx < count && !reached_buf[idx]) {
                reached_buf[idx] = true;
                stack[top] = root;
                top += 1;
            }
        }
        while (top > 0) {
            top -= 1;
            const file = stack[top];
            const mod_node = _.modules[usize(file)];
            for (target of mod_node.edges) {
                const tidx = usize(target);
                if (tidx < count && !reached_buf[tidx]) {
                    reached_buf[tidx] = true;
                    stack[top] = target;
                    top += 1;
                }
            }
            for (target of mod_node.code_edges) {
                const tidx = usize(target);
                if (tidx < count && !reached_buf[tidx]) {
                    reached_buf[tidx] = true;
                    stack[top] = target;
                    top += 1;
                }
            }
        }
        return ReachedBitmap{ ptr: reached_buf.ptr, len: count };
    }

    fn isCompileBuild(): bool { return _.code_graph.is_compile_build; }
    fn role(file: FileId): FileRole { return _.modules[usize(file)].role; }
    fn compiled(file: FileId): *const CompiledModule!? { return _.modules[usize(file)].compiled; }
    fn analysis(file: FileId): *const FileAnalysis! {
        const c = _.compiled(file).?;
        return unsafe { &c.analysis };
    }

    fn codeAnswers(file: FileId): []const CodeAnswer {
        if (c := _.compiled(file)) return unsafe { c.code_answers };
        return [];
    }

    fn answers(file: FileId): CodeAnswerPair? {
        if (c := _.compiled(file)) {
            return CodeAnswerPair{
                code_answers: unsafe { c.code_answers },
                implied_answers: unsafe { c.implied_answers },
            };
        }
        return null;
    }

    fn fileName(file: FileId): []const u8 { return _.modules[usize(file)].file_name; }

    fn isImportedAsEsModule(file: FileId): bool {
        if (c := _.compiled(file)) {
            return unsafe {
                c.analysis.module_format == .CommonJs
                    && c.host_module == null
                    && !c.runs_inside_require
                    && c.analysis.module_formats.get(c.type_where_imported) == .Esm
            };
        }
        return false;
    }

    fn isPackageTypeModule(file: FileId): bool {
        if (c := _.compiled(file)) return unsafe { c.is_package_type_module };
        return false;
    }

    fn declaredSideEffects(file: FileId): DeclaredSideEffects {
        if (c := _.compiled(file)) return unsafe { c.side_effects };
        return .Unspecified;
    }

    fn entryPoints(): []const FileId { return _.code_graph.entry_points; }
    fn compiledFiles(): []const FileId { return _.code_graph.compiled_files; }

    fn isCompiled(file: FileId): bool {
        const idx = usize(file);
        if (idx >= _.code_graph.is_compiled.len) return false;
        return _.code_graph.is_compiled[idx];
    }

    fn hostModules(): []const HostModuleId { return _.code_graph.host_modules; }

    fn hostPayload(file: FileId): *!? {
        const idx = usize(file);
        if (idx >= _.code_graph.host_payloads.len) return null;
        return _.code_graph.host_payloads[idx];
    }
}
