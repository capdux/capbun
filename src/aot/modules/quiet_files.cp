// Source: bun-v1.5.0 src/aot/modules/quiet_files.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import load_proj from "../load/project.cp";
import load_sources from "../load/sources.cp";
import load_loaders from "../load/loaders.cp";
import failures_mod from "./failures.cp";
import interop_mod from "./interop.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const FileId = load_proj.FileId;
pub const SourceKind = load_sources.SourceKind;
pub const Loader = load_loaders.Loader;
pub const ModuleKind = interop_mod.ModuleKind;
pub const ModuleRef = failures_mod.ModuleRef;
pub const ImportSiteKind = failures_mod.ImportSiteKind;
pub const Atom = u32;
pub const CallId = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const PropId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;

pub const KNOWN_EXPORTS: Atom = 1;
pub const KNOWN_ES_MODULE: Atom = 2;
pub const KNOWN_PROTO: Atom = 3;

pub enum CommonJsVariable: u8 { Exports = 0, Module = 1, Require = 2, Other = 3 }
pub enum InnerModuleKind: u8 { CommonJs = 0, Esm = 1 }
pub enum Chain: u8 { No = 0, Optional = 1 }
pub enum PropKind: u8 { Init = 0, Shorthand = 1, Method = 2, Other = 3 }
pub enum MemberKind: u8 { Property = 0, Method = 1, StaticBlock = 2, Other = 3 }
pub union(enum) PropKey { Name: Atom, Computed: void, Other: void }
pub union(enum) Binding { CommonJs: CommonJsVariable, Symbol: SymbolId, Other: void }
pub union(enum) ScannedSite { Module: ModuleRef, Other: void }

pub struct InnerModule {
    kind: InnerModuleKind,
    exposes_first_exports: bool,
    body_stmts: ([]const StmtId)?,
    exports_parameter: SymbolId?,
    module_parameter: SymbolId?,
}

pub struct AssignInfo { is_plain_assign: bool, target: ExprId, value: ExprId }
pub struct MemberAccessInfo { object: ExprId, name: Atom, chain: Chain }
pub struct PropInfo { kind: PropKind, key: PropKey, value: ExprId }
pub struct ClassMemberInfo { kind: MemberKind, is_static: bool, has_decorator: bool, has_param_decorator: bool, is_computed_key: bool }
pub struct ClassInfo { has_extends: bool, has_decorator: bool, members: []const ClassMemberInfo }

pub union(enum) ExprKind {
    Ident: void,
    String: Atom,
    Call: CallId,
    Object: []const PropId,
    Fn: FnId,
    Assign: AssignInfo,
    Other: void,
}

pub union(enum) StmtKind {
    ImportOrExport: void,
    Expr: ExprId,
    Class: ClassId,
    Other: void,
}

pub struct ScanSitePair {
    kind: ImportSiteKind,
    answer: ScannedSite,
}

pub struct QuietFileView {
    ctx: *!?,
    source_kind: SourceKind,
    loader: Loader,
    module_kind: ModuleKind,
    has_parsed_source: bool,
    body_stmts: []const StmtId,
    sites: []const ScanSitePair,
    stmt_kind_fn: *const fn (*!?, StmtId): StmtKind,
    expr_kind_fn: *const fn (*!?, ExprId): ExprKind,
    skip_type_assertions_fn: *const fn (*!?, ExprId): ExprId,
    call_callee_fn: *const fn (*!?, CallId): ExprId,
    call_args_fn: *const fn (*!?, CallId): []const ExprId,
    binding_fn: *const fn (*!?, ExprId): Binding,
    has_dynamic_lookup_fn: *const fn (*!?, ExprId): bool,
    member_access_fn: *const fn (*!?, ExprId): MemberAccessInfo?,
    prop_info_fn: *const fn (*!?, PropId): PropInfo,
    class_info_fn: *const fn (*!?, ClassId): ClassInfo,
    atom_bytes_fn: *const fn (*!?, Atom): []const u8,
    is_plain_name_fn: *const fn (*!?, Atom): bool,
    find_locked_builtin_fn: *const fn (*!?, ExprId): BuiltinId?,
    quiet_stmt_fn: *const fn (*!?, StmtId, []const CallId): bool,
    quiet_expr_fn: *const fn (*!?, ExprId, []const CallId): bool,
}

/// Nobody finds such a file half-done, unless a file that it requires runs other code.
pub fn runsItsOwnCodeAlone(allocator: std.mem.Allocator, view: *const QuietFileView): bool! {
    if (view.source_kind != .Program) {
        return view.source_kind == .Data && load_loaders.gives_data(view.loader);
    }
    if (view.module_kind != .CommonJs) return false;
    let required = std.array_list.Managed(ExprId).init(allocator);
    defer required.deinit();
    for (entry of view.sites) {
        switch (entry.kind) {
            .Require call => switch (entry.answer) {
                .Module m => switch (m) { .File => required.append(call)?, else => {} },
                .Other => {},
            },
            else => {},
        }
    }
    return isQuietBody(allocator, view, null, required.items);
}

/// The same of a module in a bundler's wrapper.
pub fn innerModuleRunsItsOwnCodeAlone(
    allocator: std.mem.Allocator,
    view: *const QuietFileView,
    inner: *const InnerModule,
    wrapped_calls: []const ExprId,
): bool! {
    if (inner.kind != .CommonJs || inner.exposes_first_exports || view.source_kind != .Program) return false;
    return isQuietBody(allocator, view, inner, wrapped_calls);
}

fn isQuietBody(
    allocator: std.mem.Allocator,
    view: *const QuietFileView,
    inner: (*const InnerModule)?,
    required_exprs: []const ExprId,
): bool! {
    if (!view.has_parsed_source) return false;
    const statements: []const StmtId = if (in_mod := inner)
        (in_mod.body_stmts ?? return false)
    else
        view.body_stmts;
    let required_calls = std.array_list.Managed(CallId).init(allocator);
    defer required_calls.deinit();
    for (expr of required_exprs) {
        switch (view.expr_kind_fn(view.ctx, expr)) {
            .Call cid => required_calls.append(cid)?,
            else => {},
        }
    }
    let body = QuietBody{
        view: view,
        required_calls: required_calls.items,
        exports_take_any_name: true,
        exports_parameter: if (in_mod := inner) in_mod.exports_parameter else null,
        module_parameter: if (in_mod := inner) in_mod.module_parameter else null,
    };
    for (stmt of statements) {
        if (!body.isQuietStatement(stmt)) return false;
    }
    return true;
}

struct QuietBody {
    view: *const QuietFileView,
    required_calls: []const CallId,
    /// No setter can stand on what `module.exports` holds.
    exports_take_any_name: bool,
    /// Of a wrapped module.
    exports_parameter: SymbolId?,
    module_parameter: SymbolId?,

    fn isQuietStatement(*_, statement: StmtId): bool {
        const kind = _.view.stmt_kind_fn(_.view.ctx, statement);
        switch (kind) {
            .ImportOrExport => return false,
            else => {},
        }
        if (_.view.quiet_stmt_fn(_.view.ctx, statement, _.required_calls)) return true;
        return switch (kind) {
            .Expr value => _.marksExports(value) || _.isQuietStore(value),
            .Class cid => _.isQuietClass(cid),
            .ImportOrExport, .Other => false,
        };
    }

    fn isVariable(raw_expr: ExprId, variable: CommonJsVariable): bool {
        const expr = _.view.skip_type_assertions_fn(_.view.ctx, raw_expr);
        const parameter: SymbolId? = switch (variable) {
            .Exports => _.exports_parameter,
            .Module => _.module_parameter,
            .Require, .Other => null,
        };
        const is_ident = switch (_.view.expr_kind_fn(_.view.ctx, expr)) { .Ident => true, else => false };
        if (!is_ident || _.view.has_dynamic_lookup_fn(_.view.ctx, expr)) return false;
        return switch (_.view.binding_fn(_.view.ctx, expr)) {
            .CommonJs named => named == variable,
            .Symbol sym => {
                if (p := parameter) return p == sym;
                return false;
            },
            .Other => false,
        };
    }

    fn namedMember(raw_expr: ExprId): MemberAccessInfo? {
        const expr = _.view.skip_type_assertions_fn(_.view.ctx, raw_expr);
        const info = _.view.member_access_fn(_.view.ctx, expr) ?? return null;
        if (info.chain != .No) return null;
        return info;
    }

    fn isExports(expr: ExprId): bool {
        if (_.isVariable(expr, .Exports)) return true;
        if (m := _.namedMember(expr)) {
            return m.name == KNOWN_EXPORTS && _.isVariable(m.object, .Module);
        }
        return false;
    }

    /// `Object.defineProperty(exports, "__esModule", { value: true })`
    fn marksExports(raw_expr: ExprId): bool {
        const expr = _.view.skip_type_assertions_fn(_.view.ctx, raw_expr);
        const call = switch (_.view.expr_kind_fn(_.view.ctx, expr)) { .Call cid => cid, else => return false };
        const defined = _.view.find_locked_builtin_fn(_.view.ctx, _.view.call_callee_fn(_.view.ctx, call));
        if (defined != .ObjectDefineProperty) return false;
        const args = _.view.call_args_fn(_.view.ctx, call);
        if (args.len != 3) return false;
        if (!_.isVariable(args[0], .Exports)) return false;
        const key_expr = _.view.skip_type_assertions_fn(_.view.ctx, args[1]);
        const is_es_mod = switch (_.view.expr_kind_fn(_.view.ctx, key_expr)) {
            .String name => name == KNOWN_ES_MODULE,
            else => false,
        };
        if (!is_es_mod) return false;
        const desc_expr = _.view.skip_type_assertions_fn(_.view.ctx, args[2]);
        const members = switch (_.view.expr_kind_fn(_.view.ctx, desc_expr)) { .Object m => m, else => return false };
        for (prop_id of members) {
            const member = _.view.prop_info_fn(_.view.ctx, prop_id);
            const names_value = switch (member.key) {
                .Name name => std.mem.eql(u8, _.view.atom_bytes_fn(_.view.ctx, name), "value"),
                .Computed, .Other => false,
            };
            if (!names_value || member.kind != .Init || !_.view.quiet_expr_fn(_.view.ctx, member.value, _.required_calls)) {
                return false;
            }
        }
        return true;
    }

    /// `module.exports = { a }`, `exports.a = a` and `exports.a = exports.b = void 0`
    fn isQuietStore(*_, raw_expr: ExprId): bool {
        const expr = _.view.skip_type_assertions_fn(_.view.ctx, raw_expr);
        const assign = switch (_.view.expr_kind_fn(_.view.ctx, expr)) {
            .Assign a => a,
            else => return _.view.quiet_expr_fn(_.view.ctx, expr, _.required_calls),
        };
        if (!assign.is_plain_assign) return _.view.quiet_expr_fn(_.view.ctx, expr, _.required_calls);
        if (!_.isQuietStore(assign.value)) return false;
        if (_.isExports(assign.target)) {
            let held = _.view.skip_type_assertions_fn(_.view.ctx, assign.value);
            while (true) {
                switch (_.view.expr_kind_fn(_.view.ctx, held)) {
                    .Assign inner => held = _.view.skip_type_assertions_fn(_.view.ctx, inner.value),
                    else => break,
                }
            }
            let takes_any = false;
            let is_fn = false;
            switch (_.view.expr_kind_fn(_.view.ctx, held)) {
                .Object members => takes_any = _.takesAnyName(members),
                .Fn => is_fn = true,
                else => {},
            }
            _.exports_take_any_name = _.exports_take_any_name && takes_any;
            return takes_any || is_fn || !_.isVariable(assign.target, .Exports);
        }
        if (m := _.namedMember(assign.target)) {
            return _.isExports(m.object)
                && _.exports_take_any_name
                && m.name != KNOWN_PROTO
                && _.view.is_plain_name_fn(_.view.ctx, m.name);
        }
        return false;
    }

    fn takesAnyName(members: []const PropId): bool {
        for (prop_id of members) {
            const member = _.view.prop_info_fn(_.view.ctx, prop_id);
            const is_value = member.kind == .Init || member.kind == .Shorthand || member.kind == .Method;
            const is_proto = switch (member.key) { .Name n => n == KNOWN_PROTO, else => false };
            if (!is_value || is_proto) return false;
        }
        return true;
    }

    fn isQuietClass(cid: ClassId): bool {
        const info = _.view.class_info_fn(_.view.ctx, cid);
        if (info.has_extends || info.has_decorator) return false;
        for (member of info.members) {
            if (member.has_decorator || member.has_param_decorator || member.is_computed_key) return false;
            if (member.kind == .StaticBlock) return false;
            if (member.is_static && member.kind == .Property) return false;
        }
        return true;
    }
}
