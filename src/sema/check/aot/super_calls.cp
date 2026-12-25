// Source: bun-v1.5.0 src/sema/check/aot/super_calls.rs | Eco: standalone
//! Recognizes lowered TypeScript `super(...)` constructor call forms in AOT checking.

pub type ExprId = u32; pub type FnId = u32; pub type SymbolId = u32;
pub type StmtId = u32; pub type FileId = u32; pub type Atom = u32; pub type NodeId = u32;

pub const KNOWN_CALL: Atom = 1;
pub const KNOWN_APPLY: Atom = 2;
pub const FLAG_ASYNC: u32 = 1 << 0;
pub const FLAG_GENERATOR: u32 = 1 << 1;

pub struct TextRange {
    start: u32, end: u32,
    fn contains(pos: u32): bool { return pos >= _.start && pos < _.end; }
}

pub struct ApplyForm { created: ExprId, list: ExprId }
pub union(enum) SuperCallForm { List: ExprId?, Call: ExprId, Apply: ApplyForm }
pub struct SuperCall { constructor: FnId, name: SymbolId, this_expr: ExprId, form: SuperCallForm }

pub enum Chain: u8 { No, Yes }
pub enum ExprTag: u8 { Other, Ident, This, Call }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method }
pub enum StmtTag: u8 { Other, Expr }

pub union(enum) Binding { None, Symbol: SymbolId }
pub union(enum) BindingInitializer { None, Function: FnId, Expression: ExprId }
pub union(enum) ParentKind { None, Stmt: StmtId, Other }
pub union(enum) FnOwner { None, Expr: ExprId, Stmt: StmtId, Member: u32, Type: u32 }
pub union(enum) MemberKey { Name: Atom, Other }

pub struct MemberLookup { object: ExprId, key: MemberKey }
pub struct CallSite { callee: ExprId, args: []const ExprId, chain: Chain }
pub struct FnNode { kind: FnKind, flags: u32 }
pub struct ConstructorMatch { name: SymbolId, constructor: FnId }

pub struct ExprIdBuf {
    ptr: ([*]ExprId)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const ExprId {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]ExprId = undefined;
        return empty[0..0];
    }
    fn push(*_, item: ExprId) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(ExprId, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }
    ~init() { if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len = 0; _.cap = 0; }
}

pub struct HirBoundView {
    ctx: *!? = null,
    skip_type_assertions_fn: *const fn (*!?, ExprId) ExprId,
    expr_tag_fn: *const fn (*!?, ExprId) ExprTag,
    call_site_fn: *const fn (*!?, ExprId) CallSite?,
    member_key_fn: *const fn (*!?, ExprId) MemberLookup?,
    binding_fn: *const fn (*!?, ExprId) Binding,
    is_stable_binding_fn: *const fn (*!?, SymbolId) bool,
    binding_initializer_fn: *const fn (*!?, SymbolId) BindingInitializer,
    parent_of_expr_fn: *const fn (*!?, ExprId) ParentKind,
    stmt_tag_fn: *const fn (*!?, StmtId) StmtTag,
    fn_node_fn: *const fn (*!?, FnId) FnNode,
    expr_node_fn: *const fn (*!?, ExprId) NodeId,
    this_container_fn: *const fn (*!?, NodeId) NodeId,
    function_of_fn: *const fn (*!?, NodeId) FnId?,
    fn_owner_fn: *const fn (*!?, FnId) FnOwner,
    expr_range_fn: *const fn (*!?, ExprId) TextRange,
    stmt_range_fn: *const fn (*!?, StmtId) TextRange,
}

fn find_constructor_named_by(view: HirBoundView, raw_name: ExprId): ConstructorMatch? {
    const name = view.skip_type_assertions_fn(view.ctx, raw_name);
    const symbol = switch (view.binding_fn(view.ctx, name)) { .Symbol s => s, .None => return null };
    if (view.expr_tag_fn(view.ctx, name) != .Ident || !view.is_stable_binding_fn(view.ctx, symbol)) return null;
    return switch (view.binding_initializer_fn(view.ctx, symbol)) {
        .Function function => if (may_be_constructor_function(view, function))
            ConstructorMatch{ name: symbol, constructor: function } else null,
        .None, .Expression => null,
    };
}

fn find_creation_of_super(view: HirBoundView, variable: ExprId): ExprId? {
    const symbol = switch (view.binding_fn(view.ctx, variable)) { .Symbol s => s, .None => return null };
    if (view.expr_tag_fn(view.ctx, variable) != .Ident || !view.is_stable_binding_fn(view.ctx, symbol)) return null;
    const raw_created = switch (view.binding_initializer_fn(view.ctx, symbol)) {
        .Expression expr => expr,
        .None, .Function => return null,
    };
    const created = view.skip_type_assertions_fn(view.ctx, raw_created);
    if (site := view.call_site_fn(view.ctx, created)) { if (site.args.len == 1) return created; }
    return null;
}

pub fn find_super_call(view: HirBoundView, call: ExprId): SuperCall? {
    const site_opt = view.call_site_fn(view.ctx, call);
    if (site_opt == null) return null;
    const site = site_opt.?;
    if (site.args.len == 0 || site.chain != .No) return null;
    const this_expr = view.skip_type_assertions_fn(view.ctx, site.args[0]);
    if (view.expr_tag_fn(view.ctx, this_expr) != .This) return null;
    const callee = view.skip_type_assertions_fn(view.ctx, site.callee);
    let target_name: ExprId = 0;
    let form = SuperCallForm{ List: null };
    if (view.expr_tag_fn(view.ctx, callee) == .Ident && site.args.len >= 2 && site.args.len <= 3) {
        const list_arg: ExprId? = if (site.args.len == 3) view.skip_type_assertions_fn(view.ctx, site.args[2]) else null;
        target_name = site.args[1];
        form = SuperCallForm{ List: list_arg };
    } else {
        const member_opt = view.member_key_fn(view.ctx, callee);
        if (member_opt == null) return null;
        const member = member_opt.?;
        const method = switch (member.key) { .Name n => n, .Other => return null };
        const obj = view.skip_type_assertions_fn(view.ctx, member.object);
        const created_opt = find_creation_of_super(view, obj);
        if (created_opt == null) return null;
        const created = created_opt.?;
        if (method == KNOWN_CALL) {
            form = SuperCallForm{ Call: created };
        } else if (method == KNOWN_APPLY && site.args.len == 2) {
            form = SuperCallForm{ Apply: ApplyForm{ created: created, list: view.skip_type_assertions_fn(view.ctx, site.args[1]) } };
        } else return null;
        const creation_opt = view.call_site_fn(view.ctx, created);
        if (creation_opt == null) return null;
        const creation = creation_opt.?;
        if (creation.args.len == 0) return null;
        target_name = creation.args[0];
    }
    const matched_opt = find_constructor_named_by(view, target_name);
    if (matched_opt == null) return null;
    const matched = matched_opt.?;
    const is_statement = switch (view.parent_of_expr_fn(view.ctx, call)) {
        .Stmt stmt => view.stmt_tag_fn(view.ctx, stmt) == .Expr,
        .None, .Other => false,
    };
    const owner_fn = function_of_this(view, this_expr);
    const same_ctor = if (owner_fn != null) owner_fn.? == matched.constructor else false;
    if (is_statement || !same_ctor) return null;
    return SuperCall{ constructor: matched.constructor, name: matched.name, this_expr: this_expr, form: form };
}

pub fn may_be_constructor_function(view: HirBoundView, function: FnId): bool {
    const node = view.fn_node_fn(view.ctx, function);
    return (node.kind == .Decl || node.kind == .Expr) && (node.flags & (FLAG_ASYNC | FLAG_GENERATOR)) == 0;
}

pub fn function_of_this(view: HirBoundView, this_expr: ExprId): FnId? {
    return view.function_of_fn(view.ctx, view.this_container_fn(view.ctx, view.expr_node_fn(view.ctx, this_expr)));
}

pub fn text_of_function(view: HirBoundView, function: FnId): TextRange {
    return switch (view.fn_owner_fn(view.ctx, function)) {
        .Expr owner => view.expr_range_fn(view.ctx, owner),
        .Stmt owner => view.stmt_range_fn(view.ctx, owner),
        .None, .Member, .Type => TextRange{ start: 0, end: 0xFFFF_FFFF },
    };
}

pub struct SuperCallQueries {
    ctx: *!? = null,
    exprs_by_kind_fn: *const fn (*!?, FileId, ExprTag) []const ExprId,
    expr_pos_fn: *const fn (*!?, FileId, ExprId) u32,
    fn expressions_of_kind_in(*_, file: FileId, kind: ExprTag, text: TextRange): ExprIdBuf {
        let found = ExprIdBuf{};
        for (expression of _.exprs_by_kind_fn(_.ctx, file, kind)) {
            if (text.contains(_.expr_pos_fn(_.ctx, file, expression))) found.push(expression);
        }
        return move found;
    }
}
