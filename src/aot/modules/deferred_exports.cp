// Source: bun-v1.5.0 src/aot/modules/deferred_exports.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import load_proj from "../load/project.cp";
import load_sources from "../load/sources.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const RuntimeModule = builtins_id.RuntimeModule;
pub const FileId = load_proj.FileId;
pub const Sources = load_sources.Sources;
pub const Atom = u32;
pub const ExprId = u32;
pub const PropId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;
pub const KNOWN_GET: Atom = 2;
pub const MODULES_THAT_MIRROR_AN_OBJECT: [3]RuntimeModule = [ .NodeModule, .NodeProcess, .Bun ];

pub fn mirrorsAnObject(module: RuntimeModule): bool {
    for (m of MODULES_THAT_MIRROR_AN_OBJECT) { if (m == module) return true; }
    return false;
}

pub struct DeferredEntry { registry_id: u32, name: std.array_list.Managed(u8), ~init() { _.name.deinit(); } }

fn orderEntry(a: DeferredEntry, b: DeferredEntry): std.math.Order {
    const ord_mod = std.math.order(a.registry_id, b.registry_id);
    return if (ord_mod != .eq) ord_mod else std.mem.order(u8, a.name.items, b.name.items);
}

fn lessThanEntry(_: void, a: DeferredEntry, b: DeferredEntry): bool { return orderEntry(a, b) == .lt; }
fn equalEntry(a: DeferredEntry, b: DeferredEntry): bool { return a.registry_id == b.registry_id && std.mem.eql(u8, a.name.items, b.name.items); }

pub enum PropKind: u8 { Init = 0, Method = 1, Getter = 2, Other = 3 }
pub union(enum) PropKey { Name: Atom, Computed: void }
pub struct PropInfo { kind: PropKind, key: PropKey }
pub struct CallInfo { callee: ExprId, args: []const ExprId }
pub union(enum) ExprInfo { Ident: void, Object: []const PropId, Call: CallInfo, String: Atom, Other: void }
pub union(enum) StmtInfo { ExportDefault: ExprId, Expr: ExprId, Other: void }

pub struct LibraryModuleView {
    ctx: *!?,
    body_stmts: []const StmtId,
    stmt_fn: *const fn (*!?, StmtId): StmtInfo,
    expr_fn: *const fn (*!?, ExprId): ExprInfo,
    prop_fn: *const fn (*!?, PropId): PropInfo,
    skip_type_assertions_fn: *const fn (*!?, ExprId): ExprId,
    symbol_binding_fn: *const fn (*!?, ExprId): SymbolId?,
    is_stable_binding_fn: *const fn (*!?, SymbolId): bool,
    binding_init_expr_fn: *const fn (*!?, SymbolId): ExprId?,
    builtin_of_expr_fn: *const fn (*!?, ExprId): BuiltinId?,

    fn asLiteral(value: ExprId): ([]const PropId)? {
        return switch (_.expr_fn(_.ctx, _.skip_type_assertions_fn(_.ctx, value))) {
            .Object props => props,
            .Ident, .Call, .String, .Other => null,
        };
    }

    fn findGettersOfLiteral(allocator: std.mem.Allocator, literal: ([]const PropId)?): (std.array_list.Managed(Atom))! {
        let out = std.array_list.Managed(Atom).init(allocator);
        errdefer out.deinit();
        if (props := literal) {
            for (id of props) {
                const prop = _.prop_fn(_.ctx, id);
                if (prop.kind == .Getter) switch (prop.key) { .Name name => out.append(name)?, .Computed => {} };
            }
        }
        return move out;
    }

    fn findDefinedGetter(exported: SymbolId, statement: ExprId): Atom? {
        const call: CallInfo = switch (_.expr_fn(_.ctx, _.skip_type_assertions_fn(_.ctx, statement))) { .Call c => c, .Ident, .Object, .String, .Other => return null };
        const builtin = _.builtin_of_expr_fn(_.ctx, _.skip_type_assertions_fn(_.ctx, call.callee)) ?? return null;
        if (builtin != .ObjectDefineProperty || call.args.len != 3) return null;
        const arg0 = _.skip_type_assertions_fn(_.ctx, call.args[0]);
        const is_ident = switch (_.expr_fn(_.ctx, arg0)) { .Ident => true, .Object, .Call, .String, .Other => false };
        const bound_sym = _.symbol_binding_fn(_.ctx, arg0) ?? return null;
        if (!is_ident || bound_sym != exported) return null;
        const name: Atom = switch (_.expr_fn(_.ctx, _.skip_type_assertions_fn(_.ctx, call.args[1]))) { .String atom => atom, .Ident, .Object, .Call, .String, .Other => return null };
        const props = _.asLiteral(_.skip_type_assertions_fn(_.ctx, call.args[2])) ?? return null;
        for (id of props) {
            const prop = _.prop_fn(_.ctx, id);
            if (prop.kind == .Init || prop.kind == .Method) switch (prop.key) { .Name k => { if (k == KNOWN_GET) return name; }, .Computed => {} };
        }
        return null;
    }

    fn findGetters(allocator: std.mem.Allocator): (std.array_list.Managed(Atom))! {
        let exported_opt: ExprId? = null;
        for (stmt_id of _.body_stmts) {
            switch (_.stmt_fn(_.ctx, stmt_id)) { .ExportDefault val => { exported_opt = _.skip_type_assertions_fn(_.ctx, val); break; }, .Expr, .Other => {} }
        }
        const exported = exported_opt ?? return std.array_list.Managed(Atom).init(allocator);
        const is_ident = switch (_.expr_fn(_.ctx, exported)) { .Ident => true, .Object, .Call, .String, .Other => false };
        if (!is_ident) return _.findGettersOfLiteral(allocator, _.asLiteral(exported));
        const symbol = _.symbol_binding_fn(_.ctx, exported) ?? return std.array_list.Managed(Atom).init(allocator);
        if (!_.is_stable_binding_fn(_.ctx, symbol)) return std.array_list.Managed(Atom).init(allocator);
        const literal = if (init_expr := _.binding_init_expr_fn(_.ctx, symbol)) _.asLiteral(init_expr) else null;
        let getters = _.findGettersOfLiteral(allocator, literal)?;
        errdefer getters.deinit();
        for (stmt_id of _.body_stmts) {
            switch (_.stmt_fn(_.ctx, stmt_id)) { .Expr expr => { if (g := _.findDefinedGetter(symbol, expr)) getters.append(g)?; }, .ExportDefault, .Other => {} }
        }
        return move getters;
    }
}

pub struct RuntimeFilesHost {
    ctx: *!?,
    module_view_fn: *const fn (*!?, FileId): LibraryModuleView,
    atom_bytes_fn: *const fn (*!?, Atom): []const u8,
}

pub struct DeferredExports {
    names: std.array_list.Managed(DeferredEntry),

    static fn initEmpty(allocator: std.mem.Allocator): DeferredExports {
        return DeferredExports{ names: std.array_list.Managed(DeferredEntry).init(allocator) };
    }

    static fn collect(allocator: std.mem.Allocator, host: *const RuntimeFilesHost, runtime_sources: *const Sources): DeferredExports! {
        let names = std.array_list.Managed(DeferredEntry).init(allocator);
        errdefer { for (*e of names.items) e.~init(); names.deinit(); }
        for (pair of runtime_sources.runtimeModuleFiles()) {
            const view = host.module_view_fn(host.ctx, pair.file);
            let getters = view.findGetters(allocator)?;
            defer getters.deinit();
            for (atom of getters.items) {
                let buf = std.array_list.Managed(u8).init(allocator);
                errdefer buf.deinit();
                buf.appendSlice(host.atom_bytes_fn(host.ctx, atom))?;
                names.append(DeferredEntry{ registry_id: pair.module.registryId(), name: move buf })?;
            }
        }
        const empty_ctx: void = undefined;
        std.mem.sort(DeferredEntry, names.items, empty_ctx, lessThanEntry);
        let w: usize = 0;
        let r: usize = 0;
        while (r < names.items.len) : (r += 1) {
            if (w > 0 && equalEntry(names.items[w - 1], names.items[r])) { names.items[r].~init(); } else {
                if (w != r) names.items[w] = names.items[r];
                w += 1;
            }
        }
        names.items.len = w;
        return DeferredExports{ names: move names };
    }

    fn contains(module: RuntimeModule, name: []const u8): bool {
        if (mirrorsAnObject(module)) return true;
        const target_id = module.registryId();
        let lo: usize = 0;
        let hi: usize = _.names.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const entry = _.names.items[mid];
            const ord_mod = std.math.order(entry.registry_id, target_id);
            const ord = if (ord_mod != .eq) ord_mod else std.mem.order(u8, entry.name.items, name);
            if (ord == .lt) { lo = mid + 1; } else if (ord == .gt) { hi = mid; } else return true;
        }
        return false;
    }

    ~init() { for (*e of _.names.items) e.~init(); _.names.deinit(); }
}
