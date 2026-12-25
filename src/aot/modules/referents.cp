// Source: bun-v1.5.0 src/aot/modules/referents.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import builtins_table from "../builtins/table.cp";
import builtins_proto from "../builtins/prototype_operations.cp";
import load_proj from "../load/project.cp";
import mod_interop from "./interop.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const RuntimeModule = builtins_id.RuntimeModule;
pub const Platforms = builtins_id.Platforms;
pub const FileId = load_proj.FileId;
pub const ImportPhase = mod_interop.ImportPhase;
pub const RequireResult = mod_interop.RequireResult;
pub const Interop = mod_interop.Interop;

pub const Atom = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const FnId = u32;
pub const ClassId = u32;
pub const SymbolId = u32;
pub const PatId = u32;
pub const ParamId = u32;
pub const SyntheticExportId = u32;
pub const CallSiteId = u32;
pub const KNOWN_DEFAULT: Atom = 1;
pub const KNOWN_EXPORTS: Atom = 2;

pub struct Sym {
    file: FileId,
    id: SymbolId,
    fn eql(other: Sym): bool { return _.file == other.file && _.id == other.id; }
}

pub struct FunctionRef { file: FileId, function: FnId, }
pub struct ClassRef { file: FileId, class_id: ClassId, }
pub union(enum) ClassDeclaration { Class: ClassRef, Function: FunctionRef, }
pub struct InnerRef { file: FileId, callback: FnId, }
pub struct ExternalRef { importer: FileId, specifier: Atom, type_attribute: u8?, }
pub union(enum) ModuleRef {
    File: FileId,
    Inner: InnerRef,
    Facade: FileId,
    Check: FileId,
    Runtime: RuntimeModule,
    External: ExternalRef,
}

pub struct NamespaceBindingRef { module: ModuleRef, phase: ImportPhase, }
pub struct CapturedBuiltinRef { holder: BuiltinId, member: BuiltinId, }
pub union(enum) ImportBinding {
    Variable: Sym,
    Namespace: NamespaceBindingRef,
    Builtin: BuiltinId,
    CapturedBuiltin: CapturedBuiltinRef,
    Exports: ModuleRef,
    Synthetic: SyntheticExportId,
    Unknown: void,
}

pub struct SyntheticExportInfo { module: ModuleRef, name: Atom, }
pub struct IndirectExportRef { module: ModuleRef, name: Atom, }
pub union(enum) ExportBinding {
    Variable: Sym,
    Namespace: NamespaceBindingRef,
    Synthetic: SyntheticExportId,
    Indirect: IndirectExportRef,
}

pub union(enum) ExportLookup { Found: ExportBinding, Absent: void, Unknown: void, }
pub struct ExportOfCommonJsRef { file: FileId, name: Atom?, }
pub union(enum) LinkedBinding {
    Binding: Sym,
    Namespace: ModuleRef,
    Builtin: BuiltinId,
    ExportOfCommonJs: ExportOfCommonJsRef,
    Unknown: void,
}

pub union(enum) NamespaceReferent { Module: ModuleRef, Other: void, }
pub union(enum) StaticReferent {
    Builtin: BuiltinId,
    Class: ClassRef,
    Function: FunctionRef,
    Namespace: NamespaceReferent,
    Unknown: void,
}

pub struct ReferentResult { referent: StaticReferent, }
pub struct DefineFieldOp { object: u32, key: u32, value: u32, }
pub union(enum) PrototypeOp { DefineField: DefineFieldOp, CopyProperties: u32, Other: void, }
pub union(enum) NamedValue { Builtin: BuiltinId, Function: FunctionRef, PrototypeOperation: PrototypeOp, }
pub union(enum) LoadedValue { InnerExports: InnerRef, Namespace: ModuleRef, DefaultExport: FileId, ModuleExports: FileId, }
pub enum CommonJsVariable: u8 { Module = 0, Exports = 1, Require = 2, }
pub union(enum) Binding {
    Symbol: SymbolId,
    CommonJs: CommonJsVariable,
    Arguments: void,
    Free: void,
    fn isCommonJsModule(): bool {
        return switch (_) { .CommonJs v => v == .Module, .Symbol, .Arguments, .Free => false, };
    }
}

pub union(enum) BindingInitializer { Function: FnId, Expression: ExprId, Other: void, }
pub union(enum) Decl { Param: PatId, Other: void, }
pub union(enum) PatParent { Param: ParamId, Other: void, }
pub struct CommaPair { left: ExprId, right: ExprId, }
pub struct AssignInfo { is_plain: bool, target: ExprId, value: ExprId, }
pub union(enum) ExprKindView { Ident: Atom, Comma: CommaPair, Assign: AssignInfo, Call: CallSiteId, Other: void, }
pub struct MemberKeyName { object: ExprId, name: Atom, }
pub union(enum) StmtKindView { Expr: ExprId, Other: void, }
pub enum HelperKind: u8 { PublicField = 0, ImportDefault = 1, ImportStar = 2, ToEsModule = 3, Other = 4, }
pub union(enum) ResolvedBuiltin {
    Builtin: BuiltinId,
    IntrinsicBuiltin: BuiltinId,
    IntrinsicCall: void,
    IntrinsicApply: void,
    IntrinsicPrivateGlobal: void,
    Other: void,
}

pub union(enum) SiteAnswer { Module: ModuleRef, Other: void, }
pub enum ImportSiteKindTag: u8 { Require = 0, ImportMetaRequire = 1, GetBuiltinModule = 2, Other = 3, }
pub struct InnerCallbackInfo { exports_parameter: SymbolId?, exports_variable: SymbolId?, }
pub union(enum) ForwardedName { Binding: Sym, ExportFile: ExportOfCommonJsRef, ExportOther: void, }
pub struct MemberStoresRef { handle: *!, }
pub struct FilesView {
    ctx: *!?,
    body_stmts_fn: *const fn (*!?, FileId): []const StmtId,
    stmt_kind_fn: *const fn (*!?, FileId, StmtId): StmtKindView,
    expr_kind_fn: *const fn (*!?, FileId, ExprId): ExprKindView,
    skip_type_assertions_fn: *const fn (*!?, FileId, ExprId): ExprId,
    member_key_name_fn: *const fn (*!?, FileId, ExprId): MemberKeyName?,
    has_member_key_fn: *const fn (*!?, FileId, ExprId): bool,
    binding_fn: *const fn (*!?, FileId, ExprId): Binding,
    binding_init_fn: *const fn (*!?, FileId, SymbolId): BindingInitializer,
    is_stable_binding_fn: *const fn (*!?, FileId, SymbolId): bool,
    symbol_decls_fn: *const fn (*!?, FileId, SymbolId): []const Decl,
    pat_parent_fn: *const fn (*!?, FileId, PatId): PatParent,
    param_fn_fn: *const fn (*!?, FileId, ParamId): FnId,
    call_callee_fn: *const fn (*!?, FileId, CallSiteId): ExprId,
    call_first_arg_fn: *const fn (*!?, FileId, CallSiteId): ExprId?,
    resolved_builtin_fn: *const fn (*!?, FileId, ExprId): ResolvedBuiltin?,
    import_site_kind_of_call_fn: *const fn (*!?, FileId, ExprId): ImportSiteKindTag?,
    is_linked_by_bundler_fn: *const fn (*!?, FileId, ExprId): bool,
    is_dead_expr_fn: *const fn (*!?, FileId, ExprId): bool,
    atom_bytes_fn: *const fn (*!?, Atom): []const u8,
    static_referent_fn: *const fn (*!?, *const LinkedProject, FileId, ExprId): ReferentResult,
    export_referent_fn: *const fn (*!?, *const LinkedProject, FileId, Atom, Atom?): ReferentResult,
    named_value_of_fn: *const fn (*!?, StaticReferent): NamedValue?,
    fn bodyStmts(file: FileId): []const StmtId { return _.body_stmts_fn(_.ctx, file); }
    fn stmtKind(file: FileId, stmt: StmtId): StmtKindView { return _.stmt_kind_fn(_.ctx, file, stmt); }
    fn exprKind(file: FileId, expr: ExprId): ExprKindView { return _.expr_kind_fn(_.ctx, file, expr); }
    fn skipTypeAssertions(file: FileId, expr: ExprId): ExprId { return _.skip_type_assertions_fn(_.ctx, file, expr); }
    fn memberKeyName(file: FileId, expr: ExprId): MemberKeyName? { return _.member_key_name_fn(_.ctx, file, expr); }
    fn hasMemberKey(file: FileId, expr: ExprId): bool { return _.has_member_key_fn(_.ctx, file, expr); }
    fn binding(file: FileId, expr: ExprId): Binding { return _.binding_fn(_.ctx, file, expr); }
    fn bindingInitializer(file: FileId, sym: SymbolId): BindingInitializer { return _.binding_init_fn(_.ctx, file, sym); }
    fn isStableBinding(file: FileId, sym: SymbolId): bool { return _.is_stable_binding_fn(_.ctx, file, sym); }
}

pub struct GraphView {
    ctx: *!?,
    import_binding_fn: *const fn (*!?, FileId, SymbolId): ImportBinding,
    synthetic_export_fn: *const fn (*!?, SyntheticExportId): SyntheticExportInfo,
    find_export_fn: *const fn (*!?, ModuleRef, Atom): ExportLookup,
    inner_export_fn: *const fn (*!?, FileId, FnId, Atom?): ExprId?,
    wrapped_file_has_any_fn: *const fn (*!?, FileId): bool,
    wrapped_of_callback_fn: *const fn (*!?, FileId, FnId): InnerCallbackInfo?,
    wrapped_body_of_call_fn: *const fn (*!?, FileId, ExprId): FnId?,
    find_site_answer_fn: *const fn (*!?, FileId, ExprId): SiteAnswer?,
    interop_fn: *const fn (*!?, ModuleRef): Interop,
    has_forms_require_checks_first_fn: *const fn (*!?, ModuleRef): bool,
    forwarded_export_fn: *const fn (*!?, ModuleRef, Atom): ForwardedName?,
    commonjs_name_sources_fn: *const fn (*!?, ModuleRef): []const ModuleRef,
    member_stores_fn: *const fn (*!?, *const LinkedProject, FileId): MemberStoresRef?,
}

pub struct BuiltinNamesView {
    ctx: *!?,
    get_fn: *const fn (*!?, Atom): u32?,
    get_private_fn: *const fn (*!?, Atom): u32?,
    atom_of_fn: *const fn (*!?, u32): Atom?,
    find_module_export_fn: *const fn (*!?, RuntimeModule, Atom, Platforms): BuiltinId?,
    own_member_fn: *const fn (*!?, BuiltinId, u32): BuiltinId?,
    member_fn: *const fn (*!?, BuiltinId, u32): BuiltinId?,
    module_by_specifier_fn: *const fn (*!?, []const u8): RuntimeModule?,
}

pub struct HelpersView {
    ctx: *!?,
    is_public_field_fn: *const fn (*!?, FileId, FnId, FileId, ExprId): bool,
    resolve_callee_helper_fn: *const fn (*!?, FileId, ExprId): HelperKind?,
}

pub struct MixinClassesView {
    ctx: *!?,
    only_class_passed_fn: *const fn (*!?, FunctionRef, u32): ClassDeclaration?,
}

pub struct LibrarySourcesView {
    ctx: *!?,
    runtime_module_file_fn: *const fn (*!?, RuntimeModule): FileId?,
}

pub fn namespaceBinding(module: ModuleRef, phase: ImportPhase): LinkedBinding {
    return switch (phase) {
        .Evaluation => LinkedBinding{ Namespace: module },
        .Defer => LinkedBinding{ Unknown: {} },
    };
}

pub fn findModuleOfObject(object: BuiltinId): RuntimeModule? {
    const entry = builtins_table.entry(object);
    const mod_opt = entry.module;
    if (module := mod_opt) {
        const module_object = builtins_table.canonicalId(builtins_table.namespaceOf(module));
        if (module_object == builtins_table.canonicalId(object)) return module;
    }
    return null;
}

pub fn findNameStoredAsModuleExports(files: *const FilesView, file: FileId): SymbolId? {
    let stored: SymbolId? = null;
    const stmts = files.bodyStmts(file);
    for (statement of stmts) {
        const expr_opt: ExprId? = switch (files.stmtKind(file, statement)) { .Expr e => e, .Other => null, };
        let rest: ExprId = expr_opt ?? continue;
        while (true) {
            const skipped = files.skipTypeAssertions(file, rest);
            let earlier: ExprId? = null;
            let last: ExprId = rest;
            switch (files.exprKind(file, skipped)) {
                .Comma pair => { earlier = pair.left; last = pair.right; },
                .Ident, .Assign, .Call, .Other => {},
            }
            const last_skipped = files.skipTypeAssertions(file, last);
            switch (files.exprKind(file, last_skipped)) {
                .Assign assign => {
                    if (assign.is_plain) {
                        if (mk := files.memberKeyName(file, assign.target)) {
                            if (mk.name == KNOWN_EXPORTS && files.binding(file, mk.object).isCommonJsModule()) {
                                const val_skipped = files.skipTypeAssertions(file, assign.value);
                                const sym_opt: SymbolId? = switch (files.binding(file, val_skipped)) {
                                    .Symbol s => s,
                                    .CommonJs, .Arguments, .Free => null,
                                };
                                if (sym := sym_opt) {
                                    if (stored != null) return null;
                                    stored = sym;
                                } else { return null; }
                            }
                        }
                    }
                },
                .Ident, .Comma, .Call, .Other => {},
            }
            if (prev := earlier) {
                rest = prev;
            } else { break; }
        }
    }
    return stored;
}

pub struct Library {
    project: *const LinkedProject,
    sources: *const LibrarySourcesView,
    fn findDeclaration(module: RuntimeModule, member: Atom?): ClassDeclaration? {
        if (builtins_table.isEsModule(module)) return null;
        const file_opt = _.sources.runtime_module_file_fn(_.sources.ctx, module);
        const file = file_opt ?? return null;
        const res = _.project.files.export_referent_fn(_.project.files.ctx, _.project, file, KNOWN_DEFAULT, member);
        return switch (res.referent) {
            .Class c => ClassDeclaration{ Class: c },
            .Function f => ClassDeclaration{ Function: f },
            .Builtin, .Namespace, .Unknown => null,
        };
    }
    fn findDeclarationOfBuiltin(builtin: BuiltinId, names: *const BuiltinNamesView): ClassDeclaration? {
        const canon = builtins_table.canonicalId(builtin);
        if (module := findModuleOfObject(canon)) { return _.findDeclaration(module, null); }
        const entry = builtins_table.entry(canon);
        const holder = entry.holder ?? return null;
        const module = (findModuleOfObject(holder)) ?? return null;
        const atom = (names.atom_of_fn(names.ctx, entry.name)) ?? return null;
        return _.findDeclaration(module, atom);
    }
}

pub struct LinkedProject {
    files: *const FilesView,
    graph: *const GraphView,
    builtin_names: *const BuiltinNamesView,
    platform: Platforms,
    library: (*const Library)?,
    known_helpers: (*const HelpersView)?,
    may_replace_evaluators: bool,
    classes_passed_to_mixins: (*const MixinClassesView)?,
    fn findFunctionExportedWhole(file: FileId, expression: ExprId): FunctionRef? {
        const skipped = _.files.skipTypeAssertions(file, expression);
        const import_sym: SymbolId = switch (_.files.binding(file, skipped)) {
            .Symbol s => s,
            .CommonJs, .Arguments, .Free => return null,
        };
        const module_opt: ModuleRef? = switch (_.graph.import_binding_fn(_.graph.ctx, file, import_sym)) {
            .Exports m => m,
            .Synthetic exp_id => {
                const exp = _.graph.synthetic_export_fn(_.graph.ctx, exp_id);
                if (exp.name == KNOWN_DEFAULT) exp.module else null
            },
            .Variable, .Namespace, .Builtin, .CapturedBuiltin, .Unknown => null,
        };
        const module_ref = module_opt ?? return null;
        const mod_file: FileId = switch (module_ref) { .File f => f, .Inner, .Facade, .Check, .Runtime, .External => return null, };
        const stored_opt = findNameStoredAsModuleExports(_.files, mod_file);
        const stored = stored_opt ?? return null;
        return switch (_.files.bindingInitializer(mod_file, stored)) {
            .Function func => if (_.files.isStableBinding(mod_file, stored))
                FunctionRef{ file: mod_file, function: func }
            else
                null,
            .Expression, .Other => null,
        };
    }
    fn isPublicFieldHelper(file: FileId, callee: ExprId, function: FunctionRef): bool {
        const helpers = _.known_helpers ?? return false;
        return helpers.is_public_field_fn(helpers.ctx, function.file, function.function, file, callee);
    }
    fn findPrivateGlobal(file: FileId, reference: ExprId): BuiltinId? {
        const spelling: Atom = switch (_.files.exprKind(file, reference)) { .Ident a => a, .Comma, .Assign, .Call, .Other => return null, };
        const name_id = (_.builtin_names.get_private_fn(_.builtin_names.ctx, spelling)) ?? return null;
        const global = (_.builtin_names.own_member_fn(_.builtin_names.ctx, .PrivateGlobals, name_id)) ?? return null;
        if (builtins_table.existsOn(global, _.platform)) return global;
        return null;
    }
    fn builtinOfResolved(file: FileId, expr: ExprId, resolved: ResolvedBuiltin): BuiltinId? {
        return switch (resolved) {
            .Builtin id => id,
            .IntrinsicBuiltin id => id,
            .IntrinsicCall => if (_.files.hasMemberKey(file, expr)) .FunctionPrototypeCall else null,
            .IntrinsicApply => if (_.files.hasMemberKey(file, expr)) .FunctionPrototypeApply else null,
            .IntrinsicPrivateGlobal => _.findPrivateGlobal(file, expr),
            .Other => null,
        };
    }
    fn runtimeModuleExport(module: RuntimeModule, name: Atom): LinkedBinding {
        if (builtins_table.isEsModule(module)) return LinkedBinding{ Unknown: {} };
        const found = _.builtin_names.find_module_export_fn(_.builtin_names.ctx, module, name, _.platform);
        if (builtin := found) {
            return LinkedBinding{ Builtin: builtins_table.canonicalId(builtin) };
        }
        return LinkedBinding{ Unknown: {} };
    }
    fn findNamedValue(file: FileId, expression: ExprId): NamedValue? {
        const referent = _.files.static_referent_fn(_.files.ctx, &_, file, expression).referent;
        switch (referent) {
            .Function func => {
                if (_.isPublicFieldHelper(file, expression, func)) {
                    return NamedValue{
                        PrototypeOperation: PrototypeOp{
                            DefineField: DefineFieldOp{ object: 0, key: 1, value: 2 },
                        },
                    };
                }
            },
            .Builtin, .Class, .Namespace, .Unknown => {},
        }
        if (nv := _.files.named_value_of_fn(_.files.ctx, referent)) { return nv; }
        if (func := _.findFunctionExportedWhole(file, expression)) {
            return NamedValue{ Function: func };
        }
        return null;
    }
    fn findLibraryDeclaration(file: FileId, expression: ExprId): ClassDeclaration? {
        const lib = _.library ?? return null;
        const referent = _.files.static_referent_fn(_.files.ctx, &_, file, expression).referent;
        return switch (referent) {
            .Builtin b => lib.findDeclarationOfBuiltin(b, _.builtin_names),
            .Namespace ns => switch (ns) {
                .Module m => switch (m) {
                    .Runtime mod => lib.findDeclaration(mod, null),
                    .File, .Inner, .Facade, .Check, .External => null,
                },
                .Other => null,
            },
            .Class, .Function, .Unknown => null,
        };
    }
    fn findClassPassedToMixin(mixin: FunctionRef, index: u32): ClassDeclaration? {
        const mixins = _.classes_passed_to_mixins ?? return null;
        return mixins.only_class_passed_fn(mixins.ctx, mixin, index);
    }
    fn findLibraryExport(specifier: Atom, name: Atom): ClassDeclaration? {
        const bytes = _.files.atom_bytes_fn(_.files.ctx, specifier);
        const mod_opt = _.builtin_names.module_by_specifier_fn(_.builtin_names.ctx, bytes);
        const mod = mod_opt ?? return null;
        const lib = _.library ?? return null;
        return lib.findDeclaration(mod, name);
    }
    fn mayReplaceEvaluators(): bool { return _.may_replace_evaluators; }
    fn builtinOfExpression(file: FileId, expr: ExprId): BuiltinId? {
        const resolved = (_.files.resolved_builtin_fn(_.files.ctx, file, expr)) ?? return null;
        return _.builtinOfResolved(file, expr, resolved);
    }
    fn builtinMember(holder: BuiltinId, name: Atom): BuiltinId? {
        if (module := findModuleOfObject(holder)) {
            return switch (_.runtimeModuleExport(module, name)) {
                .Builtin member => member,
                .Binding, .Namespace, .ExportOfCommonJs, .Unknown => null,
            };
        }
        const name_id = (_.builtin_names.get_fn(_.builtin_names.ctx, name)) ?? return null;
        const member = (_.builtin_names.member_fn(_.builtin_names.ctx, holder, name_id)) ?? return null;
        if (builtins_table.existsOn(member, _.platform)) { return builtins_table.canonicalId(member); }
        return null;
    }
    fn linkedBinding(file: FileId, import_sym: SymbolId): LinkedBinding {
        return switch (_.graph.import_binding_fn(_.graph.ctx, file, import_sym)) {
            .Variable sym => LinkedBinding{ Binding: sym },
            .Namespace ns => namespaceBinding(ns.module, ns.phase),
            .Builtin b => LinkedBinding{ Builtin: builtins_table.canonicalId(b) },
            .CapturedBuiltin cb => LinkedBinding{ Builtin: builtins_table.canonicalId(cb.member) },
            .Exports m => switch (m) {
                .File f => LinkedBinding{ ExportOfCommonJs: ExportOfCommonJsRef{ file: f, name: null } },
                .Inner, .Facade, .Check, .Runtime, .External => LinkedBinding{ Unknown: {} },
            },
            .Synthetic exp_id => {
                const exp = _.graph.synthetic_export_fn(_.graph.ctx, exp_id);
                return switch (exp.module) {
                    .File f => LinkedBinding{ ExportOfCommonJs: ExportOfCommonJsRef{ file: f, name: exp.name } },
                    .Inner, .Facade, .Check, .Runtime, .External => LinkedBinding{ Unknown: {} },
                };
            },
            .Unknown => LinkedBinding{ Unknown: {} },
        };
    }
    fn moduleExport(module: ModuleRef, name: Atom): LinkedBinding {
        switch (module) {
            .Runtime mod => return _.runtimeModuleExport(mod, name),
            .File, .Inner, .Facade, .Check, .External => {},
        }
        return switch (_.graph.find_export_fn(_.graph.ctx, module, name)) {
            .Found eb => switch (eb) {
                .Variable sym => LinkedBinding{ Binding: sym },
                .Namespace ns => namespaceBinding(ns.module, ns.phase),
                .Synthetic, .Indirect => LinkedBinding{ Unknown: {} },
            },
            .Absent, .Unknown => LinkedBinding{ Unknown: {} },
        };
    }
    fn innerExport(file: FileId, body: FnId, name: Atom?): ExprId? { return _.graph.inner_export_fn(_.graph.ctx, file, body, name); }
    fn beginsWithInnerExports(file: FileId, variable: SymbolId): bool {
        if (!_.graph.wrapped_file_has_any_fn(_.graph.ctx, file)) return false;
        const decls = _.files.symbol_decls_fn(_.files.ctx, file, variable);
        if (decls.len != 1) return false;
        const pattern: PatId = switch (decls[0]) { .Param p => p, .Other => return false, };
        const parameter: ParamId = switch (_.files.pat_parent_fn(_.files.ctx, file, pattern)) { .Param p => p, .Other => return false, };
        const body = _.files.param_fn_fn(_.files.ctx, file, parameter);
        const inner = (_.graph.wrapped_of_callback_fn(_.graph.ctx, file, body)) ?? return false;
        const match_param = inner.exports_parameter != null && inner.exports_parameter.? == variable;
        const match_var = inner.exports_variable != null && inner.exports_variable.? == variable;
        return match_param || match_var;
    }
    fn loadedValue(file: FileId, call: ExprId): LoadedValue? {
        if (body := _.graph.wrapped_body_of_call_fn(_.graph.ctx, file, call)) {
            return LoadedValue{ InnerExports: InnerRef{ file: file, callback: body } };
        }
        const site_tag = (_.files.import_site_kind_of_call_fn(_.files.ctx, file, call)) ?? return null;
        switch (site_tag) {
            .Require, .ImportMetaRequire, .GetBuiltinModule => {},
            .Other => return null,
        }
        const answer = (_.graph.find_site_answer_fn(_.graph.ctx, file, call)) ?? return null;
        const module: ModuleRef = switch (answer) { .Module m => m, .Other => return null, };
        const interop = _.graph.interop_fn(_.graph.ctx, module);
        if (interop.loader_returns_namespace && !_.files.is_linked_by_bundler_fn(_.files.ctx, file, call)) { return null; }
        if (_.graph.has_forms_require_checks_first_fn(_.graph.ctx, module)) { return null; }
        return switch (interop.require_result) {
            .Namespace => LoadedValue{ Namespace: module },
            .DefaultExport => switch (module) {
                .Runtime => LoadedValue{ Namespace: module },
                .File loaded => LoadedValue{ DefaultExport: loaded },
                .Inner, .Facade, .Check, .External => null,
            },
            .ModuleExports => switch (module) {
                .File loaded => LoadedValue{ ModuleExports: loaded },
                .Inner, .Facade, .Check, .Runtime, .External => null,
            },
            .NamespaceIfImported => null,
        };
    }
    fn forwardedExport(file: FileId, name: Atom): LinkedBinding? {
        const fwd = (_.graph.forwarded_export_fn(_.graph.ctx, ModuleRef{ File: file }, name)) ?? return null;
        return switch (fwd) {
            .Binding sym => LinkedBinding{ Binding: sym },
            .ExportFile ef => LinkedBinding{ ExportOfCommonJs: ef },
            .ExportOther => null,
        };
    }
    fn starSources(allocator: std.mem.Allocator, file: FileId): (std.array_list.Managed(FileId))! {
        let out = std.array_list.Managed(FileId).init(allocator);
        errdefer out.deinit();
        const sources = _.graph.commonjs_name_sources_fn(_.graph.ctx, ModuleRef{ File: file });
        for (source of sources) {
            switch (source) {
                .File src_file => { if (src_file != file) out.append(src_file)?; },
                .Inner, .Facade, .Check, .Runtime, .External => {},
            }
        }
        return move out;
    }
    fn interopArgument(file: FileId, call: ExprId): ExprId? {
        const helpers = _.known_helpers ?? return null;
        const site: CallSiteId = switch (_.files.exprKind(file, call)) { .Call s => s, .Ident, .Comma, .Assign, .Other => return null, };
        const first_arg = (_.files.call_first_arg_fn(_.files.ctx, file, site)) ?? return null;
        const module_expr = _.files.skipTypeAssertions(file, first_arg);
        const is_call = switch (_.files.exprKind(file, module_expr)) { .Call => true, .Ident, .Comma, .Assign, .Other => false, };
        if (!is_call) return null;
        const callee = _.files.call_callee_fn(_.files.ctx, file, site);
        const helper = (helpers.resolve_callee_helper_fn(helpers.ctx, file, callee)) ?? return null;
        return switch (helper) { .ImportDefault, .ImportStar, .ToEsModule => module_expr, .PublicField, .Other => null, };
    }
    fn isDeadStore(file: FileId, target: ExprId): bool { return _.files.is_dead_expr_fn(_.files.ctx, file, target); }
    fn findTargetOfCopiedProperties(builtin: BuiltinId): u32? {
        const op_opt = builtins_proto.prototypeOperationOf(builtin);
        const op = op_opt ?? return null;
        return switch (op) { .CopyProperties cp => cp.target, .DefineField, .DefineProperty, .DefineProperties, .SetPrototypeOf => null, };
    }
    fn memberStores(*_, file: FileId): MemberStoresRef? { return _.graph.member_stores_fn(_.graph.ctx, &_, file); }
}
