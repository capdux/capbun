// Source: bun-v1.5.0 src/aot/modules/names_of_import_calls.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import builtins_table from "../builtins/table.cp";
import load_proj from "../load/project.cp";
import bindings_mod from "./bindings.cp";
import failures_mod from "./failures.cp";
import interop_mod from "./interop.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const FileId = load_proj.FileId;
pub const Atom = bindings_mod.Atom;
pub const ExprId = bindings_mod.ExprId;
pub const SymbolId = bindings_mod.SymbolId;
pub const Sym = bindings_mod.Sym;
pub const ImportBinding = bindings_mod.ImportBinding;
pub const ModuleRef = failures_mod.ModuleRef;
pub const ImportSiteKind = failures_mod.ImportSiteKind;
pub const ModuleKind = interop_mod.ModuleKind;
pub const PatId = u32;
pub const FnId = u32;
pub const VarDeclId = u32;

pub const KNOWN_THEN: u32 = 2;
pub const KNOWN_ES_MODULE: u32 = 3;

pub struct HolderEntry { symbol: SymbolId, module: ModuleRef }
pub struct PatternModule { pattern: PatId, module: ModuleRef }
pub struct OwnerPair { imported: FileId, owner: FileId }
pub struct BoundNamedMember { module: ModuleRef, name: Atom, binding: ImportBinding }

pub struct ImportCallOutputs {
    patterns_of_import_calls: std.array_list.Managed(PatternModule),
    members_of_import_calls: std.array_list.Managed(ExprId),
    owners_behind_import_calls: std.array_list.Managed(OwnerPair),
    named_members: std.array_list.Managed(BoundNamedMember),

    static fn init(allocator: std.mem.Allocator): ImportCallOutputs {
        return ImportCallOutputs{
            patterns_of_import_calls: std.array_list.Managed(PatternModule).init(allocator),
            members_of_import_calls: std.array_list.Managed(ExprId).init(allocator),
            owners_behind_import_calls: std.array_list.Managed(OwnerPair).init(allocator),
            named_members: std.array_list.Managed(BoundNamedMember).init(allocator),
        };
    }

    ~init() {
        _.patterns_of_import_calls.deinit();
        _.members_of_import_calls.deinit();
        _.owners_behind_import_calls.deinit();
        _.named_members.deinit();
    }
}

pub enum Chain: u8 { No = 0, Optional = 1 }
pub struct CallInfo { callee: ExprId, args: []const ExprId, chain: Chain }
pub struct DotInfo { obj: ExprId, name: Atom, chain: Chain }
pub struct ObjectPropKey { name: Atom?, is_rest: bool }
pub struct ArrayElemInfo { pat: PatId, is_rest: bool, has_default: bool }
pub struct VarDeclInfo { is_plain_var_let_const: bool, pat: PatId }
pub struct ArrowFirstParam { pat: PatId, is_arrow: bool, has_default: bool, is_rest: bool }

pub union(enum) ExprKind {
    ImportCallArgsLen: usize, Await: void, Array: []const ExprId,
    Spread: void, Call: CallInfo, Dot: DotInfo, Fn: FnId, Other: void,
}
pub union(enum) PatKind { Ident: void, Object: []const ObjectPropKey, Array: []const ArrayElemInfo, Missing: void }
pub union(enum) Parent { Expr: ExprId, VarInit: VarDeclId, Other: void }
pub struct UseBehindCond { expr: ExprId, parent: Parent }
pub struct ImportCallSite { kind: ImportSiteKind, module: ModuleRef? }

pub struct PromiseBuiltinView {
    ctx: *!?,
    replaces_promise: bool,
    skip_type_assertions_fn: *const fn (*!?, FileId, ExprId): ExprId,
    builtin_of_expr_fn: *const fn (*!?, FileId, ExprId): BuiltinId?,
}

/// An executable can't replace the methods of promises.
pub fn findMethodOfPromise(atom_bytes: []const u8): BuiltinId? {
    const bname = builtins_table.find_name(atom_bytes) ?? return null;
    return switch (builtins_table.member(.PromisePrototype, bname)) {
        .Found method => method,
        .Unknown, .Absent => null,
    };
}

/// `Promise` or a function of it, unless the program may replace them.
pub fn findFunctionOfPromise(view: *const PromiseBuiltinView, file: FileId, raw_callee: ExprId): BuiltinId? {
    const callee = view.skip_type_assertions_fn(view.ctx, file, raw_callee);
    const called = view.builtin_of_expr_fn(view.ctx, file, callee) ?? return null;
    const is_of_promise = switch (called) {
        .Promise, .PromiseAll, .PromiseAllSettled, .PromiseAny,
        .PromiseRace, .PromiseReject, .PromiseResolve, .PromiseTry => true,
        else => false,
    };
    return if (is_of_promise && !view.replaces_promise) called else null;
}

pub struct ImportCallBinderView {
    ctx: *!?,
    file: FileId,
    runs_tests: bool,
    runs_in_place: bool,
    expr_count: u32,
    sites: []const ImportCallSite,
    promise_view: PromiseBuiltinView,
    atom_bytes_fn: *const fn (*!?, Atom): []const u8,
    expr_kind_fn: *const fn (*!?, ExprId): ExprKind,
    pat_kind_fn: *const fn (*!?, PatId): PatKind,
    skip_type_assertions_fn: *const fn (*!?, ExprId): ExprId,
    is_dead_expr_fn: *const fn (*!?, ExprId): bool,
    has_replaced_eval_fn: *const fn (*!?, ExprId): bool,
    holds_variables_fn: *const fn (*!?, ModuleRef): bool,
    is_no_thenable_fn: *const fn (*!?, ModuleRef): bool,
    use_behind_cond_fn: *const fn (*!?, ExprId): UseBehindCond,
    parent_of_expr_fn: *const fn (*!?, ExprId): Parent,
    var_decl_info_fn: *const fn (*!?, VarDeclId): VarDeclInfo,
    arrow_first_param_fn: *const fn (*!?, FnId): ArrowFirstParam?,
    find_holder_fn: *const fn (*!?, PatId): SymbolId?,
    resolve_variable_fn: *const fn (*!?, ModuleRef, Atom): Sym?,
    enclosing_member_name_fn: *const fn (*!?, ExprId): Atom?,
    bind_enclosing_member_fn: *const fn (*!?, ExprId, ModuleRef): ExprId?,
    may_be_undefined_fn: *const fn (*!?, ExprId): bool,
    is_evaluated_ident_fn: *const fn (*!?, ExprId): bool,
    is_in_type_query_fn: *const fn (*!?, ExprId): bool,
    symbol_binding_fn: *const fn (*!?, ExprId): SymbolId?,
    has_static_binding_fn: *const fn (*!?, ExprId): bool,
}

fn lessHolder(_: void, a: HolderEntry, b: HolderEntry): bool { return a.symbol < b.symbol; }
fn lessPattern(_: void, a: PatternModule, b: PatternModule): bool { return a.pattern < b.pattern; }
fn lessExpr(_: void, a: ExprId, b: ExprId): bool { return a < b; }
fn lessOwner(_: void, a: OwnerPair, b: OwnerPair): bool {
    if (a.imported.raw != b.imported.raw) return a.imported.raw < b.imported.raw;
    return a.owner.raw < b.owner.raw;
}

pub struct ImportCallBinder {
    view: *const ImportCallBinderView,
    outputs: *ImportCallOutputs,

    /// `const names = await import("./a")`: a name that the file reads off the object is a variable of the module.
    fn bindNamesOfImportCalls(*_, allocator: std.mem.Allocator)! {
        if (_.view.runs_tests || _.view.runs_in_place) return;
        let holders = std.array_list.Managed(HolderEntry).init(allocator);
        defer holders.deinit();
        for (site of _.view.sites) {
            const call = switch (site.kind) { .ImportCall c => c, else => continue };
            const module = site.module ?? continue;
            if (_.view.is_dead_expr_fn(_.view.ctx, call)
                || _.view.has_replaced_eval_fn(_.view.ctx, call)
                || _.hasOptions(call)
                || !_.view.holds_variables_fn(_.view.ctx, module)
                || !_.view.is_no_thenable_fn(_.view.ctx, module)) {
                continue;
            }
            if (pattern := _.findPatternOfImportCall(call)) {
                _.bindPatternOfImportCall(allocator, pattern, module, &holders)?;
            } else if (awaited := _.findAwaitedImport(call)) {
                _.bindNameReadOff(allocator, awaited, module)?;
            }
        }
        if (holders.items.len > 0) {
            std.mem.sort(HolderEntry, holders.items, {}, lessHolder);
            let ref_id: u32 = 0;
            while (ref_id < _.view.expr_count) : (ref_id += 1) {
                if (!_.view.is_evaluated_ident_fn(_.view.ctx, ref_id)
                    || _.view.is_dead_expr_fn(_.view.ctx, ref_id)
                    || _.view.is_in_type_query_fn(_.view.ctx, ref_id)) {
                    continue;
                }
                const sym = _.view.symbol_binding_fn(_.view.ctx, ref_id) ?? continue;
                if (at := binarySearchHolder(holders.items, sym)) {
                    if (_.view.has_static_binding_fn(_.view.ctx, ref_id)) {
                        _.bindNameReadOff(allocator, ref_id, holders.items[at].module)?;
                    }
                }
            }
        }
        std.mem.sort(PatternModule, _.outputs.patterns_of_import_calls.items, {}, lessPattern);
        std.mem.sort(ExprId, _.outputs.members_of_import_calls.items, {}, lessExpr);
        std.mem.sort(OwnerPair, _.outputs.owners_behind_import_calls.items, {}, lessOwner);
        let w: usize = 0;
        for (pair of _.outputs.owners_behind_import_calls.items) {
            if (w == 0 || _.outputs.owners_behind_import_calls.items[w - 1].imported.raw != pair.imported.raw
                || _.outputs.owners_behind_import_calls.items[w - 1].owner.raw != pair.owner.raw) {
                _.outputs.owners_behind_import_calls.items[w] = pair;
                w += 1;
            }
        }
        _.outputs.owners_behind_import_calls.items.len = w;
    }

    fn hasOptions(call: ExprId): bool {
        return switch (_.view.expr_kind_fn(_.view.ctx, call)) {
            .ImportCallArgsLen n => n > 1,
            else => false,
        };
    }

    fn isThenOfPromise(name: Atom): bool {
        return findMethodOfPromise(_.view.atom_bytes_fn(_.view.ctx, name)) == .PromisePrototypeThen;
    }

    fn findAwaitedImport(call: ExprId): ExprId? {
        const use = _.view.use_behind_cond_fn(_.view.ctx, call);
        return switch (use.parent) {
            .Expr user => switch (_.view.expr_kind_fn(_.view.ctx, user)) { .Await => user, else => null },
            else => null,
        };
    }

    fn findVariableNamed(module: ModuleRef, name: Atom): Sym? {
        if (name == KNOWN_ES_MODULE) return null;
        const variable = _.view.resolve_variable_fn(_.view.ctx, module, name) ?? return null;
        if (!_.view.holds_variables_fn(_.view.ctx, ModuleRef{ File: variable.file })) return null;
        return variable;
    }

    fn noteOwner(*_, module: ModuleRef, variable: Sym)! {
        switch (module) {
            .File imported => _.outputs.owners_behind_import_calls.append(OwnerPair{ imported: imported, owner: variable.file })?,
            else => {},
        }
    }

    fn findPatternOfImportCall(call: ExprId): PatId? {
        const use = _.view.use_behind_cond_fn(_.view.ctx, call);
        const user = switch (use.parent) { .Expr u => u, else => return null };
        switch (_.view.expr_kind_fn(_.view.ctx, user)) {
            .Array items => {
                let place: usize = 0;
                let found = false;
                while (place < items.len) : (place += 1) {
                    if (items[place] == use.expr) { found = true; break; }
                    switch (_.view.expr_kind_fn(_.view.ctx, items[place])) { .Spread => return null, else => {} }
                }
                if (!found) return null;
                const all_call = _.findCallOfPromiseAll(user) ?? return null;
                const pat = _.findPatternOfSettled(all_call) ?? return null;
                const elems = switch (_.view.pat_kind_fn(_.view.ctx, pat)) { .Array e => e, else => return null };
                if (place >= elems.len) return null;
                const elem = elems[place];
                return if (!elem.is_rest && !elem.has_default) elem.pat else null;
            },
            else => return _.findPatternOfSettled(call),
        }
    }

    fn findCallOfPromiseAll(list: ExprId): ExprId? {
        const use = _.view.use_behind_cond_fn(_.view.ctx, list);
        const all = switch (use.parent) { .Expr u => u, else => return null };
        const call = switch (_.view.expr_kind_fn(_.view.ctx, all)) { .Call c => c, else => return null };
        const called = findFunctionOfPromise(&_.view.promise_view, _.view.file, call.callee);
        if (called == .PromiseAll && call.args.len == 1 && call.args[0] == use.expr) return all;
        return null;
    }

    fn findPatternOfSettled(promise: ExprId): PatId? {
        const use = _.view.use_behind_cond_fn(_.view.ctx, promise);
        const user = switch (use.parent) { .Expr u => u, else => return null };
        return switch (_.view.expr_kind_fn(_.view.ctx, user)) {
            .Await => {
                const next_use = _.view.use_behind_cond_fn(_.view.ctx, user);
                switch (next_use.parent) {
                    .VarInit vd => {
                        const info = _.view.var_decl_info_fn(_.view.ctx, vd);
                        return if (info.is_plain_var_let_const) info.pat else null;
                    },
                    else => return null,
                }
            },
            .Dot dot => {
                if (dot.chain != .No || dot.obj != use.expr || !_.isThenOfPromise(dot.name)) return null;
                const written = switch (_.view.parent_of_expr_fn(_.view.ctx, user)) { .Expr e => e, else => return null };
                const call = switch (_.view.expr_kind_fn(_.view.ctx, written)) { .Call c => c, else => return null };
                if (call.callee != user || call.chain != .No || call.args.len == 0) return null;
                const cb_expr = _.view.skip_type_assertions_fn(_.view.ctx, call.args[0]);
                const cb = switch (_.view.expr_kind_fn(_.view.ctx, cb_expr)) { .Fn f => f, else => return null };
                const param = _.view.arrow_first_param_fn(_.view.ctx, cb) ?? return null;
                return if (param.is_arrow && !param.has_default && !param.is_rest) param.pat else null;
            },
            else => null,
        };
    }

    fn bindPatternOfImportCall(*_, allocator: std.mem.Allocator, pattern: PatId, module: ModuleRef, holders: *std.array_list.Managed(HolderEntry))! {
        switch (_.view.pat_kind_fn(_.view.ctx, pattern)) {
            .Ident => {
                if (sym := _.view.find_holder_fn(_.view.ctx, pattern)) {
                    holders.append(HolderEntry{ symbol: sym, module: module })?;
                }
            },
            .Object => _.bindNamesOfPattern(allocator, pattern, module)?,
            .Missing, .Array => {},
        }
    }

    fn bindNamesOfPattern(*_, allocator: std.mem.Allocator, pattern: PatId, module: ModuleRef)! {
        const props = switch (_.view.pat_kind_fn(_.view.ctx, pattern)) { .Object p => p, else => return };
        let found = std.array_list.Managed(struct { name: Atom, variable: Sym }).init(allocator);
        defer found.deinit();
        for (prop of props) {
            if (prop.is_rest) return;
            const name = prop.name ?? return;
            const variable = _.findVariableNamed(module, name) ?? return;
            found.append(.{ .name = name, .variable = variable })?;
        }
        for (item of found.items) {
            _.outputs.named_members.append(BoundNamedMember{
                module: module,
                name: item.name,
                binding: ImportBinding{ Variable: item.variable },
            })?;
            _.noteOwner(module, item.variable)?;
        }
        _.outputs.patterns_of_import_calls.append(PatternModule{ pattern: pattern, module: module })?;
    }

    fn bindNameReadOff(*_, allocator: std.mem.Allocator, ref_id: ExprId, module: ModuleRef)! {
        if (name := _.view.enclosing_member_name_fn(_.view.ctx, ref_id)) {
            if (variable := _.findVariableNamed(module, name)) {
                if (member := _.view.bind_enclosing_member_fn(_.view.ctx, ref_id, module)) {
                    _.outputs.members_of_import_calls.append(member)?;
                    _.noteOwner(module, variable)?;
                }
            }
        } else {
            const use = _.view.use_behind_cond_fn(_.view.ctx, ref_id);
            switch (use.parent) {
                .VarInit vd => {
                    if (!_.view.may_be_undefined_fn(_.view.ctx, ref_id)) {
                        const info = _.view.var_decl_info_fn(_.view.ctx, vd);
                        _.bindNamesOfPattern(allocator, info.pat, module)?;
                    }
                },
                else => {},
            }
        }
    }
}

fn binarySearchHolder(holders: []const HolderEntry, sym: SymbolId): usize? {
    let lo: usize = 0;
    let hi: usize = holders.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (holders[mid].symbol == sym) return mid;
        if (holders[mid].symbol < sym) lo = mid + 1 else hi = mid;
    }
    return null;
}
