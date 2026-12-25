// Source: bun-v1.5.0 src/aot/load/copied_factories.rs | Eco: decouple
pub type Atom = u32; pub type ExprId = u32; pub type CallId = u32; pub type ClassId = u32;
pub type FnId = u32; pub type StmtId = u32; pub type PatId = u32; pub type VarId = u32;
pub type PropId = u32; pub type MemberId = u32; pub type ScopeId = u32; pub type SymbolId = u32; pub type PrivateNameId = u32;
pub const ID_NONE: u32 = 0xFFFF_FFFF; pub const ATOM_PROTOTYPE: Atom = 1; pub const ATOM_PROTO: Atom = 2;
pub const FLAG_ASYNC: u32 = 1 << 0; pub const FLAG_GENERATOR: u32 = 1 << 1;
pub const FLAG_AMBIENT: u32 = 1 << 2; pub const FLAG_REPLACED_BODY: u32 = 1 << 3;
pub const FLAG_REST: u32 = 1 << 4; pub const FLAG_STRICT: u32 = 1 << 5; pub const FN_FLAG_HAS_DIRECT_EVAL: u32 = 1 << 0;
pub enum TreeChange: u8 { Unchanged, Changed }
pub enum Chain: u8 { No, Start, Continue }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method }
pub enum PropKind: u8 { Init, Method, Get, Set }
pub enum UnOp: u8 { Not, Minus, Plus, BitNot, Typeof, Void, Delete }
pub enum BinOp: u8 { Comma, Instanceof, Other }
pub enum PatKind: u8 { Ident, Other }
pub union(enum) MemberKey { Name: Atom, PrivateName: Atom, Computed: ExprId, None: void }
pub union(enum) PropKey { None: void, Name: Atom, Private: Atom, Computed: ExprId }
pub union(enum) FnBody { None: void, Expr: ExprId, Block: u32 }
pub union(enum) CodeUnit { File: void, Function: FnId, FieldInitializer: u32 }
pub union(enum) Binding { Symbol: SymbolId, Arguments: CodeUnit, CommonJs: u32, Free: void }
pub union(enum) BindingInitializer { Function: FnId, Class: ClassId, Expression: ExprId, Other: void }
pub union(enum) FnOwner { None: void, Stmt: StmtId, Expr: ExprId, Member: MemberId, Type: u32 }
pub union(enum) ClassOwner { Stmt: StmtId, Expr: ExprId }
pub union(enum) ScopeKind { File: void, Fn: FnId, Block: void }
pub union(enum) Decl { Fn: FnId, Var: PatId, Param: PatId, Other: void }
pub union(enum) Parent {
    None: void, File: void, Expr: ExprId, VarInit: VarId, Prop: PropId,
    PropKey: PropId, Stmt: StmtId, FnBody: FnId, ClassExtends: ClassId,
}
pub struct AssignData { op: u8 = 0, target: ExprId = ID_NONE, value: ExprId = ID_NONE }
pub struct UnaryData { op: UnOp = .Not, operand: ExprId = ID_NONE }
pub struct BinaryData { op: BinOp = .Other, left: ExprId = ID_NONE, right: ExprId = ID_NONE }
pub struct DotData { obj: ExprId = ID_NONE, name: Atom = 0 }
pub union(enum) ExprKind {
    Missing: void, Null: void, True: void, False: void, Number: f64, String: Atom, BigInt: Atom, Regex: u32, Template: u32,
    Ident: Atom, This: void, NewTarget: u32, Super: void, PrivateIdentifier: Atom,
    Array: u32, Object: u32, Fn: FnId, Class: ClassId, Dot: DotData, Index: u32, Call: CallId, New: CallId,
    Unary: UnaryData, Binary: BinaryData, Assign: AssignData, Cond: u32, Spread: ExprId, Await: ExprId, Yield: u32,
    TypeAssertion: ExprId, TaggedTemplate: u32, Jsx: u32, JsxText: u32, ImportCall: u32, ImportMeta: void,
}
pub struct ExprNode { kind: ExprKind = .Missing, pos: u32 = 0, end: u32 = 0 }
pub struct CallNode { callee: ExprId = ID_NONE, args: []const ExprId = "", chain: Chain = .No }
pub struct ParamNode { pat: PatId = ID_NONE, flags: u32 = 0 }
pub struct PatNode { kind: PatKind = .Other, pos: u32 = 0 }
pub struct VarNode { pat: PatId = ID_NONE }
pub struct PropNode { kind: PropKind = .Init, key: PropKey = .None }
pub struct MemberNode { key: PropKey = .None, init_expr: ExprId = ID_NONE, end: u32 = 0 }
pub struct ClassNode { extends_expr: ExprId = ID_NONE, start: u32 = 0 }
pub struct FnNode {
    kind: FnKind = .Decl, flags: u32 = 0, params: []const ParamNode = "", body: FnBody = .None, start: u32 = 0,
    fn is_strict(): bool { return (_.flags & FLAG_STRICT) != 0; }
}
pub union(enum) StmtKind { Return: ExprId, Loop: void, With: void, Other: void }
pub struct StmtNode { kind: StmtKind = .Other, end: u32 = 0 }
pub struct CopiedFactory {
    sequence: ExprId, call: CallId, function: ExprId, factory: FnId,
    start: u32, end: u32, written_start: u32,
}
pub struct KnownEvalEntry { call: CallId }
pub struct LoaderWrittenFn { function: FnId }
pub struct DecoratorEntry { expr: ExprId }
pub struct AnnexBFn { function: FnId }
pub struct HirFile {
    text: std.array_list.Managed(u8), exprs: std.array_list.Managed(ExprNode), calls: []const CallNode, pats: []const PatNode,
    vars: []const VarNode, props: []const PropNode, members: []const MemberNode, classes: []const ClassNode,
    fns: []const FnNode, stmts: []const StmtNode, bigint_positions: []const u32, decorators: []const DecoratorEntry,
    functions_written_by_loader: []const LoaderWrittenFn, known_evaluations: []const KnownEvalEntry,
    copied_factories: std.array_list.Managed(CopiedFactory), with_bodies: []const u32,
    has_errors: bool = false, ran_out_of_stack: bool = false, source_len: u32 = 0,
    fn written_text_end(): u32 { return if (_.source_len > 0) _.source_len else @intCast(_.text.items.len); }
    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr; let guard: u32 = 0;
        while (guard < 64) : (guard += 1) {
            const idx: usize = cur; if (idx >= _.exprs.items.len) return cur;
            switch (_.exprs.items[idx].kind) {
                .TypeAssertion inner => { cur = inner; }, else => return cur,
            }
        }
        return cur;
    }
    fn member_key(expr: ExprId): MemberKey? {
        const idx: usize = expr; if (idx >= _.exprs.items.len) return null;
        switch (_.exprs.items[idx].kind) {
            .Dot d => return MemberKey{ Name: d.name }, else => return null,
        }
    }
    fn member_object(expr: ExprId): ExprId? {
        const idx: usize = expr; if (idx >= _.exprs.items.len) return null;
        switch (_.exprs.items[idx].kind) { .Dot d => return d.obj, else => return null, }
    }
    fn end_of_expr(expr: ExprId): u32 { const idx: usize = expr; return if (idx < _.exprs.items.len) _.exprs.items[idx].end else 0; }
    ~init() { _.text.deinit(); _.exprs.deinit(); _.copied_factories.deinit(); }
}
pub struct ScopeInfo { kind: ScopeKind = .Block, parent: ScopeId = ID_NONE, strict: bool = false }
pub struct FnBoundInfo { scope: ScopeId = ID_NONE, owner: FnOwner = .None, returns: []const StmtId = "", flags: u32 = 0, called_only_where_written: bool = false, finds_itself: bool = false }
pub struct SymbolInfo { name: Atom = 0, scope: ScopeId = ID_NONE, decls: []const Decl = "", has_parent: bool = false, has_export: bool = false, stable: bool = true, appended: bool = false, visible_to_eval: bool = false, named_by_export: bool = false, named_implicitly: bool = false, initializer: BindingInitializer = .Other }
pub struct PrivateNameInfo { owner_class: ClassId = 0 }
pub struct ScopeLocalEntry { scope: ScopeId, name: Atom }
pub struct BoundView {
    scopes: []const ScopeInfo, fns: []const FnBoundInfo, symbols: []const SymbolInfo, expr_bindings: []const Binding,
    expr_parents: []const Parent, stmt_parents: []const Parent, stmt_scopes: []const ScopeId, var_stmt: []const StmtId,
    prop_owner: []const ExprId, class_scope: []const ScopeId,
    class_owner: []const ClassOwner, annex_b_functions: []const AnnexBFn,
    private_names: []const PrivateNameInfo, expr_private_ref: []const PrivateNameId,
    dynamic_lookup_scopes: []const ScopeId, scope_locals: []const ScopeLocalEntry, runtime_computed: bool = true,
    fn binding(expr: ExprId): Binding { const idx: usize = expr; return if (idx < _.expr_bindings.len) _.expr_bindings[idx] else .Free; }
    fn parent_of_expr(expr: ExprId): Parent { const idx: usize = expr; return if (idx < _.expr_parents.len) _.expr_parents[idx] else .None; }
    fn parent_of_stmt(stmt: StmtId): Parent { const idx: usize = stmt; return if (idx < _.stmt_parents.len) _.stmt_parents[idx] else .None; }
    fn scope_of_stmt(stmt: StmtId): ScopeId { const idx: usize = stmt; return if (idx < _.stmt_scopes.len) _.stmt_scopes[idx] else ID_NONE; }
    fn outermost_type_assertion(hir: *const HirFile, expr: ExprId): ExprId { * = hir; return expr; }
    fn symbol_scope(sym: SymbolId): ScopeId { const idx: usize = sym; return if (idx < _.symbols.len) _.symbols[idx].scope else ID_NONE; }
    fn is_stable_binding(sym: SymbolId): bool { const idx: usize = sym; return if (idx < _.symbols.len) _.symbols[idx].stable else false; }
    fn is_strict_scope(scope: ScopeId): bool { const idx: usize = scope; return if (idx < _.scopes.len) _.scopes[idx].strict else false; }
    fn function_flags(function: FnId): u32 { const idx: usize = function; return if (idx < _.fns.len) _.fns[idx].flags else 0; }
    fn code_unit(scope: ScopeId): CodeUnit {
        let cur = scope; let guard: u32 = 0;
        while (cur != ID_NONE && guard < 128) : (guard += 1) {
            const idx: usize = cur; if (idx >= _.scopes.len) break;
            switch (_.scopes[idx].kind) {
                .Fn f => return CodeUnit{ Function: f }, .File => return .File,
                .Block => { cur = _.scopes[idx].parent; },
            }
        }
        return .File;
    }
    fn declared_symbol_for_var(pat: PatId): SymbolId? {
        let idx: usize = 0; while (idx < _.symbols.len) : (idx += 1) {
            const sym = _.symbols[idx];
            for (d of sym.decls) {
                switch (d) {
                    .Var p => { if (p == pat) return @intCast(idx); }, else => {},
                }
            }
        }
        return null;
    }
    fn declared_symbol_for_param(pat: PatId): SymbolId? {
        let idx: usize = 0; while (idx < _.symbols.len) : (idx += 1) {
            const sym = _.symbols[idx];
            for (d of sym.decls) {
                switch (d) {
                    .Param p => { if (p == pat) return @intCast(idx); }, else => {},
                }
            }
        }
        return null;
    }
    fn declared_symbol_for_fn(function: FnId): SymbolId? {
        let idx: usize = 0; while (idx < _.symbols.len) : (idx += 1) {
            const sym = _.symbols[idx];
            for (d of sym.decls) {
                switch (d) {
                    .Fn f => { if (f == function) return @intCast(idx); }, else => {},
                }
            }
        }
        return null;
    }
    fn lookup_local(scope: ScopeId, name: Atom): bool {
        for (entry of _.scope_locals) { if (entry.scope == scope && entry.name == name) return true; }
        return false;
    }
}
pub struct DecisionsView {
    dead_fns: []const FnId = "",
    fn is_dead_function(function: FnId): bool {
        for (d of _.dead_fns) { if (d == function) return true; }
        return false;
    }
}
pub struct AtomInterner {
    entries: []const []const u8,
    fn bytes(atom: Atom): []const u8 { const idx: usize = atom; return if (idx < _.entries.len) _.entries[idx] else ""; }
}
struct Place {
    root: SymbolId, names: std.array_list.Managed(Atom),
    static fn init(allocator: std.mem.Allocator, root: SymbolId): Place {
        return Place{ root: root, names: std.array_list.Managed(Atom).init(allocator) };
    }
    fn clone(allocator: std.mem.Allocator): Place! {
        let out = Place.init(allocator, _.root); errdefer out.~init(); out.names.appendSlice(_.names.items)?; return out;
    }
    fn eql(other: *const Place): bool {
        if (_.root != other.root || _.names.items.len != other.names.items.len) return false;
        let i: usize = 0; while (i < _.names.items.len) : (i += 1) { if (_.names.items[i] != other.names.items[i]) return false; }
        return true;
    }
    ~init() { _.names.deinit(); }
}
union(enum) Created {
    Function: FnId, Class: ClassId,
    fn eql(other: Created): bool {
        switch (_) {
            .Function a => {
                switch (other) { .Function b => return a == b, .Class => return false, }
            },
            .Class a => {
                switch (other) { .Class b => return a == b, .Function => return false, }
            },
        }
    }
}
struct CalledFactory {
    sequence: ExprId, call: CallId, factory: FnId,
}
struct CallScope {
    innermost: ScopeId, of_statement: ScopeId,
    fn eql(other: CallScope): bool { return _.innermost == other.innermost && _.of_statement == other.of_statement; }
}
struct PosExpr { pos: u32, expr: ExprId }
struct RangeU32 { start: u32, end: u32 }
struct LiteralMapping { read: ExprId, literal: ExprId }
struct ParamLiteral { symbol: SymbolId, literal: ExprId, declared_at: u32 }
struct AppendedEntry { scope: ScopeId, name: Atom, symbol: SymbolId }

struct Finder {
    allocator: std.mem.Allocator, hir: *const HirFile, bound: *const BoundView, atoms: *const AtomInterner,
    expressions_sorted: std.array_list.Managed(PosExpr), expressions_built: bool,
    appended_entries: std.array_list.Managed(AppendedEntry), appended_built: bool,
    static fn init(allocator: std.mem.Allocator, hir: *const HirFile, bound: *const BoundView, atoms: *const AtomInterner): Finder {
        return Finder{
            allocator: allocator, hir: hir, bound: bound, atoms: atoms,
            expressions_sorted: std.array_list.Managed(PosExpr).init(allocator), expressions_built: false,
            appended_entries: std.array_list.Managed(AppendedEntry).init(allocator), appended_built: false,
        };
    }
    ~init() { _.expressions_sorted.deinit(); _.appended_entries.deinit(); }
    fn ensure_expressions(*_)! {
        if (_.expressions_built) return;
        let idx: usize = 0; while (idx < _.hir.exprs.items.len) : (idx += 1) {
            const expr = _.hir.exprs.items[idx];
            _.expressions_sorted.append(PosExpr{ pos: expr.pos, expr: @intCast(idx) })?;
        }
        let items = _.expressions_sorted.items; let i: usize = 1;
        while (i < items.len) : (i += 1) {
            const key = items[i]; let j: usize = i;
            while (j > 0 && items[j - 1].pos > key.pos) : (j -= 1) { items[j] = items[j - 1]; }
            items[j] = key;
        }
        _.expressions_built = true;
    }
    fn ensure_appended(*_)! {
        if (_.appended_built) return;
        let idx: usize = 0; while (idx < _.bound.symbols.len) : (idx += 1) {
            const sym = _.bound.symbols[idx];
            if (sym.appended) {
                _.appended_entries.append(AppendedEntry{
                    scope: sym.scope, name: sym.name, symbol: @intCast(idx),
                })?;
            }
        }
        _.appended_built = true;
    }
    fn find_place(expression_in: ExprId): (Place?)! {
        const hir = _.hir; const bound = _.bound;
        let expression = expression_in; let names = std.array_list.Managed(Atom).init(_.allocator); errdefer names.deinit();
        while (true) {
            expression = hir.skip_type_assertions(expression);
            if (mk := hir.member_key(expression)) {
                switch (mk) {
                    .Name name => {
                        if (name == ATOM_PROTOTYPE || name == ATOM_PROTO) { names.deinit(); return null; }
                        names.append(name)?;
                        if (obj := hir.member_object(expression)) { expression = obj; } else {
                            names.deinit(); return null;
                        }
                    },
                    else => { names.deinit(); return null; },
                }
            } else {
                break;
            }
        }
        const idx: usize = expression;
        if (idx >= hir.exprs.items.len) { names.deinit(); return null; }
        switch (hir.exprs.items[idx].kind) {
            .Ident => {
                switch (bound.binding(expression)) {
                    .Symbol root => return Place{ root: root, names: names }, else => { names.deinit(); return null; },
                }
            },
            else => { names.deinit(); return null; },
        }
    }
    fn find_holder(expression: ExprId): (Place?)! {
        const hir = _.hir; const bound = _.bound; let names = std.array_list.Managed(Atom).init(_.allocator); errdefer names.deinit();
        let value = bound.outermost_type_assertion(hir, expression); let guard: u32 = 0;
        while (guard < 64) : (guard += 1) {
            switch (bound.parent_of_expr(value)) {
                .VarInit declaration => {
                    const d_idx: usize = declaration;
                    if (d_idx >= hir.vars.len) { names.deinit(); return null; }
                    const pat = hir.vars[d_idx].pat; const p_idx: usize = pat;
                    if (p_idx >= hir.pats.len || hir.pats[p_idx].kind != .Ident) { names.deinit(); return null; }
                    if (root := bound.declared_symbol_for_var(pat)) {
                        return Place{ root: root, names: names };
                    }
                    names.deinit(); return null;
                },
                .Prop property => {
                    const pr_idx: usize = property;
                    if (pr_idx >= hir.props.len || pr_idx >= bound.prop_owner.len) { names.deinit(); return null; }
                    const prop = hir.props[pr_idx]; let prop_name: Atom = 0;
                    switch (prop.key) {
                        .Name n => { prop_name = n; }, else => { names.deinit(); return null; },
                    }
                    const literal = bound.prop_owner[pr_idx]; const l_idx: usize = literal;
                    const is_val = prop.kind == .Init || prop.kind == .Method;
                    if (!is_val || l_idx >= hir.exprs.items.len) { names.deinit(); return null; }
                    switch (hir.exprs.items[l_idx].kind) {
                        .Object => {}, else => { names.deinit(); return null; },
                    }
                    names.append(prop_name)?; value = bound.outermost_type_assertion(hir, literal);
                },
                .Expr parent => {
                    if (parent == ID_NONE) { names.deinit(); return null; }
                    const pa_idx: usize = parent;
                    if (pa_idx >= hir.exprs.items.len) { names.deinit(); return null; }
                    switch (hir.exprs.items[pa_idx].kind) {
                        .Assign a => {
                            if (a.op == 0 && a.value == value) {
                                const place_opt = _.find_place(a.target)?;
                                if (place := place_opt) {
                                    names.appendSlice(place.names.items)?; const root = place.root;
                                    return Place{ root: root, names: names };
                                }
                            }
                            names.deinit(); return null;
                        },
                        else => { names.deinit(); return null; },
                    }
                },
                else => { names.deinit(); return null; },
            }
        }
        names.deinit(); return null;
    }
    fn created_constructor(function: FnId): Created? {
        const idx: usize = function; if (idx >= _.hir.fns.len) return null; const written = _.hir.fns[idx];
        const kind_ok = written.kind == .Decl || written.kind == .Expr || written.kind == .Arrow;
        const flags_ok = (written.flags & (FLAG_ASYNC | FLAG_GENERATOR)) == 0;
        if (kind_ok && flags_ok) return Created{ Function: function };
        return null;
    }
    fn find_created_by_value(factory: FnId, value_in: ExprId): Created? {
        const hir = _.hir; const bound = _.bound; const value = hir.skip_type_assertions(value_in); const idx: usize = value;
        if (idx >= hir.exprs.items.len) return null;
        switch (hir.exprs.items[idx].kind) {
            .Fn function => return _.created_constructor(function), .Class cls_id => return Created{ Class: cls_id },
            .Ident => {
                let sym: SymbolId = ID_NONE;
                switch (bound.binding(value)) {
                    .Symbol s => { sym = s; }, else => return null,
                }
                const unit = bound.code_unit(bound.symbol_scope(sym)); let in_factory = false;
                switch (unit) {
                    .Function f => { in_factory = f == factory; }, else => {},
                }
                if (!in_factory || !bound.is_stable_binding(sym)) return null;
                const s_idx: usize = sym; if (s_idx >= bound.symbols.len) return null;
                switch (bound.symbols[s_idx].initializer) {
                    .Function f => return _.created_constructor(f), .Class c => return Created{ Class: c },
                    .Expression init_e => {
                        const unwrapped = hir.skip_type_assertions(init_e); const u_idx: usize = unwrapped;
                        if (u_idx >= hir.exprs.items.len) return null;
                        switch (hir.exprs.items[u_idx].kind) {
                            .Fn f => return _.created_constructor(f), .Class c => return Created{ Class: c },
                            else => return null,
                        }
                    },
                    .Other => return null,
                }
            },
            else => return null,
        }
    }
    fn is_inside(scope: ScopeId, outer: ScopeId): bool {
        let cur = scope; let guard: u32 = 0;
        while (cur != ID_NONE && guard < 128) : (guard += 1) {
            if (cur == outer) return true; const idx: usize = cur;
            if (idx >= _.bound.scopes.len) break; cur = _.bound.scopes[idx].parent;
        }
        return false;
    }
    fn captures_from(*_, factory: FnId, function: FnId): bool! {
        const range_opt = find_text(_.hir, _.bound, function); if (range_opt == null) return false;
        const range = range_opt.?; _.ensure_expressions()?;
        const outer = _.bound.fns[factory].scope; const inner = _.bound.fns[function].scope;
        for (pe of _.expressions_sorted.items) {
            if (pe.pos < range.start) continue; if (pe.pos >= range.end) break;
            switch (_.hir.exprs.items[pe.expr].kind) {
                .Ident => {}, else => continue,
            }
            switch (_.bound.binding(pe.expr)) {
                .Symbol sym => {
                    const declaring = _.bound.symbol_scope(sym);
                    if (_.is_inside(declaring, outer) && !_.is_inside(declaring, inner)) { return true; }
                },
                else => {},
            }
        }
        return false;
    }
    fn is_iteration_callback(callback: ExprId): bool {
        let parent: ExprId = ID_NONE;
        switch (_.bound.parent_of_expr(callback)) {
            .Expr p => { parent = p; }, else => return false,
        }
        if (parent == ID_NONE || parent >= _.hir.exprs.items.len) return false; let call_id: CallId = ID_NONE;
        switch (_.hir.exprs.items[parent].kind) {
            .Call c => { call_id = c; }, else => return false,
        }
        if (call_id >= _.hir.calls.len) return false; const callee = _.hir.calls[call_id].callee;
        if (callee >= _.hir.exprs.items.len) return false;
        switch (_.hir.exprs.items[callee].kind) {
            .Dot d => {
                const b = _.atoms.bytes(d.name);
                return std.mem.eql(u8, b, "every") || std.mem.eql(u8, b, "filter")
                    || std.mem.eql(u8, b, "find") || std.mem.eql(u8, b, "findIndex")
                    || std.mem.eql(u8, b, "findLast") || std.mem.eql(u8, b, "flatMap")
                    || std.mem.eql(u8, b, "forEach") || std.mem.eql(u8, b, "map")
                    || std.mem.eql(u8, b, "reduce") || std.mem.eql(u8, b, "reduceRight")
                    || std.mem.eql(u8, b, "some") || std.mem.eql(u8, b, "sort");
            },
            else => return false,
        }
    }
    fn is_literal(expression: ExprId): bool {
        const idx: usize = expression; if (idx >= _.hir.exprs.items.len) return false;
        switch (_.hir.exprs.items[idx].kind) {
            .Null, .True, .False, .Number, .String => return true,
            .Unary u => {
                if (u.op == .Minus && u.operand < _.hir.exprs.items.len) {
                    switch (_.hir.exprs.items[u.operand].kind) { .Number => return true, else => return false, }
                }
                return false;
            },
            else => return false,
        }
    }
    fn can_be_literal(read: ExprId): bool {
        switch (_.bound.parent_of_expr(read)) {
            .Expr parent => {
                if (parent == ID_NONE || parent >= _.hir.exprs.items.len) return false;
                switch (_.hir.exprs.items[parent].kind) {
                    .Call c => return c < _.hir.calls.len && _.hir.calls[c].callee != read,
                    .New c => return c < _.hir.calls.len && _.hir.calls[c].callee != read, .Binary, .Index, .Cond => return true,
                    .Unary u => return u.op == .Not || u.op == .Minus || u.op == .Plus || u.op == .BitNot || u.op == .Typeof,
                    .Assign a => return a.target != read, else => return false,
                }
            },
            .FnBody, .VarInit, .Stmt => return true, else => return false,
        }
    }
    fn find_literals(*_, it: CalledFactory): std.array_list.Managed(LiteralMapping)! {
        let out = std.array_list.Managed(LiteralMapping).init(_.allocator); errdefer out.deinit();
        if (it.call >= _.hir.calls.len || it.factory >= _.hir.fns.len) return out;
        let values = std.array_list.Managed(ParamLiteral).init(_.allocator); defer values.deinit();
        const params = _.hir.fns[it.factory].params; const args = _.hir.calls[it.call].args;
        const count = @min(params.len, args.len); let pi: usize = 0;
        while (pi < count) : (pi += 1) {
            const param = params[pi]; const raw_arg = args[pi]; if ((param.flags & FLAG_REST) != 0) break;
            if (raw_arg < _.hir.exprs.items.len) {
                switch (_.hir.exprs.items[raw_arg].kind) {
                    .Spread => break, else => {},
                }
            }
            const arg = _.hir.skip_type_assertions(raw_arg);
            if (param.pat < _.hir.pats.len && _.hir.pats[param.pat].kind == .Ident && _.is_literal(arg)) {
                if (sym := _.bound.declared_symbol_for_param(param.pat)) {
                    if (_.bound.is_stable_binding(sym)) {
                        values.append(ParamLiteral{
                            symbol: sym, literal: arg, declared_at: _.hir.pats[param.pat].pos,
                        })?;
                    }
                }
            }
        }
        if (values.items.len == 0) return out; const range_opt = find_text(_.hir, _.bound, it.factory);
        if (range_opt == null) return out; const range = range_opt.?; _.ensure_expressions()?;
        for (pe of _.expressions_sorted.items) {
            if (pe.pos < range.start) continue; if (pe.pos >= range.end) break; if (!_.can_be_literal(pe.expr)) continue;
            switch (_.hir.exprs.items[pe.expr].kind) {
                .Ident => {}, else => continue,
            }
            switch (_.bound.binding(pe.expr)) {
                .Symbol sym => {
                    for (pl of values.items) {
                        if (pl.symbol == sym && pe.pos > pl.declared_at) {
                            out.append(LiteralMapping{ read: pe.expr, literal: pl.literal })?;
                            break;
                        }
                    }
                },
                else => {},
            }
        }
        return out;
    }
    fn is_in_loop(expression: ExprId): bool {
        let parent = _.bound.parent_of_expr(expression); let guard: u32 = 0;
        while (guard < 128) : (guard += 1) {
            switch (parent) {
                .Expr above => { if (above == ID_NONE) return false; parent = _.bound.parent_of_expr(above); },
                .VarInit decl => {
                    if (decl >= _.bound.var_stmt.len) return false; const stmt = _.bound.var_stmt[decl];
                    if (stmt == ID_NONE) return false; parent = _.bound.parent_of_stmt(stmt);
                },
                .Prop property => {
                    if (property >= _.bound.prop_owner.len) return false; const lit = _.bound.prop_owner[property];
                    if (lit == ID_NONE) return false; parent = _.bound.parent_of_expr(lit);
                },
                .PropKey property => {
                    if (property >= _.bound.prop_owner.len) return false; const lit = _.bound.prop_owner[property];
                    if (lit == ID_NONE) return false; parent = _.bound.parent_of_expr(lit);
                },
                .Stmt stmt => {
                    if (stmt == ID_NONE || stmt >= _.hir.stmts.len) return false;
                    switch (_.hir.stmts[stmt].kind) {
                        .Loop => return true, else => { parent = _.bound.parent_of_stmt(stmt); },
                    }
                },
                .FnBody function => {
                    if (function >= _.bound.fns.len) return false;
                    switch (_.bound.fns[function].owner) {
                        .Expr callback => {
                            if (_.is_iteration_callback(callback)) return true;
                            if (!_.bound.fns[function].called_only_where_written) return false;
                            parent = _.bound.parent_of_expr(callback);
                        },
                        else => return false,
                    }
                },
                else => return false,
            }
        }
        return false;
    }
    fn find_final_holder(sequence: ExprId, sequences: []const ExprId): (Place?)! {
        let value = sequence; let guard: u32 = 0;
        while (guard < 64) : (guard += 1) {
            const h_opt = _.find_holder(value)?; if (h := h_opt) return h;
            const outer = _.bound.outermost_type_assertion(_.hir, value);
            switch (_.bound.parent_of_expr(outer)) {
                .Expr call => {
                    if (contains_u32(sequences, call)) { value = call; } else {
                        return null;
                    }
                },
                else => return null,
            }
        }
        return null;
    }
    fn find_created(factory: FnId): Created? {
        if (factory >= _.hir.fns.len || factory >= _.bound.fns.len) return null; const written = _.hir.fns[factory];
        if ((written.flags & (FLAG_ASYNC | FLAG_GENERATOR | FLAG_AMBIENT | FLAG_REPLACED_BODY)) != 0) { return null; }
        switch (written.body) {
            .None => return null, .Expr value => return _.find_created_by_value(factory, value),
            .Block => {
                let created: Created? = null;
                for (stmt of _.bound.fns[factory].returns) {
                    if (stmt >= _.hir.stmts.len) return null;
                    switch (_.hir.stmts[stmt].kind) {
                        .Return val => {
                            if (val == ID_NONE) return null; const found_opt = _.find_created_by_value(factory, val);
                            if (found_opt == null) return null; const found = found_opt.?;
                            if (prev := created) { if (!prev.eql(found)) return null; }
                            created = found;
                        },
                        else => return null,
                    }
                }
                return created;
            },
        }
    }
    fn find_last_declaration(symbol: SymbolId): FnId? {
        const idx: usize = symbol; if (idx >= _.bound.symbols.len) return null;
        const decls = _.bound.symbols[idx].decls; let i: usize = decls.len;
        while (i > 0) {
            i -= 1;
            switch (decls[i]) {
                .Fn f => {
                    if (f < _.hir.fns.len) {
                        switch (_.hir.fns[f].body) {
                            .None => {}, else => return f,
                        }
                    }
                },
                else => {},
            }
        }
        return null;
    }
    fn find_called_factory(stored: []const FnId, call: ExprId): FnId? {
        if (stored.len == 0 || call >= _.hir.exprs.items.len) return null;
        const call_pos = _.hir.exprs.items[call].pos; let before: usize = 0;
        while (before < stored.len && _.hir.fns[stored[before]].start < call_pos) : (before += 1) {}
        if (before > 0) return stored[before - 1]; return stored[stored.len - 1];
    }
    fn find_only_name(function: FnId): SymbolId? {
        if (function >= _.bound.fns.len) return null; let sym_opt: SymbolId? = null;
        switch (_.bound.fns[function].owner) {
            .Stmt => { sym_opt = _.bound.declared_symbol_for_fn(function); },
            .Expr expr => {
                const value = _.bound.outermost_type_assertion(_.hir, expr);
                switch (_.bound.parent_of_expr(value)) {
                    .VarInit decl => {
                        if (decl < _.hir.vars.len) {
                            const pat = _.hir.vars[decl].pat;
                            if (pat < _.hir.pats.len && _.hir.pats[pat].kind == .Ident) {
                                sym_opt = _.bound.declared_symbol_for_var(pat);
                            }
                        }
                    },
                    else => return null,
                }
            },
            else => return null,
        }
        if (sym_opt == null) return null; const sym = sym_opt.?; const declared = _.bound.symbols[sym]; let is_annex_b = false;
        for (ab of _.bound.annex_b_functions) {
            if (ab.function == function) { is_annex_b = true; break; }
        }
        const has_other_names = declared.has_parent || declared.has_export
            || declared.visible_to_eval || declared.named_by_export
            || declared.named_implicitly || is_annex_b;
        return if (!has_other_names) sym else null;
    }
    fn is_in_unnamed_function(factory: FnId, named: []const SymbolId): bool {
        let inner = factory; let guard: u32 = 0;
        while (guard < 64) : (guard += 1) {
            const sc = _.bound.fns[inner].scope; if (sc >= _.bound.scopes.len) return false; const around = _.bound.scopes[sc].parent;
            switch (_.bound.code_unit(around)) {
                .Function outer => {
                    if (sym := _.find_only_name(outer)) { if (!contains_u32(named, sym)) return true; }
                    inner = outer;
                },
                else => return false,
            }
        }
        return false;
    }
    fn find_place_of_factory(factory: FnId): (Place?)! {
        if (factory >= _.bound.fns.len) return null;
        switch (_.bound.fns[factory].owner) {
            .Stmt => {
                if (root := _.bound.declared_symbol_for_fn(factory)) {
                    if (last := _.find_last_declaration(root)) { if (last == factory) return Place.init(_.allocator, root); }
                }
                return null;
            },
            .Expr expr => return _.find_holder(expr), else => return null,
        }
    }
    fn find_scope_evaluated_once(expression: ExprId): CallScope? {
        let innermost: ScopeId? = null; let of_statement: ScopeId? = null;
        let is_expr = true; let cur_expr: ExprId = expression; let cur_stmt: StmtId = ID_NONE; let guard: u32 = 0;
        while (guard < 128) : (guard += 1) {
            let parent: Parent = .None;
            if (is_expr) { parent = _.bound.parent_of_expr(cur_expr); } else {
                const scope = _.bound.scope_of_stmt(cur_stmt);
                if (innermost == null) { innermost = scope; }
                if (of_statement == null) { of_statement = scope; }
                parent = _.bound.parent_of_stmt(cur_stmt);
            }
            switch (parent) {
                .File => {
                    if (innermost != null && of_statement != null) {
                        return CallScope{ innermost: innermost.?, of_statement: of_statement.? };
                    }
                    return null;
                },
                .Expr p => { if (p == ID_NONE) return null; is_expr = true; cur_expr = p; },
                .VarInit decl => {
                    if (decl >= _.bound.var_stmt.len) return null; const s = _.bound.var_stmt[decl];
                    if (s == ID_NONE) return null; is_expr = false; cur_stmt = s;
                },
                .Prop p => {
                    if (p >= _.bound.prop_owner.len) return null; const owner = _.bound.prop_owner[p];
                    if (owner == ID_NONE) return null; is_expr = true; cur_expr = owner;
                },
                .PropKey p => {
                    if (p >= _.bound.prop_owner.len) return null; const owner = _.bound.prop_owner[p];
                    if (owner == ID_NONE) return null; is_expr = true; cur_expr = owner;
                },
                .ClassExtends cls_id => {
                    if (cls_id >= _.bound.class_scope.len) return null;
                    if (innermost == null) { innermost = _.bound.class_scope[cls_id]; }
                    switch (_.bound.class_owner[cls_id]) {
                        .Stmt s => { if (s == ID_NONE) return null; is_expr = false; cur_stmt = s; },
                        .Expr e => { is_expr = true; cur_expr = e; },
                    }
                },
                .Stmt s => {
                    if (s == ID_NONE || s >= _.hir.stmts.len) return null;
                    switch (_.hir.stmts[s].kind) {
                        .Loop, .With => return null, else => { is_expr = false; cur_stmt = s; },
                    }
                },
                .FnBody function => {
                    if (function >= _.hir.fns.len || function >= _.bound.fns.len) return null;
                    const runs_later = (_.hir.fns[function].flags & (FLAG_ASYNC | FLAG_GENERATOR)) != 0;
                    if (runs_later || !_.bound.fns[function].called_only_where_written) return null;
                    switch (_.bound.fns[function].owner) {
                        .Expr callee => {
                            if (innermost == null) { innermost = _.bound.fns[function].scope; }
                            is_expr = true; cur_expr = callee;
                        },
                        else => return null,
                    }
                },
                else => return null,
            }
        }
        return null;
    }
    fn has_names_of_evals(own_scope: ScopeId, scope: ScopeId): bool {
        let cur = scope; let guard: u32 = 0;
        while (cur != ID_NONE && guard < 128) : (guard += 1) {
            const idx: usize = cur; if (idx >= _.bound.scopes.len) break;
            switch (_.bound.scopes[idx].kind) {
                .Fn f => {
                    const flags = _.bound.function_flags(f);
                    if ((flags & FN_FLAG_HAS_DIRECT_EVAL) != 0
                        && !_.bound.is_strict_scope(cur)
                        && !_.is_inside(own_scope, cur))
                    { return true; }
                },
                else => {},
            }
            cur = _.bound.scopes[idx].parent;
        }
        return false;
    }
    fn is_private_name_declared_in(reference: ExprId, start: u32, end: u32): bool {
        const idx: usize = reference; if (idx >= _.bound.expr_private_ref.len) return false; const pid = _.bound.expr_private_ref[idx];
        if (pid == ID_NONE || pid >= _.bound.private_names.len) return false; const cls_id = _.bound.private_names[pid].owner_class;
        if (cls_id >= _.hir.classes.len) return false; const pos = _.hir.classes[cls_id].start; return pos >= start && pos < end;
    }
    fn is_found_from(*_, scope: ScopeId, name: Atom, symbol: SymbolId?): bool! {
        _.ensure_appended()?; let declaring: ScopeId? = null;
        if (sym := symbol) { declaring = _.bound.symbol_scope(sym); }
        let cur = scope; let guard: u32 = 0;
        while (cur != ID_NONE && guard < 128) : (guard += 1) {
            let has_appended = false; let appended_matches = false;
            for (ae of _.appended_entries.items) {
                if (ae.scope == cur && ae.name == name) {
                    has_appended = true;
                    if (sym := symbol) {
                        if (ae.symbol == sym) { appended_matches = true; }
                    }
                }
            }
            if (decl := declaring) {
                if (decl == cur) { return !has_appended || appended_matches; }
            }
            if (has_appended || _.bound.lookup_local(cur, name)) return false; const idx: usize = cur;
            if (idx >= _.bound.scopes.len) break; cur = _.bound.scopes[idx].parent;
        }
        return declaring == null;
    }
    fn find_texts_with_own_this(factory: FnId, start: u32, end: u32): std.array_list.Managed(RangeU32)! {
        let out = std.array_list.Managed(RangeU32).init(_.allocator); errdefer out.deinit();
        let idx: usize = 0; while (idx < _.hir.fns.len) : (idx += 1) {
            const f = _.hir.fns[idx]; if (idx == factory || f.kind == .Arrow) continue;
            if (f.start < start || f.start >= end) continue;
            if (r := find_text(_.hir, _.bound, @intCast(idx))) {
                let adj_start = r.start;
                switch (_.bound.fns[idx].owner) {
                    .Member m => {
                        if (m < _.hir.members.len) {
                            switch (_.hir.members[m].key) {
                                .Computed key_e => { adj_start = @max(adj_start, _.hir.end_of_expr(key_e)); }, else => {},
                            }
                        }
                    },
                    .Expr e => {
                        switch (_.bound.parent_of_expr(e)) {
                            .Prop p => {
                                if (p < _.hir.props.len) {
                                    switch (_.hir.props[p].key) {
                                        .Computed key_e => { adj_start = @max(adj_start, _.hir.end_of_expr(key_e)); }, else => {},
                                    }
                                }
                            },
                            else => {},
                        }
                    },
                    else => {},
                }
                out.append(RangeU32{ start: adj_start, end: r.end })?;
            }
        }
        for (m of _.hir.members) {
            if (m.init_expr != ID_NONE && m.init_expr < _.hir.exprs.items.len) {
                const s = _.hir.exprs.items[m.init_expr].pos;
                if (s >= start && s < end) {
                    out.append(RangeU32{ start: s, end: _.hir.end_of_expr(m.init_expr) })?;
                }
            }
        }
        return out;
    }
    fn can_be_copied_into(*_, factory: FnId, call: CallScope): bool! {
        const range_opt = find_text(_.hir, _.bound, factory); if (range_opt == null) return false;
        const range = range_opt.?; const scope = call.innermost; const own_scope = _.bound.fns[factory].scope;
        const is_strict_around = _.bound.is_strict_scope(call.of_statement);
        if (_.hir.fns[factory].is_strict() != is_strict_around) return false;
        if (_.hir.fns[factory].kind != .Arrow && _.bound.fns[factory].finds_itself) return false;
        for (bp of _.hir.bigint_positions) { if (bp >= range.start && bp < range.end) return false; }
        for (d of _.hir.decorators) {
            if (d.expr < _.hir.exprs.items.len) {
                const p = _.hir.exprs.items[d.expr].pos; if (p >= range.start && p < range.end) return false;
            }
        }
        for (lw of _.hir.functions_written_by_loader) {
            if (lw.function < _.hir.fns.len) {
                const p = _.hir.fns[lw.function].start; if (p >= range.start && p < range.end) return false;
            }
        }
        let idx: usize = 0; while (idx < _.hir.fns.len) : (idx += 1) {
            const f = _.hir.fns[idx];
            if ((_.bound.function_flags(@intCast(idx)) & FN_FLAG_HAS_DIRECT_EVAL) != 0
                && f.start >= range.start && f.start < range.end)
            { return false; }
        }
        for (ke of _.hir.known_evaluations) {
            if (ke.call < _.hir.calls.len) {
                const c_expr = _.hir.calls[ke.call].callee;
                if (c_expr < _.hir.exprs.items.len) {
                    const p = _.hir.exprs.items[c_expr].pos; if (p >= range.start && p < range.end) return false;
                }
            }
        }
        if (_.has_names_of_evals(own_scope, scope)) return false;
        let with_own_this = _.find_texts_with_own_this(factory, range.start, range.end)?; defer with_own_this.deinit();
        const is_arrow = _.hir.fns[factory].kind == .Arrow; _.ensure_expressions()?;
        for (pe of _.expressions_sorted.items) {
            if (pe.pos < range.start) continue; if (pe.pos >= range.end) break;
            const id = pe.expr; const expression = _.hir.exprs.items[id]; let lexical = true;
            for (r of with_own_this.items) {
                if (expression.pos >= r.start && expression.pos < r.end) { lexical = false; break; }
            }
            let means_same = true;
            switch (expression.kind) {
                .Ident name => {
                    if (id < _.bound.dynamic_lookup_scopes.len && _.bound.dynamic_lookup_scopes[id] != ID_NONE) {
                        if (!_.is_inside(scope, _.bound.dynamic_lookup_scopes[id])) { return false; }
                    }
                    switch (_.bound.binding(id)) {
                        .Symbol sym => {
                            const inside_own = _.is_inside(_.bound.symbol_scope(sym), own_scope);
                            means_same = inside_own || _.is_found_from(scope, name, sym)?;
                        },
                        .Free => { means_same = _.is_found_from(scope, name, null)?; },
                        .Arguments cu => {
                            switch (cu) {
                                .Function f => {
                                    means_same = f != factory && f < _.hir.fns.len
                                        && _.hir.fns[f].start >= range.start && _.hir.fns[f].start < range.end;
                                },
                                else => { means_same = false; },
                            }
                        },
                        .CommonJs => { means_same = false; },
                    }
                },
                .This, .NewTarget => { means_same = !is_arrow || !lexical; }, .Super => { means_same = !lexical; },
                .PrivateIdentifier => { means_same = _.is_private_name_declared_in(id, range.start, range.end); },
                .Dot => {
                    if (mk := _.hir.member_key(id)) {
                        switch (mk) {
                            .PrivateName => { means_same = _.is_private_name_declared_in(id, range.start, range.end); }, else => {},
                        }
                    }
                },
                .TaggedTemplate, .Jsx, .JsxText, .ImportCall, .ImportMeta => { means_same = false; }, else => {},
            }
            if (!means_same) return false;
        }
        return true;
    }
}
fn find_text(hir: *const HirFile, bound: *const BoundView, function: FnId): RangeU32? {
    const idx: usize = function; if (idx >= hir.fns.len || idx >= bound.fns.len) return null; let end_pos: u32 = 0;
    switch (bound.fns[idx].owner) {
        .Expr expr => { end_pos = hir.end_of_expr(expr); },
        .Stmt stmt => { if (stmt >= hir.stmts.len) return null; end_pos = hir.stmts[stmt].end; },
        .Member m => { if (m >= hir.members.len) return null; end_pos = hir.members[m].end; }, .None, .Type => return null,
    }
    return RangeU32{ start: hir.fns[idx].start, end: end_pos };
}
fn contains_u32(slice: []const u32, needle: u32): bool {
    for (v of slice) { if (v == needle) return true; }
    return false;
}
fn contains_place(places: []const Place, target: *const Place): bool {
    for (p of places) { if (p.eql(target)) return true; }
    return false;
}
struct FactoryBucket {
    place: Place, fns: std.array_list.Managed(FnId),
    ~init() { _.place.~init(); _.fns.deinit(); }
}
struct CreatedEntry { factory: FnId, created: Created }
struct CalledWithScope { called: CalledFactory, scope: CallScope }
struct CalledWithLiterals {
    called: CalledFactory, literals: std.array_list.Managed(LiteralMapping),
    ~init() { _.literals.deinit(); }
}
fn lookup_created(entries: []const CreatedEntry, factory: FnId): Created? {
    for (e of entries) { if (e.factory == factory) return e.created; }
    return null;
}

fn find_called_factories(
    allocator: std.mem.Allocator, atoms: *const AtomInterner, hir: *const HirFile, bound: *const BoundView,
    decisions: *const DecisionsView,
): std.array_list.Managed(CalledWithLiterals)! {
    let finder = Finder.init(allocator, hir, bound, atoms); let buckets = std.array_list.Managed(FactoryBucket).init(allocator);
    defer { for (*b of buckets.items) { b.~init(); } buckets.deinit(); }
    let created = std.array_list.Managed(CreatedEntry).init(allocator); defer created.deinit(); let fi: u32 = 0;
    while (fi < hir.fns.len) : (fi += 1) {
        if (decisions.is_dead_function(fi)) continue;
        if (cr := finder.find_created(fi)) {
            const place_opt = finder.find_place_of_factory(fi)?;
            if (place := place_opt) {
                let found_bucket: usize? = null; let bi: usize = 0;
                while (bi < buckets.items.len) : (bi += 1) {
                    const b = buckets.items[bi];
                    if (b.place.eql(&place)) { found_bucket = bi; break; }
                }
                if (b_idx := found_bucket) { buckets.items[b_idx].fns.append(fi)?; } else {
                    let fn_list = std.array_list.Managed(FnId).init(allocator); errdefer fn_list.deinit();
                    fn_list.append(fi)?; let cloned = place.clone(allocator)?;
                    buckets.append(FactoryBucket{ place: cloned, fns: fn_list })?;
                }
                created.append(CreatedEntry{ factory: fi, created: cr })?;
            }
        }
    }
    if (buckets.items.len == 0) { return std.array_list.Managed(CalledWithLiterals).init(allocator); }
    let named_symbols = std.array_list.Managed(SymbolId).init(allocator); defer named_symbols.deinit(); let named_computed = false;
    for (*b of buckets.items) {
        if (b.fns.items.len <= 1) continue;
        if (!named_computed) {
            let ei: usize = 0; while (ei < hir.exprs.items.len) : (ei += 1) {
                const expr = hir.exprs.items[ei];
                switch (expr.kind) {
                    .Ident => {
                        switch (bound.binding(@intCast(ei))) {
                            .Symbol sym => {
                                if (!contains_u32(named_symbols.items, sym)) { named_symbols.append(sym)?; }
                            },
                            else => {},
                        }
                    },
                    else => {},
                }
            }
            named_computed = true;
        }
        let w: usize = 0;
        for (f of b.fns.items) {
            if (!finder.is_in_unnamed_function(f, named_symbols.items)) { b.fns.items[w] = f; w += 1; }
        }
        b.fns.shrinkRetainingCapacity(w);
        // Sort by start offset
        let items = b.fns.items; let si: usize = 1;
        while (si < items.len) : (si += 1) {
            const key = items[si]; let sj: usize = si;
            while (sj > 0 && hir.fns[items[sj - 1]].start > hir.fns[key].start) : (sj -= 1) { items[sj] = items[sj - 1]; }
            items[sj] = key;
        }
    }
    let called = std.array_list.Managed(CalledWithScope).init(allocator); defer called.deinit();
    let ei2: usize = 0; while (ei2 < hir.exprs.items.len) : (ei2 += 1) {
        const expr = hir.exprs.items[ei2];
        switch (expr.kind) {
            .Call call_id => {
                if (call_id >= hir.calls.len || hir.calls[call_id].chain != .No) continue;
                const place_opt = finder.find_place(hir.calls[call_id].callee)?;
                if (place := place_opt) {
                    let stored_opt: ([]const FnId)? = null;
                    for (b of buckets.items) { if (b.place.eql(&place)) { stored_opt = b.fns.items; break; } }
                    if (stored := stored_opt) {
                        const seq: ExprId = @intCast(ei2);
                        if (factory := finder.find_called_factory(stored, seq)) {
                            if (scope := finder.find_scope_evaluated_once(seq)) {
                                called.append(CalledWithScope{
                                    called: CalledFactory{ sequence: seq, call: call_id, factory: factory },
                                    scope: scope,
                                })?;
                            }
                        }
                    }
                }
            },
            else => {},
        }
    }
    if (called.items.len == 0) { return std.array_list.Managed(CalledWithLiterals).init(allocator); }
    // Collect constructed places
    let constructed = std.array_list.Managed(Place).init(allocator);
    defer { for (*p of constructed.items) { p.~init(); } constructed.deinit(); }
    for (expr of hir.exprs.items) {
        let ctor_expr: ExprId? = null;
        switch (expr.kind) {
            .New c => { if (c < hir.calls.len) { ctor_expr = hir.calls[c].callee; } },
            .Binary b => { if (b.op == .Instanceof) { ctor_expr = b.right; } },
            .Dot d => { if (d.name == ATOM_PROTOTYPE) { ctor_expr = d.obj; } }, else => {},
        }
        if (ce := ctor_expr) {
            const p_opt = finder.find_place(ce)?;
            if (p := p_opt) {
                if (!contains_place(constructed.items, &p)) { constructed.append(p.clone(allocator)?)?; }
            }
        }
    }
    let ci: usize = 0; while (ci < hir.classes.len) : (ci += 1) {
        const cls = hir.classes[ci];
        if (ci < bound.class_scope.len && bound.class_scope[ci] != ID_NONE && cls.extends_expr != ID_NONE) {
            const p_opt = finder.find_place(cls.extends_expr)?;
            if (p := p_opt) {
                if (!contains_place(constructed.items, &p)) { constructed.append(p.clone(allocator)?)?; }
            }
        }
    }
    let sequences = std.array_list.Managed(ExprId).init(allocator); defer sequences.deinit();
    for (c of called.items) { sequences.append(c.called.sequence)?; }
    let holder_places = std.array_list.Managed(Place).init(allocator);
    defer { for (*p of holder_places.items) { p.~init(); } holder_places.deinit(); }
    let called_in_loops = std.array_list.Managed(Place).init(allocator);
    defer { for (*p of called_in_loops.items) { p.~init(); } called_in_loops.deinit(); }
    for (c of called.items) {
        const fh_opt = finder.find_final_holder(c.called.sequence, sequences.items)?;
        if (fh := fh_opt) {
            if (!contains_place(holder_places.items, &fh)) { holder_places.append(fh.clone(allocator)?)?; }
        }
    }
    let ei3: usize = 0; while (ei3 < hir.exprs.items.len) : (ei3 += 1) {
        switch (hir.exprs.items[ei3].kind) {
            .Call c => {
                if (c < hir.calls.len) {
                    const p_opt = finder.find_place(hir.calls[c].callee)?;
                    if (p := p_opt) {
                        if (contains_place(holder_places.items, &p) && !contains_place(called_in_loops.items, &p)) {
                            if (finder.is_in_loop(@intCast(ei3))) { called_in_loops.append(p.clone(allocator)?)?; }
                        }
                    }
                }
            },
            else => {},
        }
    }
    let keep_idx: usize = 0;
    for (entry of called.items) {
        const cr_opt = lookup_created(created.items, entry.called.factory); if (cr_opt == null) continue; let keep = false;
        switch (cr_opt.?) {
            .Class => { keep = true; },
            .Function func => {
                const h_opt = finder.find_holder(entry.called.sequence)?;
                if (h := h_opt) { if (contains_place(constructed.items, &h)) { keep = true; } }
                if (!keep) {
                    const fh_opt = finder.find_final_holder(entry.called.sequence, sequences.items)?;
                    if (fh := fh_opt) {
                        if (contains_place(called_in_loops.items, &fh)) { keep = finder.captures_from(entry.called.factory, func)?; }
                    }
                }
            },
        }
        if (keep) { called.items[keep_idx] = entry; keep_idx += 1; }
    }
    called.shrinkRetainingCapacity(keep_idx); let out = std.array_list.Managed(CalledWithLiterals).init(allocator);
    errdefer { for (*item of out.items) { item.~init(); } out.deinit(); }
    for (entry of called.items) {
        let call_count: u32 = 0;
        for (other of called.items) { if (other.called.factory == entry.called.factory) { call_count += 1; } }
        let only_ctor = false;
        if (cr := lookup_created(created.items, entry.called.factory)) {
            switch (cr) {
                .Function => {
                    const callee = hir.skip_type_assertions(hir.calls[entry.called.call].callee);
                    if (hir.member_key(callee) != null) {
                        const h_opt = finder.find_holder(entry.called.sequence)?;
                        if (h := h_opt) { only_ctor = contains_place(constructed.items, &h); }
                    }
                },
                .Class => {},
            }
        }
        let lits = finder.find_literals(entry.called)?; errdefer lits.deinit(); let passed_lit = false;
        if (cr := lookup_created(created.items, entry.called.factory)) {
            switch (cr) {
                .Function func => {
                    if (r := find_text(hir, bound, func)) {
                        for (lm of lits.items) {
                            const p = hir.exprs.items[lm.read].pos;
                            if (p >= r.start && p < r.end) { passed_lit = true; break; }
                        }
                    }
                },
                .Class => {},
            }
        }
        if ((call_count > 1 || only_ctor || passed_lit) && finder.can_be_copied_into(entry.called.factory, entry.scope)?) {
            out.append(CalledWithLiterals{ called: entry.called, literals: lits })?;
        } else {
            lits.deinit();
        }
    }
    return out;
}

pub fn copy_factories(allocator: std.mem.Allocator, atoms: *const AtomInterner, hir: *HirFile, bound: *const BoundView, decisions: *const DecisionsView): TreeChange! {
    if (hir.copied_factories.items.len > 0 || hir.has_errors || hir.ran_out_of_stack || hir.with_bodies.len > 0 || !bound.runtime_computed) {
        return .Unchanged;
    }
    let called = find_called_factories(allocator, atoms, hir, bound, decisions)?;
    defer { for (*item of called.items) { item.~init(); } called.deinit(); }
    if (called.items.len == 0) return .Unchanged; const written_end = hir.written_text_end();
    let copies = std.array_list.Managed(CopiedFactory).init(allocator); errdefer copies.deinit();
    for (entry of called.items) {
        const cf = entry.called; const range_opt = find_text(hir, bound, cf.factory);
        if (range_opt == null) continue; const range = range_opt.?;
        if (range.end > hir.text.items.len || range.start > range.end) continue; const start: u32 = @intCast(hir.text.items.len + 1);
        const text_len: u32 = range.end - range.start; hir.text.append('\n')?; let ti: usize = range.start;
        while (ti < range.end) : (ti += 1) { hir.text.append(hir.text.items[ti])?; }
        hir.text.append('\n')?; const end_pos = start + text_len; const fn_expr_id: ExprId = @intCast(hir.exprs.items.len);
        hir.exprs.append(ExprNode{ kind: ExprKind{ Fn: cf.factory }, pos: start, end: end_pos })?;
        const written = hir.exprs.items[cf.sequence]; const right_id: ExprId = @intCast(hir.exprs.items.len);
        hir.exprs.append(ExprNode{ kind: written.kind, pos: written.pos, end: written.end })?;
        hir.exprs.items[cf.sequence].kind = ExprKind{ Binary: BinaryData{ op: .Comma, left: fn_expr_id, right: right_id } };
        copies.append(CopiedFactory{
            sequence: cf.sequence, call: cf.call, function: fn_expr_id,
            factory: cf.factory, start: start, end: end_pos, written_start: range.start,
        })?;
    }
    hir.copied_factories.appendSlice(copies.items)?; copies.deinit(); hir.source_len = written_end; return .Changed;
}
