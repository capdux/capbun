// Source: bun-v1.5.0 src/aot/compile/runtime_reach/module_reads.rs | Eco: decouple

pub const Atom = u32;
pub const SymbolId = u32;
pub const ExprId = u32;
pub const PatId = u32;
pub const StmtId = u32;
pub const FileId = u32;
pub const RuntimeModule = u16;

pub struct ExportNames {
    items: std.array_list.Managed(Atom),
    static fn init(allocator: std.mem.Allocator): ExportNames {
        return ExportNames{ items: std.array_list.Managed(Atom).init(allocator) };
    }
    ~init() { _.items.deinit(); }
    fn push(*_, name: Atom)! { _.items.append(name)?; }
    fn isEmpty(): bool { return _.items.items.len == 0; }
}

pub struct ModuleRead {
    module: RuntimeModule,
    names: ExportNames?,
    ~init() { if (*n := _.names) n.~init(); }
}

pub union(enum) ModuleObjectUse { ReadsNames, StoredIn: SymbolId, Escapes }
pub enum UnOp { Not, Typeof, Void, Other }
pub union(enum) Parent { Expr: ExprId, VarInit: u32, Stmt: StmtId, Other }
pub union(enum) PatKind { Ident, Object: []const u32, Other }
pub struct PropNode { name: Atom?, is_rest: bool }
pub struct VarDeclNode { pat: PatId, is_export: bool, init_symbol: SymbolId?, is_stable: bool }
pub struct SymbolFlags { visible_to_eval: bool, named_by_export: bool, named_implicitly: bool }
pub struct ImportClause { named: []const Atom, default_sym: SymbolId?, namespace_sym: SymbolId?, is_eval_phase: bool }
pub union(enum) ImportSiteKind { Import: u32, ExportFrom: []const Atom, Require: ExprId, ImportMetaRequire: ExprId, Other }
pub struct ImportSiteEntry { kind: ImportSiteKind, runtime_module: RuntimeModule? }
pub struct HolderEntry { symbol: SymbolId, read_index: usize }

pub struct ExprNode {
    is_ident: bool,
    member_holder: ExprId?,
    member_name: Atom?,
    is_only_read: bool,
    is_stored_to: bool,
    unary_op: UnOp?,
    parent: Parent,
    is_evaluated_ident: bool,
    is_dead: bool,
    is_in_type_query: bool,
    binding_symbol: SymbolId?,
}

pub struct FileReader {
    pats: []const PatKind,
    props: []const PropNode,
    var_decls: []const VarDeclNode,
    exprs: []const ExprNode,
    stmt_is_expr: []const bool,
    symbols: []const SymbolFlags,
    import_clauses: []const ImportClause,
    import_sites: []const ImportSiteEntry,

    fn add_pattern_names(pattern: PatId, names: *ExportNames): ModuleObjectUse! {
        switch (_.pats[pattern]) {
            .Object => |properties| {
                for (prop_idx of properties) {
                    const prop = _.props[prop_idx];
                    if (name := prop.name) {
                        if (!prop.is_rest) { names.push(name)?; continue; }
                    }
                    return .Escapes;
                }
                return .ReadsNames;
            },
            else => return .Escapes,
        }
    }

    fn add_member_names(object: ExprId, names: *ExportNames): ModuleObjectUse! {
        const parent = _.exprs[object].parent;
        let is_seen = false;
        switch (parent) {
            .Expr => |user| {
                const node = _.exprs[user];
                if (holder := node.member_holder) {
                    if (holder == object) {
                        if (name := node.member_name) {
                            names.push(name)?;
                            is_seen = node.is_only_read && !node.is_stored_to;
                        }
                    }
                } else if (op := node.unary_op) {
                    is_seen = op == .Not || op == .Typeof || op == .Void;
                }
            },
            .VarInit => |decl_idx| {
                const d = _.var_decls[decl_idx];
                if (_.pats[d.pat] != .Ident) return _.add_pattern_names(d.pat, names);
                if (variable := d.init_symbol) {
                    if (d.is_stable && !d.is_export) return ModuleObjectUse{ StoredIn: variable };
                }
                return .Escapes;
            },
            .Stmt => |stmt| is_seen = _.stmt_is_expr[stmt],
            .Other => {},
        }
        return if (is_seen) .ReadsNames else .Escapes;
    }

    fn has_only_expression_references(variable: SymbolId): bool {
        const sym = _.symbols[variable];
        return !sym.visible_to_eval && !sym.named_by_export && !sym.named_implicitly;
    }

    fn is_evaluated_reference(reference: ExprId): bool {
        const node = _.exprs[reference];
        return node.is_evaluated_ident && !node.is_dead && !node.is_in_type_query;
    }
}

pub fn find_module_reads(
    allocator: std.mem.Allocator,
    reader: *const FileReader,
): (std.array_list.Managed(ModuleRead))! {
    let reads = std.array_list.Managed(ModuleRead).init(allocator);
    errdefer {
        for (*r of reads.items) r.~init();
        reads.deinit();
    }
    let holders = std.array_list.Managed(HolderEntry).init(allocator);
    defer holders.deinit();

    for (site of reader.import_sites) {
        const module = site.runtime_module ?? continue;
        let site_names = ExportNames.init(allocator);
        errdefer site_names.~init();
        let held_buf: [2]SymbolId? = [ null, null ];
        let held_len: usize = 0;
        let is_seen = false;
        switch (site.kind) {
            .Import => |imp_idx| {
                const clause = reader.import_clauses[imp_idx];
                for (n of clause.named) site_names.push(n)?;
                if (sym := clause.default_sym) { held_buf[held_len] = sym; held_len += 1; }
                if (sym := clause.namespace_sym) { held_buf[held_len] = sym; held_len += 1; }
                is_seen = clause.is_eval_phase;
            },
            .ExportFrom => |items| {
                for (n of items) site_names.push(n)?;
                is_seen = true;
            },
            .Require, .ImportMetaRequire => |call| {
                switch (reader.add_member_names(call, &site_names)?) {
                    .ReadsNames => is_seen = true,
                    .StoredIn => |variable| { held_buf[held_len] = variable; held_len += 1; is_seen = true; },
                    .Escapes => is_seen = false,
                }
            },
            .Other => {},
        }
        let are_holders_seen = true;
        let hi: usize = 0;
        while (hi < held_len) : (hi += 1) {
            if (h := held_buf[hi]) {
                if (!reader.has_only_expression_references(h)) are_holders_seen = false;
            } else {
                are_holders_seen = false;
            }
        }
        if (is_seen && are_holders_seen) {
            hi = 0;
            while (hi < held_len) : (hi += 1) {
                if (h := held_buf[hi]) holders.append(HolderEntry{ symbol: h, read_index: reads.items.len })?;
            }
            reads.append(ModuleRead{ module: module, names: move site_names })?;
        } else {
            site_names.~init();
            reads.append(ModuleRead{ module: module, names: null })?;
        }
    }

    if (holders.items.len > 0) {
        let ref_idx: usize = 0;
        while (ref_idx < reader.exprs.len) : (ref_idx += 1) {
            const node = reader.exprs[ref_idx];
            if (!node.is_ident) continue;
            const symbol = node.binding_symbol ?? continue;
            for (h of holders.items) {
                if (h.symbol != symbol) continue;
                const read = &reads.items[h.read_index];
                if (*read_names := read.names) {
                    if (reader.is_evaluated_reference(@intCast(ref_idx))) {
                        const used = reader.add_member_names(@intCast(ref_idx), read_names)?;
                        if (used != .ReadsNames) {
                            read_names.~init();
                            read.names = null;
                        }
                    }
                }
            }
        }
    }
    for (*read of reads.items) {
        if (*final_names := read.names) {
            if (final_names.isEmpty()) {
                final_names.~init();
                read.names = null;
            }
        }
    }
    return reads;
}
