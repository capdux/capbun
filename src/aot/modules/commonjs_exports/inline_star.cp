// Source: bun-v1.5.0 src/aot/modules/commonjs_exports/inline_star.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import builtins_table from "../../builtins/table.cp";
import load_proj from "../../load/project.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const FileId = load_proj.FileId;
pub const Atom = u32;
pub const SymbolId = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const PropId = u32;
pub const FnId = u32;

pub struct InlineStar {
    statement: StmtId,
    call: ExprId,
    holder: SymbolId,
    holder_name: ExprId,
    list: SymbolId?,
    redefines_names: bool,
    start: u32,
    end: u32,

    fn holds(hir: *const HirView, expression: ExprId): bool {
        const range = hir.expr_range_fn(hir.ctx, expression);
        return _.start <= range.start && range.end <= _.end;
    }
}

pub struct ByteRange { start: u32, end: u32 }
pub enum Chain: u8 { No = 0, Optional = 1 }
pub enum PropKind: u8 { Init = 0, Other = 1 }
pub union(enum) PropKey { Name: Atom, Other: void }
pub struct CallInfo { callee: ExprId, args: []const ExprId, chain: Chain }
pub struct DotInfo { obj: ExprId, name: Atom, chain: Chain }
pub union(enum) ExprKind { Ident: void, Object: []const PropId, Call: CallInfo, Dot: DotInfo, Other: void }
pub union(enum) StmtKind { Expr: ExprId, Other: void }
pub union(enum) BindingInitializer { Expression: ExprId, Other: void }
pub union(enum) Binding { Symbol: SymbolId, Other: void }
pub union(enum) FnOwner { Expr: ExprId, Other: void }
pub union(enum) Parent { Expr: ExprId, Stmt: StmtId, Other: void }

pub enum HelperShape: u8 {
    ExportStarInline = 0,
    ExportStarInlineIfUnlisted = 1,
    ExportStarInlineDefinesGettersForNamesThatDiffer = 2,
    ExportStarInlineIfDifferent = 3,
    ExportStarInlineIfMissing = 4,
    Other = 5,
}

pub struct KnownFunctionEntry {
    function: FnId,
    shape: HelperShape,
    relies_on_facts: bool,
    holder_symbols: []const SymbolId,
}

pub struct HirView {
    ctx: *!?,
    expr_count: u32,
    expr_range_fn: *const fn (*!?, ExprId): ByteRange,
    expr_kind_fn: *const fn (*!?, ExprId): ExprKind,
    stmt_kind_fn: *const fn (*!?, StmtId): StmtKind,
    prop_kind_fn: *const fn (*!?, PropId): PropKind,
    runtime_prop_key_fn: *const fn (*!?, PropId): PropKey,
    skip_type_assertions_fn: *const fn (*!?, ExprId): ExprId,
}

pub struct BoundView {
    ctx: *!?,
    binding_initializer_fn: *const fn (*!?, *const HirView, SymbolId): BindingInitializer,
    is_stable_binding_fn: *const fn (*!?, SymbolId): bool,
    is_visible_to_eval_fn: *const fn (*!?, SymbolId): bool,
    binding_fn: *const fn (*!?, ExprId): Binding,
    fn_owner_fn: *const fn (*!?, FnId): FnOwner,
    parent_of_expr_fn: *const fn (*!?, ExprId): Parent,
}

pub struct BuiltinsView {
    ctx: *!?,
    is_unlocked_fn: *const fn (*!?, BuiltinId): bool,
    builtin_of_expr_fn: *const fn (*!?, ExprId): BuiltinId?,
}

pub struct InlineStarInput {
    file: FileId,
    atoms_ctx: *!?,
    atom_bytes_fn: *const fn (*!?, Atom): []const u8,
    hir: *const HirView,
    bound: *const BoundView,
    builtins: *const BuiltinsView,
    helpers: ([]const KnownFunctionEntry)?,
}

fn isCertain(builtins: *const BuiltinsView, builtin: BuiltinId): bool {
    return builtins_table.is_locked(builtin)
        && builtins_table.entry(builtin).mutability == .AlwaysLocked
        && !builtins.is_unlocked_fn(builtins.ctx, builtin);
}

fn namesOfLiteral(allocator: std.mem.Allocator, hir: *const HirView, properties: []const PropId): ((std.array_list.Managed(Atom))?)! {
    let names = std.array_list.Managed(Atom).init(allocator);
    errdefer names.deinit();
    for (prop of properties) {
        if (hir.prop_kind_fn(hir.ctx, prop) != .Init) { names.deinit(); return null; }
        switch (hir.runtime_prop_key_fn(hir.ctx, prop)) {
            .Name name => names.append(name)?,
            .Other => { names.deinit(); return null; },
        }
    }
    return move names;
}

pub fn readListOfNames(
    allocator: std.mem.Allocator,
    hir: *const HirView,
    bound: *const BoundView,
    stars: []const InlineStar,
    list: SymbolId,
): ((std.array_list.Managed(Atom))?)! {
    const literal = switch (bound.binding_initializer_fn(bound.ctx, hir, list)) { .Expression expr => expr, .Other => return null };
    const properties = switch (hir.expr_kind_fn(hir.ctx, hir.skip_type_assertions_fn(hir.ctx, literal))) { .Object props => props, else => return null };
    if (!bound.is_stable_binding_fn(bound.ctx, list) || bound.is_visible_to_eval_fn(bound.ctx, list)) return null;
    const literal_end = hir.expr_range_fn(hir.ctx, literal).end;
    for (star of stars) { if (literal_end > star.start) return null; }
    let idx: u32 = 0;
    while (idx < hir.expr_count) : (idx += 1) {
        switch (hir.expr_kind_fn(hir.ctx, idx)) {
            .Ident => switch (bound.binding_fn(bound.ctx, idx)) {
                .Symbol sym => {
                    if (sym == list) {
                        let held = false;
                        for (star of stars) { if (star.holds(hir, idx)) { held = true; break; } }
                        if (!held) return null;
                    }
                },
                .Other => {},
            },
            else => {},
        }
    }
    return namesOfLiteral(allocator, hir, properties);
}

fn findsForEachOfLists(input: *const InlineStarInput, name: Atom): bool {
    const bname = builtins_table.find_name(input.atom_bytes_fn(input.atoms_ctx, name));
    if (bn := bname) {
        switch (builtins_table.member(.ArrayPrototype, bn)) {
            .Found m => return builtins_table.canonical_id(m) == .ArrayPrototypeForEach,
            else => return false,
        }
    }
    return false;
}

pub fn findInlineStars(allocator: std.mem.Allocator, input: *const InlineStarInput): (std.array_list.Managed(InlineStar))! {
    const helpers = input.helpers ?? return std.array_list.Managed(InlineStar).init(allocator);
    let found = std.array_list.Managed(InlineStar).init(allocator);
    errdefer found.deinit();
    const hir = input.hir;
    const bound = input.bound;
    const builtins = input.builtins;
    for (known of helpers) {
        const redefines_names = switch (known.shape) {
            .ExportStarInline, .ExportStarInlineIfUnlisted,
            .ExportStarInlineDefinesGettersForNamesThatDiffer, .ExportStarInlineIfDifferent => true,
            .ExportStarInlineIfMissing => false,
            .Other => continue,
        };
        if (!known.relies_on_facts) continue;
        let list: SymbolId? = null;
        let holder: SymbolId = 0;
        if (known.holder_symbols.len == 1) {
            holder = known.holder_symbols[0];
        } else if (known.holder_symbols.len == 2) {
            list = known.holder_symbols[0];
            holder = known.holder_symbols[1];
        } else continue;
        const callback = switch (bound.fn_owner_fn(bound.ctx, known.function)) { .Expr e => e, .Other => continue };
        const call = switch (bound.parent_of_expr_fn(bound.ctx, callback)) { .Expr e => e, else => continue };
        const each = switch (hir.expr_kind_fn(hir.ctx, call)) { .Call c => c, else => continue };
        const dot = switch (hir.expr_kind_fn(hir.ctx, each.callee)) { .Dot d => d, else => continue };
        if (dot.chain != .No) continue;
        const listing = switch (hir.expr_kind_fn(hir.ctx, dot.obj)) { .Call c => c, else => continue };
        if (each.chain != .No || each.args.len != 1 || each.args[0] != callback
            || !findsForEachOfLists(input, dot.name) || listing.chain != .No || listing.args.len != 1
            || builtins.builtin_of_expr_fn(builtins.ctx, listing.callee) != .ObjectKeys
            || !isCertain(builtins, .ObjectKeys) || !isCertain(builtins, .ArrayPrototypeForEach)) {
            continue;
        }
        const holder_name = listing.args[0];
        const statement = switch (bound.parent_of_expr_fn(bound.ctx, call)) { .Stmt s => s, else => continue };
        const is_ident = switch (hir.expr_kind_fn(hir.ctx, holder_name)) { .Ident => true, else => false };
        const binds_holder = switch (bound.binding_fn(bound.ctx, holder_name)) { .Symbol s => s == holder, .Other => false };
        const is_expr_stmt = switch (hir.stmt_kind_fn(hir.ctx, statement)) { .Expr w => w == call, .Other => false };
        if (!is_ident || !binds_holder || !is_expr_stmt) continue;
        const range = hir.expr_range_fn(hir.ctx, call);
        found.append(InlineStar{
            statement: statement, call: call, holder: holder, holder_name: holder_name,
            list: list, redefines_names: redefines_names, start: range.start, end: range.end,
        })?;
    }
    return move found;
}
