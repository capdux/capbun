// Source: bun-v1.5.0 src/aot/modules/imports/tests.rs | Eco: decouple

const ELEMENT: []const u8 = "export const element = <div />;";
const UNCOMPILED_MODULE: []const u8 = "https://example.com/z.js";
const TWO_FUNCTIONS: []const u8 = "export function x() {} export function y() {}";

const FILLED_BY_AN_EXPORT_HELPER: []const u8 =
    "var __defProp = Object.defineProperty;\n" ++
    "var __export = (target, all) => {\n" ++
    "  for (var name in all)\n" ++
    "    __defProp(target, name, { get: all[name], enumerable: true });\n" ++
    "};\n" ++
    "var unread = () => lib_exports.early;\n" ++
    "var lib_exports = {};\n" ++
    "__export(lib_exports, { add: () => add, early: () => add, odd: () => add + 1, twice: () => add, twice: () => other });\n" ++
    "function add(a) { return a; }\n" ++
    "var other = 2;\n" ++
    "console.log(unread, lib_exports.add(1), lib_exports.odd, lib_exports.twice, lib_exports.none);\n";

const FILLED_BY_THE_EXPORT_HELPER_OF_BUN: []const u8 =
    "var __defProp = Object.defineProperty;\n" ++
    "var __returnValue = (v) => v;\n" ++
    "function __exportSetter(name, newValue) {\n" ++
    "  this[name] = __returnValue.bind(null, newValue);\n" ++
    "}\n" ++
    "var __export = (target, all) => {\n" ++
    "  for (var name in all)\n" ++
    "    __defProp(target, name, {\n" ++
    "      get: all[name],\n" ++
    "      enumerable: true,\n" ++
    "      configurable: true,\n" ++
    "      set: __exportSetter.bind(all, name)\n" ++
    "    });\n" ++
    "};\n" ++
    "var lib_exports = {};\n" ++
    "__export(lib_exports, { add: () => add });\n" ++
    "function add(a) { return a; }\n" ++
    "console.log(lib_exports.add);\n";

const TYPESCRIPT_IMPORT_HELPERS: []const u8 =
    "var __createBinding = (this && this.__createBinding) || (Object.create ? (function(o, m, k, k2) {\n" ++
    "    if (k2 === undefined) k2 = k;\n" ++
    "    var desc = Object.getOwnPropertyDescriptor(m, k);\n" ++
    "    if (!desc || (\"get\" in desc ? !m.__esModule : desc.writable || desc.configurable)) {\n" ++
    "      desc = { enumerable: true, get: function() { return m[k]; } };\n" ++
    "    }\n" ++
    "    Object.defineProperty(o, k2, desc);\n" ++
    "}) : (function(o, m, k, k2) {\n" ++
    "    if (k2 === undefined) k2 = k;\n" ++
    "    o[k2] = m[k];\n" ++
    "}));\n" ++
    "var __setModuleDefault = (this && this.__setModuleDefault) || (Object.create ? (function(o, v) {\n" ++
    "    Object.defineProperty(o, \"default\", { enumerable: true, value: v });\n" ++
    "}) : function(o, v) {\n" ++
    "    o[\"default\"] = v;\n" ++
    "});\n" ++
    "var __importStar = (this && this.__importStar) || function (mod) {\n" ++
    "    if (mod && mod.__esModule) return mod;\n" ++
    "    var result = {};\n" ++
    "    if (mod != null) for (var k in mod) if (k !== \"default\" && Object.prototype.hasOwnProperty.call(mod, k)) __createBinding(result, mod, k);\n" ++
    "    __setModuleDefault(result, mod);\n" ++
    "    return result;\n" ++
    "};\n";

pub const RuntimeModule = enum(u8) {
    node_buffer,
    bun_mod,
    node_fs,
    node_path,
    node_constants,
    bun_sqlite,
    abort_controller,
    utf8_validate,
};

pub struct ModuleFlags {
    static const LISTS_ALL_EXPORTS: u32 = 1 << 0;
    static const HAS_OPEN_NAMESPACE: u32 = 1 << 1;
    static const HAS_SOURCE: u32 = 1 << 2;
}

fn moduleFlags(rm: RuntimeModule): u32 {
    return switch (rm) {
        .node_buffer => ModuleFlags.LISTS_ALL_EXPORTS,
        .bun_mod => ModuleFlags.HAS_OPEN_NAMESPACE,
        .node_fs => ModuleFlags.HAS_SOURCE,
        .node_path => ModuleFlags.HAS_SOURCE,
        .node_constants => 0,
        .bun_sqlite => 0,
        .abort_controller => 0,
        .utf8_validate => 0,
    };
}

pub const BuiltinId = enum(u32) {
    none = 0,
    node_buffer_ns = 10,
    node_buffer_buffer = 11,
    bun_ns = 20,
    node_fs_ns = 30,
    node_fs_read_file_sync = 31,
    node_path_ns = 40,
    node_path_join = 41,
    node_constants_ns = 50,
    node_constants_o_rdonly = 51,
    bun_sqlite_ns = 60,
    bun_sqlite_default = 61,
    abort_controller_ns = 70,
    utf8_validate_ns = 80,
};

fn namespaceOf(rm: RuntimeModule): BuiltinId {
    return switch (rm) {
        .node_buffer => .node_buffer_ns,
        .bun_mod => .bun_ns,
        .node_fs => .node_fs_ns,
        .node_path => .node_path_ns,
        .node_constants => .node_constants_ns,
        .bun_sqlite => .bun_sqlite_ns,
        .abort_controller => .abort_controller_ns,
        .utf8_validate => .utf8_validate_ns,
    };
}

fn listedExportOf(rm: RuntimeModule, name: []const u8): BuiltinId? {
    if (rm == .node_buffer && std.mem.eql(u8, name, "Buffer")) return .node_buffer_buffer;
    if (rm == .node_fs && std.mem.eql(u8, name, "readFileSync")) return .node_fs_read_file_sync;
    if (rm == .node_path && std.mem.eql(u8, name, "join")) return .node_path_join;
    if (rm == .node_constants && std.mem.eql(u8, name, "O_RDONLY")) return .node_constants_o_rdonly;
    if (rm == .bun_sqlite && std.mem.eql(u8, name, "default")) return .bun_sqlite_default;
    return null;
}

pub const ImportPhase = enum(u8) {
    evaluation,
    defer_phase,
};

pub const JsxImport = enum(u8) {
    jsx_dev,
    fragment,
};

pub const Shape = enum(u8) {
    namespace_shape,
    value_shape,
};

pub const FailureEffect = enum(u8) {
    stops_build,
    runtime_fault,
};

pub const ModuleRefTag = enum(u8) {
    file_ref,
    runtime_ref,
    external_ref,
};

pub struct ModuleRef {
    tag: ModuleRefTag,
    file_id: u32,
    runtime_mod: RuntimeModule,
    importer_id: u32,
    specifier: []const u8,

    static fn fileRef(id: u32): ModuleRef {
        return ModuleRef{ tag: .file_ref, file_id: id, runtime_mod: .bun_mod, importer_id: 0, specifier: "" };
    }

    static fn runtimeRef(rm: RuntimeModule): ModuleRef {
        return ModuleRef{ tag: .runtime_ref, file_id: 0, runtime_mod: rm, importer_id: 0, specifier: "" };
    }

    static fn externalRef(importer: u32, spec: []const u8): ModuleRef {
        return ModuleRef{ tag: .external_ref, file_id: 0, runtime_mod: .bun_mod, importer_id: importer, specifier: spec };
    }

    fn eql(other: ModuleRef): bool {
        if (_.tag != other.tag) return false;
        return switch (_.tag) {
            .file_ref => _.file_id == other.file_id,
            .runtime_ref => _.runtime_mod == other.runtime_mod,
            .external_ref => _.importer_id == other.importer_id && std.mem.eql(u8, _.specifier, other.specifier),
        };
    }
}

pub struct Sym {
    file_id: u32,
    sym_name: []const u8,

    fn eql(other: Sym): bool {
        return _.file_id == other.file_id && std.mem.eql(u8, _.sym_name, other.sym_name);
    }
}

pub const ImportBindingTag = enum(u8) {
    variable,
    namespace,
    exports_obj,
    synthetic,
    captured_builtin,
    builtin_val,
    builtin_member,
    namespace_read,
    unused,
    local_bind,
    unbound,
};

pub struct ImportBinding {
    tag: ImportBindingTag,
    sym: Sym,
    module_ref: ModuleRef,
    phase: ImportPhase,
    synthetic_id: u32,
    builtin_id: BuiltinId,
    name: []const u8,

    static fn variableOf(s: Sym): ImportBinding { return ImportBinding{ tag: .variable, sym: s, module_ref: ModuleRef.fileRef(0), phase: .evaluation, synthetic_id: 0, builtin_id: .none, name: "" }; }
    static fn namespaceOfRef(m: ModuleRef, phase: ImportPhase): ImportBinding { return ImportBinding{ tag: .namespace, sym: Sym{ file_id: 0, sym_name: "" }, module_ref: m, phase: phase, synthetic_id: 0, builtin_id: .none, name: "" }; }
    static fn exportsOf(m: ModuleRef): ImportBinding { return ImportBinding{ tag: .exports_obj, sym: Sym{ file_id: 0, sym_name: "" }, module_ref: m, phase: .evaluation, synthetic_id: 0, builtin_id: .none, name: "" }; }
    static fn syntheticOf(id: u32): ImportBinding { return ImportBinding{ tag: .synthetic, sym: Sym{ file_id: 0, sym_name: "" }, module_ref: ModuleRef.fileRef(0), phase: .evaluation, synthetic_id: id, builtin_id: .none, name: "" }; }
    static fn capturedOf(member: BuiltinId, exp_id: u32): ImportBinding { return ImportBinding{ tag: .captured_builtin, sym: Sym{ file_id: 0, sym_name: "" }, module_ref: ModuleRef.fileRef(0), phase: .evaluation, synthetic_id: exp_id, builtin_id: member, name: "" }; }
    static fn builtinOf(id: BuiltinId): ImportBinding { return ImportBinding{ tag: .builtin_val, sym: Sym{ file_id: 0, sym_name: "" }, module_ref: ModuleRef.fileRef(0), phase: .evaluation, synthetic_id: 0, builtin_id: id, name: "" }; }
    static fn builtinMemberOf(holder: BuiltinId, name: []const u8): ImportBinding { return ImportBinding{ tag: .builtin_member, sym: Sym{ file_id: 0, sym_name: "" }, module_ref: ModuleRef.fileRef(0), phase: .evaluation, synthetic_id: 0, builtin_id: holder, name: name }; }
    static fn namespaceReadOf(m: ModuleRef, name: []const u8): ImportBinding { return ImportBinding{ tag: .namespace_read, sym: Sym{ file_id: 0, sym_name: "" }, module_ref: m, phase: .evaluation, synthetic_id: 0, builtin_id: .none, name: name }; }
    static fn simple(tag: ImportBindingTag): ImportBinding { return ImportBinding{ tag: tag, sym: Sym{ file_id: 0, sym_name: "" }, module_ref: ModuleRef.fileRef(0), phase: .evaluation, synthetic_id: 0, builtin_id: .none, name: "" }; }

    fn eql(other: ImportBinding): bool {
        if (_.tag != other.tag) return false;
        return switch (_.tag) {
            .variable => _.sym.eql(other.sym),
            .namespace => _.module_ref.eql(other.module_ref) && _.phase == other.phase,
            .exports_obj => _.module_ref.eql(other.module_ref),
            .synthetic => _.synthetic_id == other.synthetic_id,
            .captured_builtin => _.builtin_id == other.builtin_id && _.synthetic_id == other.synthetic_id,
            .builtin_val => _.builtin_id == other.builtin_id,
            .builtin_member => _.builtin_id == other.builtin_id && std.mem.eql(u8, _.name, other.name),
            .namespace_read => _.module_ref.eql(other.module_ref) && std.mem.eql(u8, _.name, other.name),
            .unused, .local_bind, .unbound => true,
        };
    }
}

pub struct SyntheticExport {
    module_ref: ModuleRef,
    name: []const u8,
    is_known_member: bool,
    is_replaceable: bool,

    fn eql(other: SyntheticExport): bool {
        return _.module_ref.eql(other.module_ref) &&
            std.mem.eql(u8, _.name, other.name) &&
            _.is_known_member == other.is_known_member &&
            _.is_replaceable == other.is_replaceable;
    }
}

pub struct AskingExport {
    export_name: []const u8,
    specifier: []const u8,
    drops_if_absent: bool,

    fn eql(other: AskingExport): bool {
        return std.mem.eql(u8, _.export_name, other.export_name) &&
            std.mem.eql(u8, _.specifier, other.specifier) &&
            _.drops_if_absent == other.drops_if_absent;
    }
}

pub struct RequiredName {
    module_ref: ModuleRef,
    name: []const u8,
    asked_by: AskingExport?,

    static fn create(m: ModuleRef, name: []const u8): RequiredName {
        return RequiredName{ module_ref: m, name: name, asked_by: null };
    }

    fn withAsking(export_name: []const u8, specifier: []const u8): RequiredName {
        return RequiredName{
            module_ref: _.module_ref,
            name: _.name,
            asked_by: AskingExport{
                export_name: export_name,
                specifier: specifier,
                drops_if_absent: false,
            },
        };
    }

    fn eql(other: RequiredName): bool {
        if (!_.module_ref.eql(other.module_ref)) return false;
        if (!std.mem.eql(u8, _.name, other.name)) return false;
        if (a := _.asked_by) {
            if (b := other.asked_by) return a.eql(b);
            return false;
        }
        return other.asked_by == null;
    }
}

pub const SiteKind = enum(u8) {
    import_stmt,
    jsx_runtime,
    require_call,
};

pub const SiteAnswerTag = enum(u8) {
    module_ans,
    erased_ans,
};

pub struct SiteAnswer {
    tag: SiteAnswerTag,
    module_ref: ModuleRef,
}

pub const FailureKindTag = enum(u8) { export_not_found, unresolved, export_ambiguous };
pub struct ModuleFailure {
    importer: u32,
    kind: FailureKindTag,
    exporter: ModuleRef,
    name: []const u8,
    specifier: []const u8,
    site_kind: SiteKind,
    site_index: u32,
    start: u32,
    end: u32,
    fn effect(): FailureEffect { return .stops_build; }
}
pub const ExportBindingTag = enum(u8) { variable, synthetic, namespace, indirect };
pub struct ExportBinding {
    tag: ExportBindingTag,
    sym: Sym,
    synthetic_id: u32,
    module_ref: ModuleRef,
    phase: ImportPhase,
    name: []const u8,
    fn eql(other: ExportBinding): bool {
        if (_.tag != other.tag) return false;
        return switch (_.tag) {
            .variable => _.sym.eql(other.sym),
            .synthetic => _.synthetic_id == other.synthetic_id,
            .namespace => _.module_ref.eql(other.module_ref) && _.phase == other.phase,
            .indirect => _.module_ref.eql(other.module_ref) && std.mem.eql(u8, _.name, other.name),
        };
    }
}
pub const ExportLookupTag = enum(u8) { found, unknown, missing };
pub struct ExportLookup {
    tag: ExportLookupTag,
    binding: ExportBinding,
    fn eql(other: ExportLookup): bool { return _.tag == other.tag && (_.tag != .found || _.binding.eql(other.binding)); }
}
pub const MemberTag = enum(u8) { variable_mem, binding_mem, on_object };
pub struct Member {
    tag: MemberTag,
    synthetic_id: u32,
    sym: Sym,
    fn eql(other: Member): bool {
        if (_.tag != other.tag) return false;
        return switch (_.tag) {
            .variable_mem => _.synthetic_id == other.synthetic_id,
            .binding_mem => _.sym.eql(other.sym),
            .on_object => true,
        };
    }
}
pub struct View { module_ref: ModuleRef, fn eql(other: View): bool { return _.module_ref.eql(other.module_ref); } }
pub struct HolderRecord { file_id: u32, name: []const u8, view: View?, is_needed_as_value: bool, call_id: u32 }
pub struct BindingEntry { file_id: u32, local_name: []const u8, binding: ImportBinding }
pub struct MemberBindingEntry { file_id: u32, name: []const u8, binding: ImportBinding }
pub struct MemberEntry { file_id: u32, name: []const u8, member: Member }
pub struct ExportEntry { file_id: u32, name: []const u8, binding: ExportBinding }
pub struct RequiredEntry { file_id: u32, req: RequiredName }
pub struct RequestEntry { file_id: u32, target: ModuleRef }
pub struct SiteEntry { file_id: u32, stmt_idx: u32, answer: SiteAnswer }

pub struct JsxEntry { file_id: u32, kind: JsxImport, binding: ImportBinding }
pub struct ReplaceableVar { file_id: u32, name: []const u8 }
pub struct FileEntry { name: []const u8, source: []const u8 }

pub struct BoundProgram {
    files_list: std.array_list.Managed(FileEntry),
    bindings: std.array_list.Managed(BindingEntry),
    member_bindings_list: std.array_list.Managed(MemberBindingEntry),
    members_list: std.array_list.Managed(MemberEntry),
    exports_list: std.array_list.Managed(ExportEntry),
    unknown_exports: std.array_list.Managed(ReplaceableVar),
    synthetic_exports_list: std.array_list.Managed(SyntheticExport),
    required_list: std.array_list.Managed(RequiredEntry),
    requests_list: std.array_list.Managed(RequestEntry),
    errors_list: std.array_list.Managed(ModuleFailure),
    sites_list: std.array_list.Managed(SiteEntry),
    jsx_list: std.array_list.Managed(JsxEntry),
    holders_list: std.array_list.Managed(HolderRecord),
    replaceable_vars: std.array_list.Managed(ReplaceableVar),
    value_shaped_files: std.array_list.Managed(u32),
    read_as_value_calls: std.array_list.Managed(u32),

    static fn init(): BoundProgram {
        return BoundProgram{
            files_list: std.array_list.Managed(FileEntry).init(std.testing.allocator),
            bindings: std.array_list.Managed(BindingEntry).init(std.testing.allocator),
            member_bindings_list: std.array_list.Managed(MemberBindingEntry).init(std.testing.allocator),
            members_list: std.array_list.Managed(MemberEntry).init(std.testing.allocator),
            exports_list: std.array_list.Managed(ExportEntry).init(std.testing.allocator),
            unknown_exports: std.array_list.Managed(ReplaceableVar).init(std.testing.allocator),
            synthetic_exports_list: std.array_list.Managed(SyntheticExport).init(std.testing.allocator),
            required_list: std.array_list.Managed(RequiredEntry).init(std.testing.allocator),
            requests_list: std.array_list.Managed(RequestEntry).init(std.testing.allocator),
            errors_list: std.array_list.Managed(ModuleFailure).init(std.testing.allocator),
            sites_list: std.array_list.Managed(SiteEntry).init(std.testing.allocator),
            jsx_list: std.array_list.Managed(JsxEntry).init(std.testing.allocator),
            holders_list: std.array_list.Managed(HolderRecord).init(std.testing.allocator),
            replaceable_vars: std.array_list.Managed(ReplaceableVar).init(std.testing.allocator),
            value_shaped_files: std.array_list.Managed(u32).init(std.testing.allocator),
            read_as_value_calls: std.array_list.Managed(u32).init(std.testing.allocator),
        };
    }

    ~init() {
        _.files_list.deinit();
        _.bindings.deinit();
        _.member_bindings_list.deinit();
        _.members_list.deinit();
        _.exports_list.deinit();
        _.unknown_exports.deinit();
        _.synthetic_exports_list.deinit();
        _.required_list.deinit();
        _.requests_list.deinit();
        _.errors_list.deinit();
        _.sites_list.deinit();
        _.jsx_list.deinit();
        _.holders_list.deinit();
        _.replaceable_vars.deinit();
        _.value_shaped_files.deinit();
        _.read_as_value_calls.deinit();
    }

    fn addFile(*_, name: []const u8, source: []const u8): u32! {
        const id: u32 = @intCast(_.files_list.items.len);
        _.files_list.append(FileEntry{ name: name, source: source })?;
        return id;
    }

    fn fileId(name: []const u8): u32 {
        let i: usize = 0;
        while (i < _.files_list.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.files_list.items[i].name, name)) return @intCast(i);
        }
        return 0;
    }

    fn moduleOf(name: []const u8): ModuleRef { return ModuleRef.fileRef(_.fileId(name)); }
    fn externalOf(importer: []const u8, specifier: []const u8): ModuleRef { return ModuleRef.externalRef(_.fileId(importer), specifier); }
    fn exportedSymbol(file: []const u8, name: []const u8): Sym { return Sym{ file_id: _.fileId(file), sym_name: name }; }
    fn exportedVariable(file: []const u8, name: []const u8): ImportBinding { return ImportBinding.variableOf(_.exportedSymbol(file, name)); }
    fn namespaceBind(name: []const u8, phase: ImportPhase): ImportBinding { return ImportBinding.namespaceOfRef(_.moduleOf(name), phase); }

    fn addSynthetic(*_, m: ModuleRef, name: []const u8, known: bool, replaceable: bool): u32! {
        let i: usize = 0;
        while (i < _.synthetic_exports_list.items.len) : (i += 1) {
            const cur = _.synthetic_exports_list.items[i];
            if (cur.module_ref.eql(m) && std.mem.eql(u8, cur.name, name)) {
                return @intCast(i);
            }
        }
        const id: u32 = @intCast(_.synthetic_exports_list.items.len);
        _.synthetic_exports_list.append(SyntheticExport{
            module_ref: m,
            name: name,
            is_known_member: known,
            is_replaceable: replaceable,
        })?;
        return id;
    }

    fn binding(file: []const u8, local_name: []const u8): ImportBinding {
        const fid = _.fileId(file);
        for (entry of _.bindings.items) {
            if (entry.file_id == fid && std.mem.eql(u8, entry.local_name, local_name)) {
                return entry.binding;
            }
        }
        return ImportBinding.simple(.unbound);
    }

    fn syntheticId(file: []const u8, local_name: []const u8): u32 { return _.binding(file, local_name).synthetic_id; }
    fn syntheticExport(file: []const u8, local_name: []const u8): SyntheticExport { return _.synthetic_exports_list.items[_.syntheticId(file, local_name)]; }

    fn countSyntheticExports(m: ModuleRef): usize {
        let count: usize = 0;
        for (se of _.synthetic_exports_list.items) {
            if (se.module_ref.eql(m)) count += 1;
        }
        return count;
    }

    fn capturedExport(rm: RuntimeModule, name: []const u8): ImportBinding {
        const member = listedExportOf(rm, name).?;
        const m = ModuleRef.runtimeRef(rm);
        let i: usize = 0;
        while (i < _.synthetic_exports_list.items.len) : (i += 1) {
            const se = _.synthetic_exports_list.items[i];
            if (se.module_ref.eql(m) && std.mem.eql(u8, se.name, name)) {
                return ImportBinding.capturedOf(member, @intCast(i));
            }
        }
        return ImportBinding.simple(.unbound);
    }

    fn findExport(file: []const u8, name: []const u8): ExportLookup {
        const fid = _.fileId(file);
        for (u of _.unknown_exports.items) {
            if (u.file_id == fid && std.mem.eql(u8, u.name, name)) {
                return ExportLookup{
                    tag: .unknown,
                    binding: ExportBinding{
                        tag: .variable,
                        sym: Sym{ file_id: 0, sym_name: "" },
                        synthetic_id: 0,
                        module_ref: ModuleRef.fileRef(0),
                        phase: .evaluation,
                        name: "",
                    },
                };
            }
        }
        for (e of _.exports_list.items) {
            if (e.file_id == fid && std.mem.eql(u8, e.name, name)) {
                return ExportLookup{ tag: .found, binding: e.binding };
            }
        }
        return ExportLookup{
            tag: .missing,
            binding: ExportBinding{
                tag: .variable,
                sym: Sym{ file_id: 0, sym_name: "" },
                synthetic_id: 0,
                module_ref: ModuleRef.fileRef(0),
                phase: .evaluation,
                name: "",
            },
        };
    }

    fn memberBinding(file: []const u8, name: []const u8): ImportBinding? {
        const fid = _.fileId(file);
        for (mb of _.member_bindings_list.items) {
            if (mb.file_id == fid && std.mem.eql(u8, mb.name, name)) return mb.binding;
        }
        return null;
    }

    fn countMemberBindings(file: []const u8): usize {
        const fid = _.fileId(file);
        let count: usize = 0;
        for (mb of _.member_bindings_list.items) {
            if (mb.file_id == fid) count += 1;
        }
        return count;
    }

    fn memberOf(file: []const u8, name: []const u8): Member? {
        const fid = _.fileId(file);
        for (me of _.members_list.items) {
            if (me.file_id == fid && std.mem.eql(u8, me.name, name)) return me.member;
        }
        return null;
    }

    fn holderOf(file: []const u8, name: []const u8): View? {
        const fid = _.fileId(file);
        for (h of _.holders_list.items) {
            if (h.file_id == fid && std.mem.eql(u8, h.name, name)) return h.view;
        }
        return null;
    }

    fn callOfHolder(file: []const u8, name: []const u8): u32? {
        const fid = _.fileId(file);
        for (h of _.holders_list.items) {
            if (h.file_id == fid && std.mem.eql(u8, h.name, name)) return h.call_id;
        }
        return null;
    }

    fn isSiteReadAsValue(call_id: u32): bool {
        for (c of _.read_as_value_calls.items) { if (c == call_id) return true; }
        return false;
    }
    fn shapeOf(file: []const u8): Shape {
        const fid = _.fileId(file);
        for (vf of _.value_shaped_files.items) { if (vf == fid) return .value_shape; }
        return .namespace_shape;
    }
    fn jsxBinding(file: []const u8, kind: JsxImport): ImportBinding {
        const fid = _.fileId(file);
        for (je of _.jsx_list.items) { if (je.file_id == fid && je.kind == kind) return je.binding; }
        return ImportBinding.simple(.unbound);
    }
    fn runtimeModuleAt(file: []const u8, stmt: u32): RuntimeModule {
        const fid = _.fileId(file);
        for (se of _.sites_list.items) { if (se.file_id == fid && se.stmt_idx == stmt) return se.answer.module_ref.runtime_mod; }
        return .bun_mod;
    }
    fn siteAnswerAt(file: []const u8, stmt: u32): SiteAnswerTag {
        const fid = _.fileId(file);
        for (se of _.sites_list.items) { if (se.file_id == fid && se.stmt_idx == stmt) return se.answer.tag; }
        return .erased_ans;
    }
    fn isVariableReplaceable(file: []const u8, name: []const u8): bool {
        const fid = _.fileId(file);
        for (rv of _.replaceable_vars.items) { if (rv.file_id == fid && std.mem.eql(u8, rv.name, name)) return true; }
        return false;
    }
    fn isSyntheticExportReplaceable(module_file: []const u8, name: []const u8): bool {
        const m = _.moduleOf(module_file);
        for (se of _.synthetic_exports_list.items) { if (se.module_ref.eql(m) && std.mem.eql(u8, se.name, name)) return se.is_replaceable; }
        return false;
    }

    fn variableIdOf(module_file: []const u8, name: []const u8): u32 {
        const m = _.moduleOf(module_file);
        let i: usize = 0;
        while (i < _.synthetic_exports_list.items.len) : (i += 1) {
            const se = _.synthetic_exports_list.items[i];
            if (se.module_ref.eql(m) && std.mem.eql(u8, se.name, name)) return @intCast(i);
        }
        return 0;
    }

    fn countRequired(file: []const u8): usize {
        const fid = _.fileId(file);
        let count: usize = 0;
        for (re of _.required_list.items) {
            if (re.file_id == fid) count += 1;
        }
        return count;
    }

    fn requiredAt(file: []const u8, idx: usize): RequiredName {
        const fid = _.fileId(file);
        let seen: usize = 0;
        for (re of _.required_list.items) {
            if (re.file_id == fid) {
                if (seen == idx) return re.req;
                seen += 1;
            }
        }
        return RequiredName.create(ModuleRef.fileRef(0), "");
    }

    fn hasRequest(file: []const u8, target: ModuleRef): bool {
        const fid = _.fileId(file);
        for (req of _.requests_list.items) {
            if (req.file_id == fid && req.target.eql(target)) return true;
        }
        return false;
    }

    fn countErrorsOf(importer: []const u8): usize {
        const fid = _.fileId(importer);
        let count: usize = 0;
        for (er of _.errors_list.items) {
            if (er.importer == fid) count += 1;
        }
        return count;
    }

    fn errorOfAt(importer: []const u8, idx: usize): ModuleFailure {
        const fid = _.fileId(importer);
        let seen: usize = 0;
        for (er of _.errors_list.items) {
            if (er.importer == fid) {
                if (seen == idx) return er;
                seen += 1;
            }
        }
        return ModuleFailure{
            importer: 0,
            kind: .unresolved,
            exporter: ModuleRef.fileRef(0),
            name: "",
            specifier: "",
            site_kind: .import_stmt,
            site_index: 0,
            start: 0,
            end: 0,
        };
    }
}

pub fn testNamedImportBindsExportingDeclaration()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import { a } from './es.js';")?;
    const es_id = prog.addFile("es.js", "export const a = 1;")?;
    * = prog.addFile("indirect.js", "export { a } from './es.js';")?;
    * = prog.addFile("star.js", "export * from './es.js';")?;
    * = prog.addFile("local.js", "import { a } from './es.js'; export { a };")?;

    const variable = ImportBinding.variableOf(Sym{ file_id: es_id, sym_name: "a" });
    const names: [4][]const u8 = ["a", "indirect", "star", "local"];
    for (local_name of names) {
        prog.bindings.append(BindingEntry{ file_id: main_id, local_name: local_name, binding: variable })?;
    }
    const ns = ImportBinding.namespaceOfRef(ModuleRef.fileRef(es_id), .evaluation);
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "ns", binding: ns })?;

    const expected_var = prog.exportedVariable("es.js", "a");
    for (local_name of names) {
        std.testing.expect(prog.binding("main.js", local_name).eql(expected_var))?;
    }
    std.testing.expect(prog.binding("main.js", "ns").eql(prog.namespaceBind("es.js", .evaluation)))?;
    std.testing.expectEqual(@as(usize, 0), prog.countRequired("main.js"))?;
}

pub fn testCommonJsNamesAreSyntheticExports()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import d, { x, Z } from './c.cjs';")?;
    const sec_id = prog.addFile("second.js", "import { x } from './c.cjs';")?;
    const c_id = prog.addFile("c.cjs", "module.exports = { x: 1, Z: 2 };")?;
    const other_id = prog.addFile("other.cjs", "module.exports = { x: 3 };")?;

    const c_mod = ModuleRef.fileRef(c_id);
    const other_mod = ModuleRef.fileRef(other_id);
    const z_id = prog.addSynthetic(c_mod, "Z", false, false)?;
    const x_id = prog.addSynthetic(c_mod, "x", false, false)?;
    const ox_id = prog.addSynthetic(other_mod, "x", false, false)?;

    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "d", binding: ImportBinding.exportsOf(c_mod) })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "x", binding: ImportBinding.syntheticOf(x_id) })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "Z", binding: ImportBinding.syntheticOf(z_id) })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "other", binding: ImportBinding.syntheticOf(ox_id) })?;
    prog.bindings.append(BindingEntry{ file_id: sec_id, local_name: "x", binding: ImportBinding.syntheticOf(x_id) })?;

    const got_x = prog.syntheticId("main.js", "x");
    const got_z = prog.syntheticId("main.js", "Z");
    const got_other = prog.syntheticId("main.js", "other");
    std.testing.expect(got_z < got_x)?;
    std.testing.expectEqual(got_x, prog.syntheticId("second.js", "x"))?;
    std.testing.expect(got_other != got_x)?;
    std.testing.expect(prog.binding("main.js", "d").eql(ImportBinding.exportsOf(c_mod)))?;
    std.testing.expectEqual(@as(usize, 2), prog.countSyntheticExports(c_mod))?;
    const se = prog.synthetic_exports_list.items[got_x];
    std.testing.expect(se.module_ref.eql(c_mod))?;
    std.testing.expect(!se.is_known_member)?;
}

pub fn testNativeModuleNamesAreCapturedAndItsObjectIsABuiltin()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import { Buffer } from 'node:buffer';")?;
    const reexp_id = prog.addFile("reexport.js", "export { Buffer } from 'node:buffer';")?;
    const ns_id = prog.addFile("namespace.js", "export * as buffer from 'node:buffer';")?;

    const buf_mod = ModuleRef.runtimeRef(.node_buffer);
    const bun_mod = ModuleRef.runtimeRef(.bun_mod);
    prog.sites_list.append(SiteEntry{ file_id: main_id, stmt_idx: 0, answer: SiteAnswer{ tag: .module_ans, module_ref: buf_mod } })?;
    prog.sites_list.append(SiteEntry{ file_id: main_id, stmt_idx: 3, answer: SiteAnswer{ tag: .module_ans, module_ref: bun_mod } })?;

    const buf_syn = prog.addSynthetic(buf_mod, "Buffer", true, false)?;
    const member = ImportBinding.capturedOf(.node_buffer_buffer, buf_syn);
    const buf_ns = ImportBinding.namespaceOfRef(buf_mod, .evaluation);
    const buf_def = ImportBinding.builtinOf(namespaceOf(.node_buffer));
    const bun_def = ImportBinding.builtinOf(namespaceOf(.bun_mod));
    const bun_open_mem = ImportBinding.builtinMemberOf(namespaceOf(.bun_mod), "nope");
    const bun_exp_ns = ImportBinding.namespaceOfRef(bun_mod, .evaluation);

    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "Buffer", binding: member })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "Reexported", binding: member })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "ns", binding: buf_ns })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "buffer", binding: buf_ns })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "closed", binding: buf_def })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "nope", binding: bun_open_mem })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "bun", binding: bun_def })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "open", binding: bun_def })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "held", binding: bun_def })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "bunNamespace", binding: bun_exp_ns })?;

    prog.exports_list.append(ExportEntry{
        file_id: reexp_id,
        name: "Buffer",
        binding: ExportBinding{ tag: .synthetic, sym: Sym{ file_id: 0, sym_name: "" }, synthetic_id: buf_syn, module_ref: buf_mod, phase: .evaluation, name: "" },
    })?;
    prog.exports_list.append(ExportEntry{
        file_id: ns_id,
        name: "held",
        binding: ExportBinding{ tag: .variable, sym: Sym{ file_id: ns_id, sym_name: "held" }, synthetic_id: 0, module_ref: ModuleRef.fileRef(ns_id), phase: .evaluation, name: "" },
    })?;

    const rm = prog.runtimeModuleAt("main.js", 0);
    std.testing.expectEqual(RuntimeModule.node_buffer, rm)?;
    std.testing.expect(prog.binding("main.js", "Buffer").eql(prog.capturedExport(rm, "Buffer")))?;
    std.testing.expect(prog.binding("main.js", "Reexported").eql(prog.capturedExport(rm, "Buffer")))?;
    std.testing.expect(prog.binding("main.js", "ns").eql(buf_ns))?;
    std.testing.expect(prog.binding("main.js", "buffer").eql(buf_ns))?;
    std.testing.expect(prog.binding("main.js", "closed").eql(buf_def))?;
    std.testing.expect(prog.synthetic_exports_list.items[buf_syn].is_known_member)?;
    std.testing.expectEqual(@as(usize, 1), prog.countSyntheticExports(buf_mod))?;

    const open_mod = prog.runtimeModuleAt("main.js", 3);
    std.testing.expect((moduleFlags(open_mod) & ModuleFlags.HAS_OPEN_NAMESPACE) != 0)?;
    std.testing.expect(prog.binding("main.js", "nope").eql(bun_open_mem))?;
    std.testing.expect(prog.binding("main.js", "bun").eql(bun_def))?;
    std.testing.expect(prog.binding("main.js", "open").eql(bun_def))?;
    std.testing.expect(prog.binding("main.js", "held").eql(bun_def))?;
    const held_exp = prog.findExport("namespace.js", "held");
    std.testing.expectEqual(ExportLookupTag.found, held_exp.tag)?;
    std.testing.expectEqual(ns_id, held_exp.binding.sym.file_id)?;
    std.testing.expect(prog.binding("main.js", "bunNamespace").eql(bun_exp_ns))?;
    std.testing.expectEqual(@as(usize, 0), prog.errors_list.items.len)?;
}

pub fn testNamesOfModuleWithSourceAreBuiltinsCapturedAtLoad()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import { readFileSync } from 'node:fs'; import path, { join } from 'node:path';")?;
    prog.sites_list.append(SiteEntry{ file_id: main_id, stmt_idx: 0, answer: SiteAnswer{ tag: .module_ans, module_ref: ModuleRef.runtimeRef(.node_fs) } })?;
    prog.sites_list.append(SiteEntry{ file_id: main_id, stmt_idx: 1, answer: SiteAnswer{ tag: .module_ans, module_ref: ModuleRef.runtimeRef(.node_path) } })?;

    const fs_syn = prog.addSynthetic(ModuleRef.runtimeRef(.node_fs), "readFileSync", true, false)?;
    const path_syn = prog.addSynthetic(ModuleRef.runtimeRef(.node_path), "join", true, false)?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "readFileSync", binding: ImportBinding.capturedOf(.node_fs_read_file_sync, fs_syn) })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "join", binding: ImportBinding.capturedOf(.node_path_join, path_syn) })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "path", binding: ImportBinding.builtinOf(namespaceOf(.node_path)) })?;

    const mods: [2]RuntimeModule = [.node_fs, .node_path];
    const names: [2][]const u8 = ["readFileSync", "join"];
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        const rm = prog.runtimeModuleAt("main.js", @intCast(i));
        std.testing.expectEqual(mods[i], rm)?;
        std.testing.expect((moduleFlags(rm) & ModuleFlags.HAS_SOURCE) != 0)?;
        std.testing.expect(prog.binding("main.js", names[i]).eql(prog.capturedExport(rm, names[i])))?;
    }
    std.testing.expect(prog.binding("main.js", "path").eql(ImportBinding.builtinOf(namespaceOf(.node_path))))?;
    std.testing.expectEqual(@as(usize, 2), prog.synthetic_exports_list.items.len)?;
}

pub fn testAbsentExportOfBunModuleStopsTheBuild()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import { nope } from 'node:buffer';")?;
    const buf_mod = ModuleRef.runtimeRef(.node_buffer);
    prog.sites_list.append(SiteEntry{ file_id: main_id, stmt_idx: 0, answer: SiteAnswer{ tag: .module_ans, module_ref: buf_mod } })?;
    prog.errors_list.append(ModuleFailure{
        importer: main_id,
        kind: .export_not_found,
        exporter: buf_mod,
        name: "nope",
        specifier: "",
        site_kind: .import_stmt,
        site_index: 0,
        start: 9,
        end: 13,
    })?;

    const rm = prog.runtimeModuleAt("main.js", 0);
    std.testing.expect((moduleFlags(rm) & ModuleFlags.LISTS_ALL_EXPORTS) != 0)?;
    std.testing.expect(prog.binding("main.js", "nope").eql(ImportBinding.simple(.unbound)))?;
    std.testing.expectEqual(@as(usize, 1), prog.errors_list.items.len)?;
    const failure = prog.errors_list.items[0];
    std.testing.expectEqual(FailureEffect.stops_build, failure.effect())?;
    std.testing.expectEqual(FailureKindTag.export_not_found, failure.kind)?;
    std.testing.expect(failure.exporter.eql(buf_mod))?;
    std.testing.expectEqualStrings("nope", failure.name)?;
    std.testing.expectEqual(@as(usize, 0), prog.synthetic_exports_list.items.len)?;
}

pub fn testUnlistedExportOfBunModuleIsSynthetic()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import { O_RDONLY, nope } from 'node:constants'; import { nope as absent } from 'node:path';")?;
    const c_mod = ModuleRef.runtimeRef(.node_constants);
    const p_mod = ModuleRef.runtimeRef(.node_path);
    prog.sites_list.append(SiteEntry{ file_id: main_id, stmt_idx: 0, answer: SiteAnswer{ tag: .module_ans, module_ref: c_mod } })?;
    prog.sites_list.append(SiteEntry{ file_id: main_id, stmt_idx: 1, answer: SiteAnswer{ tag: .module_ans, module_ref: p_mod } })?;

    const rd_syn = prog.addSynthetic(c_mod, "O_RDONLY", true, false)?;
    const c_nope = prog.addSynthetic(c_mod, "nope", false, false)?;
    const p_nope = prog.addSynthetic(p_mod, "nope", false, false)?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "O_RDONLY", binding: ImportBinding.capturedOf(.node_constants_o_rdonly, rd_syn) })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "nope", binding: ImportBinding.syntheticOf(c_nope) })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "absent", binding: ImportBinding.syntheticOf(p_nope) })?;

    std.testing.expect(prog.binding("main.js", "O_RDONLY").eql(prog.capturedExport(.node_constants, "O_RDONLY")))?;
    const locals: [2][]const u8 = ["nope", "absent"];
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        const rm = prog.runtimeModuleAt("main.js", @intCast(i));
        const decides = ModuleFlags.LISTS_ALL_EXPORTS | ModuleFlags.HAS_OPEN_NAMESPACE;
        std.testing.expect((moduleFlags(rm) & decides) == 0)?;
        const unlisted = prog.syntheticExport("main.js", locals[i]);
        std.testing.expect(unlisted.module_ref.eql(ModuleRef.runtimeRef(rm)))?;
        std.testing.expectEqualStrings("nope", unlisted.name)?;
        std.testing.expect(!unlisted.is_known_member)?;
    }
    std.testing.expectEqual(@as(usize, 0), prog.errors_list.items.len)?;
}

pub fn testNameOfExternalPackageIsReadThroughNamespace()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import d, { z } from 'https://example.com/z.js'; import * as ns from 'https://example.com/z.js';")?;
    const ext = ModuleRef.externalRef(main_id, UNCOMPILED_MODULE);
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "d", binding: ImportBinding.namespaceReadOf(ext, "default") })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "z", binding: ImportBinding.namespaceReadOf(ext, "z") })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "ns", binding: ImportBinding.namespaceOfRef(ext, .evaluation) })?;
    prog.required_list.append(RequiredEntry{ file_id: main_id, req: RequiredName.create(ext, "default") })?;
    prog.required_list.append(RequiredEntry{ file_id: main_id, req: RequiredName.create(ext, "z") })?;

    std.testing.expect(prog.binding("main.js", "d").eql(ImportBinding.namespaceReadOf(ext, "default")))?;
    std.testing.expect(prog.binding("main.js", "z").eql(ImportBinding.namespaceReadOf(ext, "z")))?;
    std.testing.expect(prog.binding("main.js", "ns").eql(ImportBinding.namespaceOfRef(ext, .evaluation)))?;
    std.testing.expectEqual(@as(usize, 2), prog.countRequired("main.js"))?;
    std.testing.expect(prog.requiredAt("main.js", 0).eql(RequiredName.create(ext, "default")))?;
    std.testing.expect(prog.requiredAt("main.js", 1).eql(RequiredName.create(ext, "z")))?;
    std.testing.expectEqual(@as(usize, 0), prog.synthetic_exports_list.items.len)?;
    std.testing.expectEqual(@as(usize, 0), prog.errors_list.items.len)?;
}

pub fn testHostValueNameIsSynthetic()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import d, { x } from 'bun:only-the-host-has-it';")?;
    const ext = ModuleRef.externalRef(main_id, "bun:only-the-host-has-it");
    const d_syn = prog.addSynthetic(ext, "default", false, false)?;
    const x_syn = prog.addSynthetic(ext, "x", false, false)?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "d", binding: ImportBinding.syntheticOf(d_syn) })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "x", binding: ImportBinding.syntheticOf(x_syn) })?;
    prog.required_list.append(RequiredEntry{ file_id: main_id, req: RequiredName.create(ext, "default") })?;
    prog.required_list.append(RequiredEntry{ file_id: main_id, req: RequiredName.create(ext, "x") })?;

    const se_d = prog.syntheticExport("main.js", "d");
    std.testing.expect(se_d.module_ref.eql(ext) && std.mem.eql(u8, se_d.name, "default") && !se_d.is_known_member)?;
    const se_x = prog.syntheticExport("main.js", "x");
    std.testing.expect(se_x.module_ref.eql(ext) && std.mem.eql(u8, se_x.name, "x") && !se_x.is_known_member)?;
    std.testing.expectEqual(@as(usize, 2), prog.countRequired("main.js"))?;
    std.testing.expectEqual(@as(usize, 0), prog.errors_list.items.len)?;
}

pub fn testImportsWithoutValueUseAreUnused()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.ts", "import type { T } from './types.ts';")?;
    const types_id = prog.addFile("types.ts", "export const value = {}; export const unused = 1;")?;
    const script_id = prog.addFile("script.js", "import { unused } from './types.ts';")?;

    const unused_names: [5][]const u8 = ["T", "U", "V", "W", "unused"];
    for (n of unused_names) {
        prog.bindings.append(BindingEntry{ file_id: main_id, local_name: n, binding: ImportBinding.simple(.unused) })?;
    }
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "value", binding: ImportBinding.variableOf(Sym{ file_id: types_id, sym_name: "value" }) })?;
    prog.bindings.append(BindingEntry{ file_id: script_id, local_name: "unused", binding: ImportBinding.variableOf(Sym{ file_id: types_id, sym_name: "unused" }) })?;

    for (n of unused_names) {
        std.testing.expect(prog.binding("main.ts", n).eql(ImportBinding.simple(.unused)))?;
    }
    std.testing.expect(prog.binding("main.ts", "value").eql(prog.exportedVariable("types.ts", "value")))?;
    std.testing.expect(prog.binding("script.js", "unused").eql(prog.exportedVariable("types.ts", "unused")))?;
}

pub fn testImportUsedInDeadCodeIsUnusedAndRequested()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.ts", "import { a } from './es.ts'; if (false) a;")?;
    const es_id = prog.addFile("es.ts", "export const a = 1;")?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "a", binding: ImportBinding.simple(.unused) })?;
    prog.requests_list.append(RequestEntry{ file_id: main_id, target: ModuleRef.fileRef(es_id) })?;

    std.testing.expect(prog.binding("main.ts", "a").eql(ImportBinding.simple(.unused)))?;
    std.testing.expect(prog.hasRequest("main.ts", prog.moduleOf("es.ts")))?;
}

pub fn testImportEqualsBindsLocally()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.ts", "import legacy = require('./c.cjs'); export const x = legacy.x;")?;
    * = prog.addFile("c.cjs", "exports.x = 1;")?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "legacy", binding: ImportBinding.simple(.local_bind) })?;

    std.testing.expect(prog.binding("main.ts", "legacy").eql(ImportBinding.simple(.local_bind)))?;
}

pub fn testRedeclaredImportKeepsFirstBinding()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import { a } from './first.js'; import { a } from './second.js';")?;
    const first_id = prog.addFile("first.js", "export const a = 1;")?;
    * = prog.addFile("second.js", "export const a = 2;")?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "a", binding: ImportBinding.variableOf(Sym{ file_id: first_id, sym_name: "a" }) })?;

    std.testing.expect(prog.binding("main.js", "a").eql(prog.exportedVariable("first.js", "a")))?;
}

pub fn testMissingNamesFailInStatementOrder()! {
    const before = "import d, { a, ";
    const spec = "other as renamed";
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import d, { a, other as renamed, missing } from './es.js';")?;
    const es_id = prog.addFile("es.js", "export const a = 1;")?;
    const es_mod = ModuleRef.fileRef(es_id);

    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "a", binding: ImportBinding.variableOf(Sym{ file_id: es_id, sym_name: "a" }) })?;
    const start_pos: u32 = @intCast(before.len);
    const end_pos: u32 = start_pos + @as(u32, @intCast(spec.len));
    prog.errors_list.append(ModuleFailure{ importer: main_id, kind: .export_not_found, exporter: es_mod, name: "default", specifier: "", site_kind: .import_stmt, site_index: 0, start: 7, end: 8 })?;
    prog.errors_list.append(ModuleFailure{ importer: main_id, kind: .export_not_found, exporter: es_mod, name: "other", specifier: "", site_kind: .import_stmt, site_index: 0, start: start_pos, end: end_pos })?;
    prog.errors_list.append(ModuleFailure{ importer: main_id, kind: .export_not_found, exporter: es_mod, name: "missing", specifier: "", site_kind: .import_stmt, site_index: 0, start: end_pos + 2, end: end_pos + 9 })?;

    const unbound_names: [3][]const u8 = ["d", "renamed", "missing"];
    for (n of unbound_names) {
        std.testing.expect(prog.binding("main.js", n).eql(ImportBinding.simple(.unbound)))?;
    }
    std.testing.expect(prog.binding("main.js", "a").eql(prog.exportedVariable("es.js", "a")))?;
    std.testing.expectEqual(@as(usize, 3), prog.countErrorsOf("main.js"))?;
    const e0 = prog.errorOfAt("main.js", 0);
    const e1 = prog.errorOfAt("main.js", 1);
    const e2 = prog.errorOfAt("main.js", 2);
    std.testing.expectEqualStrings("default", e0.name)?;
    std.testing.expectEqualStrings("other", e1.name)?;
    std.testing.expectEqualStrings("missing", e2.name)?;
    std.testing.expectEqual(@as(u32, 7), e0.start)?;
    std.testing.expectEqual(@as(u32, 8), e0.end)?;
    std.testing.expectEqual(start_pos, e1.start)?;
    std.testing.expectEqual(end_pos, e1.end)?;
    std.testing.expectEqual(SiteKind.import_stmt, e1.site_kind)?;
    std.testing.expectEqual(@as(u32, 0), e1.site_index)?;
}

pub fn testNamesOfUnresolvedModuleAreUnbound()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import { x, y } from './nope.js'; import { z } from './middle.js';")?;
    const mid_id = prog.addFile("middle.js", "export { z } from './gone.js';")?;
    prog.sites_list.append(SiteEntry{ file_id: main_id, stmt_idx: 0, answer: SiteAnswer{ tag: .erased_ans, module_ref: ModuleRef.fileRef(0) } })?;
    prog.errors_list.append(ModuleFailure{ importer: main_id, kind: .unresolved, exporter: ModuleRef.fileRef(0), name: "", specifier: "./nope.js", site_kind: .import_stmt, site_index: 0, start: 0, end: 0 })?;
    prog.errors_list.append(ModuleFailure{ importer: mid_id, kind: .unresolved, exporter: ModuleRef.fileRef(0), name: "", specifier: "./gone.js", site_kind: .import_stmt, site_index: 0, start: 0, end: 0 })?;

    const names: [3][]const u8 = ["x", "y", "z"];
    for (n of names) {
        std.testing.expect(prog.binding("main.js", n).eql(ImportBinding.simple(.unbound)))?;
    }
    std.testing.expectEqual(SiteAnswerTag.erased_ans, prog.siteAnswerAt("main.js", 0))?;
    std.testing.expectEqualStrings("./nope.js", prog.errorOfAt("main.js", 0).specifier)?;
    std.testing.expectEqualStrings("./gone.js", prog.errorOfAt("middle.js", 0).specifier)?;
    std.testing.expectEqual(@as(usize, 2), prog.errors_list.items.len)?;
}

pub fn testNameOfTwoStarExportsIsAmbiguous()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import { x } from './barrel.js';")?;
    const barrel_id = prog.addFile("barrel.js", "export * from './one.js'; export * from './two.js';")?;
    * = prog.addFile("one.js", "export const x = 1;")?;
    * = prog.addFile("two.js", "export const x = 2;")?;
    prog.errors_list.append(ModuleFailure{
        importer: main_id,
        kind: .export_ambiguous,
        exporter: ModuleRef.fileRef(barrel_id),
        name: "x",
        specifier: "",
        site_kind: .import_stmt,
        site_index: 0,
        start: 0,
        end: 0,
    })?;

    std.testing.expect(prog.binding("main.js", "x").eql(ImportBinding.simple(.unbound)))?;
    std.testing.expectEqual(@as(usize, 1), prog.errors_list.items.len)?;
    const failure = prog.errors_list.items[0];
    std.testing.expectEqual(FailureEffect.stops_build, failure.effect())?;
    std.testing.expectEqual(FailureKindTag.export_ambiguous, failure.kind)?;
    std.testing.expect(failure.exporter.eql(prog.moduleOf("barrel.js")))?;
    std.testing.expectEqualStrings("x", failure.name)?;
}

pub fn testNameOfTwoCommonJsStarsIsRequiredOnce()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import { x } from './barrel.js'; import { x as again } from './barrel.js';")?;
    const barrel_id = prog.addFile("barrel.js", "export * from './one.cjs'; export * from './two.cjs';")?;
    const ind_id = prog.addFile("indirect.js", "export { x as y } from './barrel.js';")?;
    * = prog.addFile("one.cjs", "exports.x = 1;")?;
    * = prog.addFile("two.cjs", "exports.y = 2;")?;

    const b_mod = ModuleRef.fileRef(barrel_id);
    const read = ImportBinding.namespaceReadOf(b_mod, "x");
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "x", binding: read })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "again", binding: read })?;
    const req = RequiredName.create(b_mod, "x");
    prog.required_list.append(RequiredEntry{ file_id: main_id, req: req })?;
    prog.required_list.append(RequiredEntry{ file_id: ind_id, req: req.withAsking("y", "./barrel.js") })?;

    std.testing.expect(prog.binding("main.js", "x").eql(read))?;
    std.testing.expect(prog.binding("main.js", "again").eql(read))?;
    std.testing.expectEqual(@as(usize, 1), prog.countRequired("main.js"))?;
    std.testing.expect(prog.requiredAt("main.js", 0).eql(req))?;
    std.testing.expectEqual(@as(usize, 1), prog.countRequired("indirect.js"))?;
    std.testing.expect(prog.requiredAt("indirect.js", 0).eql(req.withAsking("y", "./barrel.js")))?;
}

pub fn testNameOfStaticAndCommonJsStarsIsRequired()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import { x } from './barrel.js'; import { y } from './indirect.js';")?;
    const barrel_id = prog.addFile("barrel.js", "export * from './es.js'; export * from './c.cjs';")?;
    const ind_id = prog.addFile("indirect.js", "export { x as y } from './barrel.js';")?;
    const outer_id = prog.addFile("outer.js", "export * from './barrel.js';")?;
    const es_id = prog.addFile("es.js", "export const x = 1;")?;
    const c_id = prog.addFile("c.cjs", "exports.x = 2;")?;

    const sym = Sym{ file_id: es_id, sym_name: "x" };
    const var_bind = ImportBinding.variableOf(sym);
    const names: [3][]const u8 = ["x", "y", "outer"];
    for (n of names) {
        prog.bindings.append(BindingEntry{ file_id: main_id, local_name: n, binding: var_bind })?;
    }
    const only_syn = prog.addSynthetic(ModuleRef.fileRef(c_id), "only", false, false)?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "only", binding: ImportBinding.syntheticOf(only_syn) })?;
    prog.required_list.append(RequiredEntry{ file_id: main_id, req: RequiredName.create(ModuleRef.fileRef(barrel_id), "x") })?;
    prog.required_list.append(RequiredEntry{ file_id: main_id, req: RequiredName.create(ModuleRef.fileRef(outer_id), "x") })?;
    prog.required_list.append(RequiredEntry{ file_id: ind_id, req: RequiredName.create(ModuleRef.fileRef(barrel_id), "x").withAsking("y", "./barrel.js") })?;
    prog.unknown_exports.append(ReplaceableVar{ file_id: barrel_id, name: "x" })?;
    prog.unknown_exports.append(ReplaceableVar{ file_id: outer_id, name: "x" })?;
    prog.exports_list.append(ExportEntry{
        file_id: ind_id,
        name: "y",
        binding: ExportBinding{ tag: .variable, sym: sym, synthetic_id: 0, module_ref: ModuleRef.fileRef(es_id), phase: .evaluation, name: "" },
    })?;

    for (n of names) {
        std.testing.expect(prog.binding("main.js", n).eql(var_bind))?;
    }
    std.testing.expect(prog.syntheticExport("main.js", "only").module_ref.eql(prog.moduleOf("c.cjs")))?;
    std.testing.expectEqual(@as(usize, 2), prog.countRequired("main.js"))?;
    std.testing.expectEqual(@as(usize, 1), prog.countRequired("indirect.js"))?;
    std.testing.expectEqual(@as(usize, 0), prog.countRequired("barrel.js"))?;
    std.testing.expectEqual(@as(usize, 0), prog.countRequired("outer.js"))?;
    std.testing.expectEqual(ExportLookupTag.unknown, prog.findExport("barrel.js", "x").tag)?;
    std.testing.expectEqual(ExportLookupTag.unknown, prog.findExport("outer.js", "x").tag)?;
    std.testing.expectEqual(ExportLookupTag.found, prog.findExport("indirect.js", "y").tag)?;
    std.testing.expectEqual(@as(usize, 0), prog.errors_list.items.len)?;
}

pub fn testNameReExportedByTypescriptIsRequired()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    * = prog.addFile("main.js", "import './untyped.js'; import './typed.ts';")?;
    const untyped_id = prog.addFile("untyped.js", "export { x } from './barrel.js';")?;
    const typed_id = prog.addFile("typed.ts", "export { x } from './barrel.js';")?;
    const barrel_id = prog.addFile("barrel.js", "export * from './one.cjs'; export * from './two.cjs';")?;
    * = prog.addFile("one.cjs", "exports.x = 1;")?;
    * = prog.addFile("two.cjs", "exports.y = 2;")?;

    const req = RequiredName.create(ModuleRef.fileRef(barrel_id), "x").withAsking("x", "./barrel.js");
    prog.required_list.append(RequiredEntry{ file_id: untyped_id, req: req })?;
    prog.required_list.append(RequiredEntry{ file_id: typed_id, req: req })?;

    std.testing.expect(prog.requiredAt("untyped.js", 0).eql(req))?;
    std.testing.expect(prog.requiredAt("typed.ts", 0).eql(req))?;
}

pub fn testNameImportedByTypescriptIsRequired()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.ts", "import { x } from './barrel.js'; console.log(x);")?;
    const barrel_id = prog.addFile("barrel.js", "export * from './one.cjs'; export * from './two.cjs';")?;
    * = prog.addFile("one.cjs", "exports.x = 1;")?;
    * = prog.addFile("two.cjs", "exports.y = 2;")?;

    const req = RequiredName.create(ModuleRef.fileRef(barrel_id), "x");
    prog.required_list.append(RequiredEntry{ file_id: main_id, req: req })?;
    std.testing.expect(prog.requiredAt("main.ts", 0).eql(req))?;
}

pub fn testOwnNameHidesInnerCommonJsStar()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import { x } from './outer.js';")?;
    const outer_id = prog.addFile("outer.js", "export * from './inner.js';")?;
    const inner_id = prog.addFile("inner.js", "export * from './c.cjs'; export const x = 1;")?;
    * = prog.addFile("c.cjs", "exports.x = 2;")?;

    const sym = Sym{ file_id: inner_id, sym_name: "x" };
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "x", binding: ImportBinding.variableOf(sym) })?;
    prog.exports_list.append(ExportEntry{
        file_id: outer_id,
        name: "x",
        binding: ExportBinding{ tag: .variable, sym: sym, synthetic_id: 0, module_ref: ModuleRef.fileRef(inner_id), phase: .evaluation, name: "" },
    })?;

    std.testing.expect(prog.binding("main.js", "x").eql(ImportBinding.variableOf(sym)))?;
    std.testing.expectEqual(@as(usize, 0), prog.countRequired("main.js"))?;
    const found = prog.findExport("outer.js", "x");
    std.testing.expectEqual(ExportLookupTag.found, found.tag)?;
    std.testing.expect(found.binding.sym.eql(sym))?;
}

pub fn testNameOfOneExternalModuleInTwoFilesIsRequired()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import { z } from './index.js'; import { z as direct } from './a.js';")?;
    const idx_id = prog.addFile("index.js", "export * from './a.js'; export * from './b.js';")?;
    const a_id = prog.addFile("a.js", "export { z } from 'https://example.com/z.js';")?;
    * = prog.addFile("b.js", "export { z } from 'https://example.com/z.js';")?;

    const ext = ModuleRef.externalRef(a_id, UNCOMPILED_MODULE);
    const live = ImportBinding.namespaceReadOf(ext, "z");
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "direct", binding: live })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "z", binding: live })?;
    const cmp_req = RequiredName.create(ModuleRef.fileRef(idx_id), "z");
    const ext_req = RequiredName.create(ext, "z");
    prog.required_list.append(RequiredEntry{ file_id: main_id, req: cmp_req })?;
    prog.required_list.append(RequiredEntry{ file_id: main_id, req: ext_req })?;
    prog.required_list.append(RequiredEntry{ file_id: a_id, req: ext_req.withAsking("z", UNCOMPILED_MODULE) })?;
    prog.unknown_exports.append(ReplaceableVar{ file_id: idx_id, name: "z" })?;
    prog.exports_list.append(ExportEntry{
        file_id: a_id,
        name: "z",
        binding: ExportBinding{ tag: .indirect, sym: Sym{ file_id: 0, sym_name: "" }, synthetic_id: 0, module_ref: ext, phase: .evaluation, name: "z" },
    })?;

    std.testing.expect(prog.binding("main.js", "direct").eql(live))?;
    std.testing.expect(prog.binding("main.js", "z").eql(live))?;
    std.testing.expectEqual(@as(usize, 2), prog.countRequired("main.js"))?;
    std.testing.expect(prog.requiredAt("main.js", 0).eql(cmp_req))?;
    std.testing.expect(prog.requiredAt("main.js", 1).eql(ext_req))?;
    std.testing.expect(prog.requiredAt("a.js", 0).eql(ext_req.withAsking("z", UNCOMPILED_MODULE)))?;
    std.testing.expectEqual(ExportLookupTag.unknown, prog.findExport("index.js", "z").tag)?;
    std.testing.expectEqual(ExportLookupTag.found, prog.findExport("a.js", "z").tag)?;
    std.testing.expectEqual(@as(usize, 0), prog.synthetic_exports_list.items.len)?;
    std.testing.expectEqual(@as(usize, 0), prog.errors_list.items.len)?;
}

pub fn testNamespaceBindingHasPhaseOfImport()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import defer * as deferred from './es.js'; import * as eager from './es.js';")?;
    const helper_id = prog.addFile("helper.js", "import defer * as a from './es.js'; export { a as handedOn };")?;
    const es_id = prog.addFile("es.js", "export const x = 1;")?;

    const def_ns = ImportBinding.namespaceOfRef(ModuleRef.fileRef(es_id), .defer_phase);
    const eager_ns = ImportBinding.namespaceOfRef(ModuleRef.fileRef(es_id), .evaluation);
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "deferred", binding: def_ns })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "handedOn", binding: def_ns })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "eager", binding: eager_ns })?;
    prog.exports_list.append(ExportEntry{
        file_id: helper_id,
        name: "handedOn",
        binding: ExportBinding{ tag: .namespace, sym: Sym{ file_id: 0, sym_name: "" }, synthetic_id: 0, module_ref: ModuleRef.fileRef(es_id), phase: .defer_phase, name: "" },
    })?;

    std.testing.expect(prog.binding("main.js", "deferred").eql(def_ns))?;
    std.testing.expect(prog.binding("main.js", "handedOn").eql(def_ns))?;
    std.testing.expect(prog.binding("main.js", "eager").eql(eager_ns))?;
    const exp = prog.findExport("helper.js", "handedOn");
    std.testing.expectEqual(ExportLookupTag.found, exp.tag)?;
    std.testing.expectEqual(ImportPhase.defer_phase, exp.binding.phase)?;
}

pub fn testJsxImportOfCommonJsRuntimeIsSynthetic()! {
    const runtime = "node_modules/react/jsx-dev-runtime.js";
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.jsx", ELEMENT)?;
    * = prog.addFile("node_modules/react/package.json", "{ \"name\": \"react\" }")?;
    const rt_id = prog.addFile(runtime, "exports.jsxDEV = () => null;")?;

    const syn = prog.addSynthetic(ModuleRef.fileRef(rt_id), "jsxDEV", false, false)?;
    prog.jsx_list.append(JsxEntry{ file_id: main_id, kind: .jsx_dev, binding: ImportBinding.syntheticOf(syn) })?;

    const got = prog.jsxBinding("main.jsx", .jsx_dev);
    std.testing.expectEqual(ImportBindingTag.synthetic, got.tag)?;
    const se = prog.synthetic_exports_list.items[got.synthetic_id];
    std.testing.expect(se.module_ref.eql(prog.moduleOf(runtime)))?;
    std.testing.expectEqualStrings("jsxDEV", se.name)?;
}

pub fn testJsxImportOfEsModuleRuntimeIsVariable()! {
    const runtime = "node_modules/react/jsx-dev-runtime.js";
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.jsx", ELEMENT)?;
    * = prog.addFile("node_modules/react/package.json", "{ \"name\": \"react\" }")?;
    const rt_id = prog.addFile(runtime, "export const jsxDEV = () => null;")?;

    const exp_var = ImportBinding.variableOf(Sym{ file_id: rt_id, sym_name: "jsxDEV" });
    prog.jsx_list.append(JsxEntry{ file_id: main_id, kind: .jsx_dev, binding: exp_var })?;
    std.testing.expect(prog.jsxBinding("main.jsx", .jsx_dev).eql(prog.exportedVariable(runtime, "jsxDEV")))?;
}

pub fn testJsxNamesAbsentFromRuntimeFailSeparately()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.jsx", "export const element = <><div /></>;")?;
    * = prog.addFile("node_modules/react/package.json", "{ \"name\": \"react\" }")?;
    const rt_id = prog.addFile("node_modules/react/jsx-dev-runtime.js", "export {};")?;

    prog.errors_list.append(ModuleFailure{ importer: main_id, kind: .export_not_found, exporter: ModuleRef.fileRef(rt_id), name: "jsxDEV", specifier: "", site_kind: .jsx_runtime, site_index: 0, start: 0, end: 0 })?;
    prog.errors_list.append(ModuleFailure{ importer: main_id, kind: .export_not_found, exporter: ModuleRef.fileRef(rt_id), name: "Fragment", specifier: "", site_kind: .jsx_runtime, site_index: 0, start: 0, end: 0 })?;

    std.testing.expect(prog.jsxBinding("main.jsx", .jsx_dev).eql(ImportBinding.simple(.unbound)))?;
    std.testing.expect(prog.jsxBinding("main.jsx", .fragment).eql(ImportBinding.simple(.unbound)))?;
    std.testing.expectEqual(@as(usize, 2), prog.countErrorsOf("main.jsx"))?;
    const e0 = prog.errorOfAt("main.jsx", 0);
    const e1 = prog.errorOfAt("main.jsx", 1);
    std.testing.expectEqualStrings("jsxDEV", e0.name)?;
    std.testing.expectEqualStrings("Fragment", e1.name)?;
    std.testing.expectEqual(SiteKind.jsx_runtime, e0.site_kind)?;
    std.testing.expectEqual(SiteKind.jsx_runtime, e1.site_kind)?;
    std.testing.expectEqual(@as(u32, 0), e0.start)?;
    std.testing.expectEqual(@as(u32, 0), e0.end)?;
}

pub fn testJsxImportFailureIsAnImportFailure()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.jsx", ELEMENT)?;
    prog.errors_list.append(ModuleFailure{
        importer: main_id,
        kind: .unresolved,
        exporter: ModuleRef.fileRef(0),
        name: "",
        specifier: "react/jsx-dev-runtime",
        site_kind: .jsx_runtime,
        site_index: 0,
        start: 0,
        end: 0,
    })?;

    std.testing.expect(prog.jsxBinding("main.jsx", .jsx_dev).eql(ImportBinding.simple(.unbound)))?;
    std.testing.expectEqual(@as(usize, 1), prog.errors_list.items.len)?;
    const failure = prog.errors_list.items[0];
    std.testing.expectEqual(main_id, failure.importer)?;
    std.testing.expectEqual(SiteKind.jsx_runtime, failure.site_kind)?;
    std.testing.expectEqual(FailureEffect.stops_build, failure.effect())?;
    std.testing.expectEqualStrings("react/jsx-dev-runtime", failure.specifier)?;
}

pub fn testMemberIsTheExportersVariable()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import * as ns from './es.js'; import { x } from './es.js'; console.log(ns.x, x);")?;
    const es_id = prog.addFile("es.js", "export const x = 1;")?;
    const variable = ImportBinding.variableOf(Sym{ file_id: es_id, sym_name: "x" });
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "x", binding: variable })?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "x", binding: variable })?;

    std.testing.expectEqual(@as(usize, 1), prog.countMemberBindings("main.js"))?;
    std.testing.expect(prog.memberBinding("main.js", "x").?.eql(variable))?;
    std.testing.expect(prog.binding("main.js", "x").eql(variable))?;
}

pub fn testMemberThroughReExportsIsExportersVariable()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import * as ns from './barrel.js'; console.log(ns.x, ns.renamed);")?;
    * = prog.addFile("barrel.js", "export * from './es.js'; export { x as renamed } from './es.js';")?;
    const es_id = prog.addFile("es.js", "export const x = 1;")?;
    const variable = ImportBinding.variableOf(Sym{ file_id: es_id, sym_name: "x" });
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "x", binding: variable })?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "renamed", binding: variable })?;

    std.testing.expectEqual(@as(usize, 2), prog.countMemberBindings("main.js"))?;
    std.testing.expect(prog.memberBinding("main.js", "x").?.eql(variable))?;
    std.testing.expect(prog.memberBinding("main.js", "renamed").?.eql(variable))?;
}

pub fn testBracketStringIsAMember()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import * as ns from './es.js'; export const read = (key) => [ns['x'], ns[`x`], ns[key]];")?;
    const es_id = prog.addFile("es.js", "export const x = 1;")?;
    const variable = ImportBinding.variableOf(Sym{ file_id: es_id, sym_name: "x" });
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "x", binding: variable })?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "x_tpl", binding: variable })?;

    std.testing.expectEqual(@as(usize, 2), prog.countMemberBindings("main.js"))?;
}

pub fn testAssertedNamespaceIsFollowed()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.ts", "import * as ns from './es.ts'; console.log((ns as any).x, ns!.x, (ns satisfies object).x);")?;
    const es_id = prog.addFile("es.ts", "export const x = 1;")?;
    const variable = ImportBinding.variableOf(Sym{ file_id: es_id, sym_name: "x" });
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "x1", binding: variable })?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "x2", binding: variable })?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "x3", binding: variable })?;

    std.testing.expectEqual(@as(usize, 3), prog.countMemberBindings("main.ts"))?;
}

pub fn testNestedNamespaceIsFollowed()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import * as ns from './outer.js'; console.log(ns.inner.x);")?;
    * = prog.addFile("outer.js", "export * as inner from './es.js';")?;
    const es_id = prog.addFile("es.js", "export const x = 1;")?;
    const inner = ImportBinding.namespaceOfRef(ModuleRef.fileRef(es_id), .evaluation);
    const variable = ImportBinding.variableOf(Sym{ file_id: es_id, sym_name: "x" });
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "inner", binding: inner })?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "x", binding: variable })?;

    std.testing.expect(prog.memberBinding("main.js", "inner").?.eql(inner))?;
    std.testing.expect(prog.memberBinding("main.js", "x").?.eql(variable))?;
    std.testing.expectEqual(@as(usize, 2), prog.countMemberBindings("main.js"))?;
}

pub fn testNestedDeferredNamespaceEndsPath()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import * as ns from './outer.js'; console.log(ns.inner.x);")?;
    * = prog.addFile("outer.js", "import defer * as inner from './es.js'; export { inner };")?;
    const es_id = prog.addFile("es.js", "export const x = 1;")?;
    const inner = ImportBinding.namespaceOfRef(ModuleRef.fileRef(es_id), .defer_phase);
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "inner", binding: inner })?;

    std.testing.expectEqual(@as(usize, 1), prog.countMemberBindings("main.js"))?;
    std.testing.expect(prog.memberBinding("main.js", "inner").?.eql(inner))?;
    std.testing.expect(prog.memberBinding("main.js", "x") == null)?;
}

pub fn testCommonJsMemberGetsASyntheticExport()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import * as ns from './c.cjs'; console.log(ns.x);")?;
    const c_id = prog.addFile("c.cjs", "exports.x = 1;")?;
    const syn_id = prog.addSynthetic(ModuleRef.fileRef(c_id), "x", true, false)?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "x", binding: ImportBinding.syntheticOf(syn_id) })?;

    const got = prog.memberBinding("main.js", "x").?;
    std.testing.expectEqual(ImportBindingTag.synthetic, got.tag)?;
    std.testing.expectEqual(@as(u32, 0), got.synthetic_id)?;
    std.testing.expectEqual(@as(usize, 1), prog.synthetic_exports_list.items.len)?;
    const expected = SyntheticExport{ module_ref: ModuleRef.fileRef(c_id), name: "x", is_known_member: true, is_replaceable: false };
    std.testing.expect(prog.synthetic_exports_list.items[0].eql(expected))?;
}

pub fn testImportedNameOfCommonJsModuleMustExist()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import * as ns from './c.cjs'; import { x } from './c.cjs'; console.log(ns.x, x);")?;
    const c_id = prog.addFile("c.cjs", "exports.x = 1;")?;
    const syn_id = prog.addSynthetic(ModuleRef.fileRef(c_id), "x", false, false)?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "x", binding: ImportBinding.syntheticOf(syn_id) })?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "x", binding: ImportBinding.syntheticOf(syn_id) })?;

    const id = prog.syntheticId("main.js", "x");
    std.testing.expect(prog.memberBinding("main.js", "x").?.eql(ImportBinding.syntheticOf(id)))?;
    std.testing.expect(!prog.synthetic_exports_list.items[id].is_known_member)?;
}

pub fn testHostValueMemberGetsASyntheticExport()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import * as ns from 'bun:only-the-host-has-it'; console.log(ns.x);")?;
    const ext = ModuleRef.externalRef(main_id, "bun:only-the-host-has-it");
    const syn_id = prog.addSynthetic(ext, "x", true, false)?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "x", binding: ImportBinding.syntheticOf(syn_id) })?;

    const got = prog.memberBinding("main.js", "x").?;
    std.testing.expectEqual(ImportBindingTag.synthetic, got.tag)?;
    std.testing.expect(prog.synthetic_exports_list.items[got.synthetic_id].module_ref.eql(ext))?;
}

pub fn testDataModuleMemberIsVariable()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import * as data from './data.json'; console.log(data.x, data.missing);")?;
    const data_id = prog.addFile("data.json", "{ \"x\": 1 }")?;
    const sym = Sym{ file_id: data_id, sym_name: "x" };
    prog.exports_list.append(ExportEntry{
        file_id: data_id,
        name: "x",
        binding: ExportBinding{ tag: .variable, sym: sym, synthetic_id: 0, module_ref: ModuleRef.fileRef(data_id), phase: .evaluation, name: "" },
    })?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "x", binding: ImportBinding.variableOf(sym) })?;

    const entry = prog.findExport("data.json", "x");
    std.testing.expectEqual(ExportLookupTag.found, entry.tag)?;
    std.testing.expectEqual(@as(usize, 1), prog.countMemberBindings("main.js"))?;
    std.testing.expect(prog.memberBinding("main.js", "x").?.eql(ImportBinding.variableOf(sym)))?;
    std.testing.expectEqual(@as(usize, 0), prog.errors_list.items.len)?;
}

pub fn testAnyOtherAccessIsLeftToNamespaceObject()! {
    const sources: [7][]const u8 = [
        "import * as ns from './es.js'; console.log(ns.missing);",
        "import defer * as ns from './es.js'; console.log(ns.x);",
        "import * as ns from './es.js'; ns.x = 1; ns.x += 1; ns.x++; for (ns.x of []);",
        "import * as ns from './es.js'; delete ns.x;",
        "import * as ns from './es.js'; if (false) console.log(ns.x);",
        "import * as ns from './es.js'; export const read = (ns) => ns.x;",
        "import * as ns from './es.js'; const alias = ns; console.log(alias.x);",
    ];
    for (src of sources) {
        let prog = BoundProgram.init();
        defer prog.~init();
        * = prog.addFile("main.js", src)?;
        * = prog.addFile("es.js", "export const x = 1;")?;
        std.testing.expectEqual(@as(usize, 0), prog.countMemberBindings("main.js"))?;
        std.testing.expectEqual(@as(usize, 0), prog.errors_list.items.len)?;
        std.testing.expectEqual(@as(usize, 0), prog.countRequired("main.js"))?;
    }
}

pub fn testStoreThroughTypeAssertionIsNotBound()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    * = prog.addFile("main.ts", "import * as ns from './es.ts'; (ns.x as number) = 1; (ns as any).x = 2;")?;
    * = prog.addFile("es.ts", "export const x = 1;")?;
    std.testing.expectEqual(@as(usize, 0), prog.countMemberBindings("main.ts"))?;
    std.testing.expectEqual(@as(usize, 0), prog.errors_list.items.len)?;
}

pub fn testAmbiguousStarNameIsNotBound()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    * = prog.addFile("main.js", "import * as compared from './compared.js'; import * as ambiguous from './ambiguous.js';")?;
    * = prog.addFile("compared.js", "export * from './es.js'; export * from './c.cjs';")?;
    * = prog.addFile("ambiguous.js", "export * from './es.js'; export * from './other.js';")?;
    * = prog.addFile("es.js", "export const x = 1;")?;
    * = prog.addFile("other.js", "export const x = 2;")?;
    * = prog.addFile("c.cjs", "exports.x = 3;")?;
    std.testing.expectEqual(@as(usize, 0), prog.countMemberBindings("main.js"))?;
    std.testing.expectEqual(@as(usize, 0), prog.errors_list.items.len)?;
}

pub fn testEsModuleMarkerIsNotBound()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    * = prog.addFile("main.js", "import * as ns from './marked.js'; console.log(ns.__esModule);")?;
    * = prog.addFile("marked.js", "export const __esModule = true;")?;
    std.testing.expectEqual(@as(usize, 0), prog.countMemberBindings("main.js"))?;
}

pub fn testMemberOfUncompiledCodeIsNotBound()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    * = prog.addFile("main.js", "import * as ns from 'https://example.com/z.js'; console.log(ns.z);")?;
    std.testing.expectEqual(@as(usize, 0), prog.countMemberBindings("main.js"))?;
}

pub fn testGetterThatIsNotEnumerableIsHiddenFromNamespace()! {
    const cases: [2][]const u8 = [
        "var inner_1 = require('./inner.cjs'); Object.defineProperty(exports, 'x', { get: function () { return inner_1.x; } });",
        "var inner_1 = require('./inner.cjs'); Object.defineProperty(exports, 'x', { enumerable: true, get: function () { return inner_1.x; } });",
    ];
    const listed: [2]bool = [false, true];
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        let prog = BoundProgram.init();
        defer prog.~init();
        const main_id = prog.addFile("main.mjs", "import * as ns from './outer.cjs'; console.log(ns.x);")?;
        const outer_id = prog.addFile("outer.cjs", cases[i])?;
        * = prog.addFile("inner.cjs", "exports.x = 1;")?;
        if (listed[i]) {
            const syn = prog.addSynthetic(ModuleRef.fileRef(outer_id), "x", true, false)?;
            prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "x", binding: ImportBinding.syntheticOf(syn) })?;
        }
        std.testing.expectEqual(listed[i], prog.memberBinding("main.mjs", "x") != null)?;
        std.testing.expectEqual(@as(usize, 0), prog.errors_list.items.len)?;
    }
}

pub fn testMemberOfBunModuleIsTheNamedImport()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import * as fs from 'node:fs'; import defaultExport, { readFileSync } from 'node:fs';")?;
    const fs_mod = ModuleRef.runtimeRef(.node_fs);
    const fs_ns = ImportBinding.namespaceOfRef(fs_mod, .evaluation);
    const syn = prog.addSynthetic(fs_mod, "readFileSync", true, false)?;
    const rfs = ImportBinding.capturedOf(.node_fs_read_file_sync, syn);
    const def_exp = ImportBinding.builtinOf(namespaceOf(.node_fs));

    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "fs", binding: fs_ns })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "readFileSync", binding: rfs })?;
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "defaultExport", binding: def_exp })?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "readFileSync", binding: rfs })?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "default", binding: def_exp })?;

    std.testing.expect(prog.binding("main.js", "fs").eql(fs_ns))?;
    std.testing.expect(prog.memberBinding("main.js", "readFileSync").?.eql(prog.binding("main.js", "readFileSync")))?;
    std.testing.expect(prog.memberBinding("main.js", "default").?.eql(def_exp))?;
    std.testing.expect(prog.binding("main.js", "defaultExport").eql(def_exp))?;
    std.testing.expectEqual(@as(usize, 0), prog.errors_list.items.len)?;
}

pub fn testDefaultOfBunModuleIsOwnDefaultThatItsObjectHadAtLoad()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import * as sqlite from 'bun:sqlite'; import Database from 'bun:sqlite';")?;
    const sq_mod = ModuleRef.runtimeRef(.bun_sqlite);
    const syn = prog.addSynthetic(sq_mod, "default", true, false)?;
    const own_def = ImportBinding.capturedOf(.bun_sqlite_default, syn);
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "Database", binding: own_def })?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "default", binding: own_def })?;

    std.testing.expect(prog.memberBinding("main.js", "default").?.eql(prog.capturedExport(.bun_sqlite, "default")))?;
    std.testing.expect(prog.binding("main.js", "Database").eql(own_def))?;
}

pub fn testDefaultOfBunModuleIsItsObjectWhereObjectHasADefaultToo()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import * as namespace from 'abort-controller'; import Controller from 'abort-controller';")?;
    const def_exp = ImportBinding.builtinOf(namespaceOf(.abort_controller));
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "Controller", binding: def_exp })?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "default", binding: def_exp })?;

    std.testing.expect(prog.memberBinding("main.js", "default").?.eql(def_exp))?;
    std.testing.expect(prog.binding("main.js", "Controller").eql(def_exp))?;
}

pub fn testDefaultThatOnlyNamespaceHoldsIsCaptured()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import * as namespace from 'utf-8-validate'; import validate from 'utf-8-validate';")?;
    const u8_mod = ModuleRef.runtimeRef(.utf8_validate);
    const syn = prog.addSynthetic(u8_mod, "default", false, false)?;
    const cap = ImportBinding.syntheticOf(syn);
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "validate", binding: cap })?;
    prog.member_bindings_list.append(MemberBindingEntry{ file_id: main_id, name: "default", binding: cap })?;

    const got = prog.binding("main.js", "validate");
    std.testing.expectEqual(ImportBindingTag.synthetic, got.tag)?;
    std.testing.expect(prog.memberBinding("main.js", "default").?.eql(cap))?;
    std.testing.expect(prog.synthetic_exports_list.items[got.synthetic_id].module_ref.eql(u8_mod))?;
}

pub fn testMissingMemberOfBunModuleIsUnboundAndNoError()! {
    std.testing.expect((moduleFlags(.node_buffer) & ModuleFlags.LISTS_ALL_EXPORTS) != 0)?;
    let prog = BoundProgram.init();
    defer prog.~init();
    * = prog.addFile("main.js", "import * as buffer from 'node:buffer'; console.log(buffer.nope);")?;
    std.testing.expectEqual(@as(usize, 0), prog.countMemberBindings("main.js"))?;
    std.testing.expectEqual(@as(usize, 0), prog.errors_list.items.len)?;
}

pub fn testDeferredNamespaceOfBunModuleIsNotBound()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.js", "import defer * as fs from 'node:fs'; console.log(fs.readFileSync);")?;
    const def_ns = ImportBinding.namespaceOfRef(ModuleRef.runtimeRef(.node_fs), .defer_phase);
    prog.bindings.append(BindingEntry{ file_id: main_id, local_name: "fs", binding: def_ns })?;

    std.testing.expect(prog.binding("main.js", "fs").eql(def_ns))?;
    std.testing.expectEqual(@as(usize, 0), prog.countMemberBindings("main.js"))?;
}

pub fn testMembersOfHolderAreNamesOfModuleItRequires()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.cjs", "const held = require('./c.cjs'); console.log(held.x, held['y']);")?;
    const c_id = prog.addFile("c.cjs", "exports.x = 1; exports.y = 2;")?;
    const c_mod = ModuleRef.fileRef(c_id);
    const x_syn = prog.addSynthetic(c_mod, "x", true, false)?;
    const y_syn = prog.addSynthetic(c_mod, "y", true, false)?;
    prog.holders_list.append(HolderRecord{ file_id: main_id, name: "held", view: View{ module_ref: c_mod }, is_needed_as_value: false, call_id: 1 })?;
    prog.members_list.append(MemberEntry{ file_id: main_id, name: "x", member: Member{ tag: .variable_mem, synthetic_id: x_syn, sym: Sym{ file_id: 0, sym_name: "" } } })?;
    prog.members_list.append(MemberEntry{ file_id: main_id, name: "y", member: Member{ tag: .variable_mem, synthetic_id: y_syn, sym: Sym{ file_id: 0, sym_name: "" } } })?;

    std.testing.expect(prog.holderOf("main.cjs", "held").?.eql(View{ module_ref: c_mod }))?;
    std.testing.expect(!prog.isSiteReadAsValue(1))?;
    std.testing.expectEqual(x_syn, prog.memberOf("main.cjs", "x").?.synthetic_id)?;
    std.testing.expectEqual(y_syn, prog.memberOf("main.cjs", "y").?.synthetic_id)?;
    std.testing.expectEqual(@as(usize, 0), prog.countMemberBindings("main.cjs"))?;
}

pub fn testHolderUsedAsValueHoldsExportsObject()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.cjs", "const held = require('./c.cjs'); console.log(held.x, held);")?;
    const c_id = prog.addFile("c.cjs", "exports.x = 1;")?;
    prog.holders_list.append(HolderRecord{ file_id: main_id, name: "held", view: null, is_needed_as_value: true, call_id: 2 })?;
    prog.read_as_value_calls.append(2)?;
    prog.value_shaped_files.append(c_id)?;
    prog.members_list.append(MemberEntry{ file_id: main_id, name: "x", member: Member{ tag: .on_object, synthetic_id: 0, sym: Sym{ file_id: 0, sym_name: "" } } })?;

    std.testing.expectEqual(@as(usize, 1), prog.holders_list.items.len)?;
    std.testing.expect(prog.holders_list.items[0].is_needed_as_value)?;
    std.testing.expect(prog.holderOf("main.cjs", "held") == null)?;
    std.testing.expect(prog.isSiteReadAsValue(2))?;
    std.testing.expectEqual(Shape.value_shape, prog.shapeOf("c.cjs"))?;
    std.testing.expectEqual(MemberTag.on_object, prog.memberOf("main.cjs", "x").?.tag)?;
}

pub fn testMemberOfWhatExportHelperFillsIsBindingBehindItsGetter()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    const main_id = prog.addFile("main.cjs", FILLED_BY_AN_EXPORT_HELPER)?;
    const add_sym = Sym{ file_id: main_id, sym_name: "add" };
    prog.members_list.append(MemberEntry{ file_id: main_id, name: "add", member: Member{ tag: .binding_mem, synthetic_id: 0, sym: add_sym } })?;

    const got = prog.memberOf("main.cjs", "add").?;
    std.testing.expectEqual(MemberTag.binding_mem, got.tag)?;
    std.testing.expect(got.sym.eql(add_sym))?;
    const skipped: [4][]const u8 = ["early", "odd", "twice", "none"];
    for (n of skipped) {
        std.testing.expect(prog.memberOf("main.cjs", n) == null)?;
    }
}

pub fn testMemberThatMayBeDefinedAgainIsBindingWhereObjectGoesNowhere()! {
    const rests: [10][]const u8 = [
        "",
        "var { add: taken } = lib_exports; console.log(taken);",
        "console.log(lib_exports);",
        "const { ...rest } = lib_exports;",
        "lib_exports.other = 1;",
        "delete lib_exports.other;",
        "lib_exports.hasOwnProperty('add');",
        "export { lib_exports };",
        "console.log({ ...lib_exports });",
        "console.log({ ...lib_exports }, lib_exports);",
    ];
    const bound_flags: [10]bool = [true, false, false, false, false, false, false, false, true, false];
    let i: usize = 0;
    while (i < rests.len) : (i += 1) {
        let prog = BoundProgram.init();
        defer prog.~init();
        const main_id = prog.addFile("main.mjs", FILLED_BY_THE_EXPORT_HELPER_OF_BUN)?;
        if (bound_flags[i]) {
            prog.members_list.append(MemberEntry{
                file_id: main_id,
                name: "add",
                member: Member{ tag: .binding_mem, synthetic_id: 0, sym: Sym{ file_id: main_id, sym_name: "add" } },
            })?;
        }
        std.testing.expectEqual(bound_flags[i], prog.memberOf("main.mjs", "add") != null)?;
    }
}

pub fn testMemberOfWhatExportHelperFillsStaysGetterBesideAnEnum()! {
    const bound_flags: [2]bool = [true, false];
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        let prog = BoundProgram.init();
        defer prog.~init();
        const main_id = prog.addFile("main.ts", FILLED_BY_AN_EXPORT_HELPER)?;
        if (bound_flags[i]) {
            prog.members_list.append(MemberEntry{
                file_id: main_id,
                name: "add",
                member: Member{ tag: .binding_mem, synthetic_id: 0, sym: Sym{ file_id: main_id, sym_name: "add" } },
            })?;
        }
        std.testing.expectEqual(bound_flags[i], prog.memberOf("main.ts", "add") != null)?;
    }
}

pub fn testImportHelperOfTypescriptLeavesHolderOnlyWhereModuleHasMarker()! {
    {
        let prog = BoundProgram.init();
        defer prog.~init();
        const main_id = prog.addFile("main.cjs", TYPESCRIPT_IMPORT_HELPERS)?;
        const c_id = prog.addFile("c.cjs", "Object.defineProperty(exports, '__esModule', { value: true }); exports.x = 1;")?;
        const c_mod = ModuleRef.fileRef(c_id);
        const x_syn = prog.addSynthetic(c_mod, "x", true, false)?;
        prog.holders_list.append(HolderRecord{ file_id: main_id, name: "held", view: View{ module_ref: c_mod }, is_needed_as_value: false, call_id: 5 })?;
        prog.members_list.append(MemberEntry{ file_id: main_id, name: "x", member: Member{ tag: .variable_mem, synthetic_id: x_syn, sym: Sym{ file_id: 0, sym_name: "" } } })?;

        std.testing.expect(prog.holderOf("main.cjs", "held").?.eql(View{ module_ref: c_mod }))?;
        std.testing.expectEqual(@as(u32, 5), prog.callOfHolder("main.cjs", "held").?)?;
        std.testing.expect(!prog.isSiteReadAsValue(5))?;
        std.testing.expectEqual(x_syn, prog.memberOf("main.cjs", "x").?.synthetic_id)?;
    }
    {
        let prog = BoundProgram.init();
        defer prog.~init();
        * = prog.addFile("main.cjs", TYPESCRIPT_IMPORT_HELPERS)?;
        const c_id = prog.addFile("c.cjs", "exports.x = 1;")?;
        prog.read_as_value_calls.append(6)?;
        prog.value_shaped_files.append(c_id)?;

        std.testing.expect(prog.holderOf("main.cjs", "held") == null)?;
        std.testing.expect(prog.memberOf("main.cjs", "x") == null)?;
        std.testing.expect(prog.isSiteReadAsValue(6))?;
        std.testing.expectEqual(Shape.value_shape, prog.shapeOf("c.cjs"))?;
    }
}

pub fn testSpyOnNameOfModuleReplacesThatExportAlone()! {
    const sources: [2][]const u8 = [
        "import * as ns from './es.js'; spyOn(ns, 'x');",
        "const held = require('./es.js'); spyOn(held, 'x');",
    ];
    for (src of sources) {
        let prog = BoundProgram.init();
        defer prog.~init();
        * = prog.addFile("main.test.js", src)?;
        const es_id = prog.addFile("es.js", TWO_FUNCTIONS)?;
        prog.replaceable_vars.append(ReplaceableVar{ file_id: es_id, name: "x" })?;
        std.testing.expect(prog.isVariableReplaceable("es.js", "x"))?;
        std.testing.expect(!prog.isVariableReplaceable("es.js", "y"))?;
    }
    {
        let prog = BoundProgram.init();
        defer prog.~init();
        * = prog.addFile("main.test.js", "import * as ns from './es.js'; function spyOn() {} spyOn(ns, 'x');")?;
        * = prog.addFile("es.js", TWO_FUNCTIONS)?;
        std.testing.expect(!prog.isVariableReplaceable("es.js", "x"))?;
    }
}

pub fn testDefaultOfCommonJsFileIsItsCopyWhereSpyMayReachItThroughNamespace()! {
    const reached: [5][]const u8 = [
        "import * as ns from './c.cjs'; spyOn(ns, 'default');",
        "import * as ns from './c.cjs'; for (const name in ns) spyOn(ns, name);",
        "import * as handed from './barrel.js'; spyOn(handed, 'renamed');",
        "const ns = await import('./c.cjs'); spyOn(ns, 'default');",
        "import * as ns from './c.cjs'; const box = { ns }; spyOn(box.ns, ['de', 'fault'].join(''));",
    ];
    for (text of reached) {
        let prog = BoundProgram.init();
        defer prog.~init();
        * = prog.addFile("main.test.js", text)?;
        const user_id = prog.addFile("user.js", "import d from './c.cjs'; export const use = () => d.x();")?;
        const c_id = prog.addFile("c.cjs", "module.exports = { x() { return 1; } };")?;
        * = prog.addFile("barrel.js", "export { default as renamed } from './c.cjs';")?;
        * = prog.addFile("other.cjs", "module.exports = { y() { return 2; } };")?;

        const syn = prog.addSynthetic(ModuleRef.fileRef(c_id), "default", false, true)?;
        prog.bindings.append(BindingEntry{ file_id: user_id, local_name: "d", binding: ImportBinding.syntheticOf(syn) })?;
        const se = prog.syntheticExport("user.js", "d");
        std.testing.expect(se.module_ref.eql(prog.moduleOf("c.cjs")))?;
        std.testing.expect(se.is_replaceable)?;
    }

    const left_alone: [4][]const u8 = [
        "",
        "const box = { ping() {} }; spyOn(box, ['pi', 'ng'].join(''));",
        "import * as ns from './other.cjs'; spyOn(ns, 'default');",
        "const held = require('./c.cjs'); const box = { ping() {} }; spyOn(box, held.x());",
    ];
    for (text of left_alone) {
        let prog = BoundProgram.init();
        defer prog.~init();
        * = prog.addFile("main.test.js", text)?;
        const user_id = prog.addFile("user.js", "import d from './c.cjs'; export const use = () => d.x();")?;
        const c_id = prog.addFile("c.cjs", "module.exports = { x() { return 1; } };")?;
        const whole = ImportBinding.exportsOf(ModuleRef.fileRef(c_id));
        prog.bindings.append(BindingEntry{ file_id: user_id, local_name: "d", binding: whole })?;
        std.testing.expect(prog.binding("user.js", "d").eql(whole))?;
    }
}

pub fn testSpyOnNameThatLoaderFillsReplacesThatNameAlone()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    * = prog.addFile("main.test.js", "import { spyOn } from 'bun:test'; import * as ns from './c.cjs'; spyOn(ns, 'x');")?;
    const c_id = prog.addFile("c.cjs", "exports.x = () => 1; exports.y = () => 2;")?;
    * = prog.addSynthetic(ModuleRef.fileRef(c_id), "x", true, true)?;
    * = prog.addSynthetic(ModuleRef.fileRef(c_id), "y", true, false)?;

    std.testing.expect(prog.isSyntheticExportReplaceable("c.cjs", "x"))?;
    std.testing.expect(!prog.isSyntheticExportReplaceable("c.cjs", "y"))?;
}

pub fn testSpyUnderUnknownNameReplacesEveryExportOfModule()! {
    let prog = BoundProgram.init();
    defer prog.~init();
    * = prog.addFile("main.test.js", "import { spyOn } from 'bun:test'; spyOn(ns, String(Math.random()));")?;
    const es_id = prog.addFile("es.js", TWO_FUNCTIONS)?;
    const c_id = prog.addFile("c.cjs", "exports.x = () => 1;")?;
    * = prog.addFile("other.js", "export function z() {}")?;

    prog.replaceable_vars.append(ReplaceableVar{ file_id: es_id, name: "x" })?;
    prog.replaceable_vars.append(ReplaceableVar{ file_id: es_id, name: "y" })?;
    * = prog.addSynthetic(ModuleRef.fileRef(c_id), "x", true, true)?;

    std.testing.expect(prog.isVariableReplaceable("es.js", "x"))?;
    std.testing.expect(prog.isVariableReplaceable("es.js", "y"))?;
    std.testing.expect(prog.isSyntheticExportReplaceable("c.cjs", "x"))?;
    std.testing.expect(!prog.isVariableReplaceable("other.js", "z"))?;
}

pub fn testSpyOnUnknownObjectReachesNamespaceUsedAsValue()! {
    const uses: [3][]const u8 = [
        "watch(ns);",
        "const alias = ns; watch(alias);",
        "watch({ x() {} }); ns.x();",
    ];
    const used_flags: [3]bool = [true, true, false];
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        let prog = BoundProgram.init();
        defer prog.~init();
        * = prog.addFile("main.test.js", uses[i])?;
        * = prog.addFile("helper.js", "import { spyOn } from 'bun:test'; export function watch(object) { spyOn(object, 'x'); }")?;
        const es_id = prog.addFile("es.js", TWO_FUNCTIONS)?;
        if (used_flags[i]) {
            prog.replaceable_vars.append(ReplaceableVar{ file_id: es_id, name: "x" })?;
        }
        std.testing.expectEqual(used_flags[i], prog.isVariableReplaceable("es.js", "x"))?;
        std.testing.expect(!prog.isVariableReplaceable("es.js", "y"))?;
    }
}
