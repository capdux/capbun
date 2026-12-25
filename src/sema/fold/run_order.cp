// Source: bun-v1.5.0 src/sema/fold/run_order.rs | Eco: standalone

pub type ExprId = u32; pub type StmtId = u32; pub type PatId = u32;
pub type FnId = u32; pub type ClassId = u32; pub type SymbolId = u32;
pub type VarDeclId = u32; pub type MemberId = u32; pub type ExportSpecId = u32;
pub type Flags = u32;

pub const RUNS_LATER: u32 = 0xFFFF_FFFF;
pub const FLAGS_STATIC: Flags = 1 << 0;

pub enum BindingKind: u8 { Function, Class, Var, Other }
pub union(enum) Binding { Symbol: SymbolId, Free, Arguments: u32, CommonJs: u32 }
pub union(enum) Decl { ExportSpec: ExportSpecId, Var: PatId, Fn: FnId, Class: ClassId, Other: u32 }
pub union(enum) TreeNode { Expr: ExprId, Stmt: StmtId, Pattern: PatId, Function: FnId, Class: ClassId }
pub union(enum) PatKind { Ident: u32, Other }

pub enum ExprKind: u8 {
    Ident, Call, Jsx, JsxText, ImportCall, Fn, Class, Super, PrivateIdentifier, Yield, NewTarget, Missing,
    This, Null, True, False, Number, String, BigInt, Regex, Template, TaggedTemplate, Array, Object,
    Dot, Index, New, Unary, Binary, Assign, Cond, Spread, Await, As, Satisfies, AsConst, NonNull,
    Instantiation, ImportMeta,
}

pub union(enum) StmtKind {
    Fn: FnId, Class: ClassId, Var: []const VarDeclId, ExportDefault: ExprId,
    Enum: u32, Module: u32, With: u32, ImportEquals: u32, Return: ExprId?,
    Empty, Debugger, Expr: ExprId, Interface, TypeAlias, If, For, ForIn, ForOf,
    While, DoWhile, Block, Switch, Try, Throw, Break, Continue, Labeled,
    Import, ExportNamed, ExportStar, ExportAssign, ExportAsNamespace, Directive,
}

pub struct VarDeclInfo { pat: PatId, init: ExprId? }
pub struct MemberInfo { init: ExprId?, flags: Flags }
pub struct ClassInfo { members: []const MemberId }
pub struct ExprInfo { kind: ExprKind, inner: ExprId? }
pub struct StmtInfo { kind: StmtKind, moved_to_start: bool }
pub struct SymbolInfo { decls: []const Decl, exports: []const SymbolId }
pub struct InitEntry { expr: ExprId, stmt_num: u32 }

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn slice_mut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const mem = unsafe { std.heap.page_allocator.alloc(T, new_cap) } catch return;
            if (old := _.ptr) {
                if (_.len > 0) unsafe { std.mem.copyForwards(T, mem[0.._.len], old[0.._.len]); }
                unsafe { std.heap.page_allocator.free(old[0.._.cap]); }
            }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
        if (_.ptr != null) { unsafe { _.ptr.?[_.len] = item; } _.len += 1; }
    }
    fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        if (p := _.ptr) return unsafe { p[_.len] };
        return null;
    }
    fn contains_u32(val: u32): bool {
        for (v of _.slice()) { if (v == val) return true; }
        return false;
    }
    fn insert_u32(*_, val: u32) { if (!_.contains_u32(val)) _.push(val); }
    ~init() {
        if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
    }
}

pub struct HirView {
    has_module_syntax: bool = false, body: []const StmtId = [], exprs: []const ExprInfo = [],
    stmts: []const StmtInfo = [], pats: []const PatKind = [], var_decls: []const VarDeclInfo = [],
    classes: []const ClassInfo = [], members: []const MemberInfo = [],
    expr_children: []const []const TreeNode = [], stmt_children: []const []const TreeNode = [],
    fn skip_type_assertions(start: ExprId): ExprId {
        let cur = start;
        while ((cur as usize) < _.exprs.len) {
            const info = _.exprs[cur as usize];
            if (info.kind == .As || info.kind == .Satisfies || info.kind == .AsConst || info.kind == .NonNull) {
                if (nxt := info.inner) { cur = nxt; continue; }
            }
            break;
        }
        return cur;
    }
}

pub struct BoundView {
    file_symbol: SymbolId = 0, symbols: []const SymbolInfo = [], binding_kinds: []const BindingKind = [],
    expr_bindings: []const Binding = [], eval_scopes: []const bool = [],
    decl_symbols: []const SymbolId = [], export_spec_bindings: []const Binding = [],
    fn binding(e: ExprId): Binding { return if ((e as usize) < _.expr_bindings.len) _.expr_bindings[e as usize] else .Free; }
    fn binding_kind(s: SymbolId): BindingKind { return if ((s as usize) < _.binding_kinds.len) _.binding_kinds[s as usize] else .Other; }
    fn has_eval_scope(e: ExprId): bool { return (e as usize) < _.eval_scopes.len && _.eval_scopes[e as usize]; }
    fn declared_symbol(decl: Decl): SymbolId {
        const idx: usize = switch (decl) {
            .Var p => p as usize, .Fn f => f as usize, .Class c => c as usize,
            .ExportSpec sp => sp as usize, .Other o => o as usize,
        };
        return if (idx < _.decl_symbols.len) _.decl_symbols[idx] else 0;
    }
}

fn push_children(hir: HirView, node: TreeNode, stack: *VecBuf<TreeNode>) {
    switch (node) {
        .Expr e => { if ((e as usize) < hir.expr_children.len) { for (ch of hir.expr_children[e as usize]) stack.push(ch); } },
        .Stmt s => { if ((s as usize) < hir.stmt_children.len) { for (ch of hir.stmt_children[s as usize]) stack.push(ch); } },
        else => {},
    }
}

fn may_run_function_unnamed(hir: HirView, statement: StmtId): bool {
    return switch (hir.stmts[statement as usize].kind) {
        .Enum _ => true, .Module _ => true, .With _ => true,
        .ImportEquals _ => true, .Fn _ => true, .Class _ => true, .Return _ => true,
        else => false,
    };
}

fn exported_symbols(hir: HirView, bound: BoundView): VecBuf<SymbolId> {
    let symbols = VecBuf<SymbolId>{};
    if (!hir.has_module_syntax || (bound.file_symbol as usize) >= bound.symbols.len) return symbols;
    for (exported of bound.symbols[bound.file_symbol as usize].exports) {
        symbols.insert_u32(exported);
        if ((exported as usize) >= bound.symbols.len) continue;
        for (decl of bound.symbols[exported as usize].decls) {
            switch (decl) {
                .ExportSpec spec => {
                    if ((spec as usize) < bound.export_spec_bindings.len) {
                        switch (bound.export_spec_bindings[spec as usize]) {
                            .Symbol local => { symbols.insert_u32(local); },
                            else => {},
                        }
                    }
                },
                .Var _ => { symbols.insert_u32(bound.declared_symbol(decl)); },
                .Fn _ => { symbols.insert_u32(bound.declared_symbol(decl)); },
                .Class _ => { symbols.insert_u32(bound.declared_symbol(decl)); },
                .Other _ => {},
            }
        }
    }
    return symbols;
}

/// Finds the first statement of a file that may call one of the file's functions, or pass one to other code.
struct FunctionUses {
    hir: HirView,
    bound: BoundView,
    exported: VecBuf<SymbolId>,
    variables_with_functions: VecBuf<SymbolId>,

    ~init() { _.exported.~init(); _.variables_with_functions.~init(); }

    static fn find_first(hir: HirView, bound: BoundView): u32 {
        let uses = FunctionUses{
            hir: hir, bound: bound,
            exported: exported_symbols(hir, bound),
            variables_with_functions: VecBuf<SymbolId>{},
        };
        for (sym of uses.exported.slice()) { if (uses.holds_function(sym)) return 0; }
        for (stmt of hir.body) { if (uses.is_default_function(stmt)) return 0; }
        let number: u32 = 1;
        for (stmt of hir.body) {
            if (uses.has_use(stmt)) return number;
            number += 1;
        }
        return RUNS_LATER;
    }

    fn is_default_function(statement: StmtId): bool {
        let value: ExprId = 0;
        switch (_.hir.stmts[statement as usize].kind) { .ExportDefault v => { value = v; }, else => return false }
        let stack = VecBuf<TreeNode>{};
        stack.push(TreeNode{ Expr: value });
        while (node := stack.pop()) {
            switch (node) { .Function _ => return true, .Class _ => return true, else => {} }
            push_children(_.hir, node, *stack);
        }
        return false;
    }

    fn has_use(*_, statement: StmtId): bool {
        let stack = VecBuf<TreeNode>{};
        const st = _.hir.stmts[statement as usize];
        switch (st.kind) {
            .Fn _ => {},
            .Class _ => return !st.moved_to_start,
            .Var decls => {
                for (did of decls) {
                    const decl = _.hir.var_decls[did as usize];
                    let is_ident_fn = false;
                    if (raw_init := decl.init) {
                        const init_id = _.hir.skip_type_assertions(raw_init);
                        switch (_.hir.pats[decl.pat as usize]) {
                            .Ident _ => { if (_.hir.exprs[init_id as usize].kind == .Fn) is_ident_fn = true; },
                            .Other => {},
                        }
                    }
                    if (is_ident_fn) {
                        const sym = _.bound.declared_symbol(Decl{ Var: decl.pat });
                        if (_.exported.contains_u32(sym)) return true;
                        _.variables_with_functions.insert_u32(sym);
                        continue;
                    }
                    stack.push(TreeNode{ Pattern: decl.pat });
                    if (init_id := decl.init) { stack.push(TreeNode{ Expr: init_id }); }
                }
            },
            else => { stack.push(TreeNode{ Stmt: statement }); },
        }
        while (node := stack.pop()) {
            const may_run: bool = switch (node) {
                .Function _ => true, .Class _ => true,
                .Expr e => _.may_run_function(e),
                .Stmt stmt => may_run_function_unnamed(_.hir, stmt),
                .Pattern _ => false,
            };
            if (may_run) return true;
            push_children(_.hir, node, *stack);
        }
        return false;
    }

    fn may_run_function(e: ExprId): bool {
        return switch (_.hir.exprs[e as usize].kind) {
            .Ident => _.names_function(e),
            .Call => _.bound.has_eval_scope(e),
            .Jsx, .JsxText, .ImportCall, .Fn, .Class, .Super,
            .PrivateIdentifier, .Yield, .NewTarget, .Missing => true,
            else => false,
        };
    }

    fn names_function(identifier: ExprId): bool {
        return switch (_.bound.binding(identifier)) {
            .Symbol sym => _.holds_function(sym),
            else => false,
        };
    }

    fn holds_function(symbol: SymbolId): bool {
        const kind = _.bound.binding_kind(symbol);
        if (kind == .Function || kind == .Class) return true;
        if (_.variables_with_functions.contains_u32(symbol)) return true;
        if ((symbol as usize) < _.bound.symbols.len) {
            for (d of _.bound.symbols[symbol as usize].decls) {
                switch (d) { .Fn _ => return true, .Class _ => return true, else => {} }
            }
        }
        return false;
    }
}

fn find_statements_of_reads(hir: HirView): VecBuf<u32> {
    let reads = VecBuf<u32>{};
    let i: usize = 0;
    while (i < hir.exprs.len) : (i += 1) { reads.push(0); }
    let stack = VecBuf<TreeNode>{};
    let number: u32 = 1;
    for (statement of hir.body) {
        stack.push(TreeNode{ Stmt: statement });
        while (node := stack.pop()) {
            let buf = reads.slice_mut();
            switch (node) {
                .Function _ => continue,
                .Expr e => {
                    if (buf[e as usize] == RUNS_LATER) { buf[e as usize] = 0; continue; }
                    if (hir.exprs[e as usize].kind == .Ident) { buf[e as usize] = number; }
                },
                .Class cls => {
                    for (mid of hir.classes[cls as usize].members) {
                        const member = hir.members[mid as usize];
                        if (init_id := member.init) {
                            if ((member.flags & FLAGS_STATIC) == 0) { buf[init_id as usize] = RUNS_LATER; }
                        }
                    }
                },
                else => {},
            }
            push_children(hir, node, *stack);
        }
        number += 1;
    }
    return reads;
}

pub struct RunOrder {
    statement_of_initializer: VecBuf<InitEntry> = VecBuf<InitEntry>{},
    statement_of_read: VecBuf<u32> = VecBuf<u32>{},
    has_reads: bool = false,
    first_function_use: u32? = null,

    ~init() { _.statement_of_initializer.~init(); _.statement_of_read.~init(); }

    static fn init_from_hir(hir: HirView): RunOrder {
        let inits = VecBuf<InitEntry>{};
        let number: u32 = 1;
        for (statement of hir.body) {
            switch (hir.stmts[statement as usize].kind) {
                .Var decls => {
                    for (did of decls) {
                        if (init_id := hir.var_decls[did as usize].init) {
                            inits.push(InitEntry{ expr: init_id, stmt_num: number });
                        }
                    }
                },
                else => {},
            }
            number += 1;
        }
        return RunOrder{ statement_of_initializer: move inits };
    }

    fn initializer_statement(initializer: ExprId): u32? {
        for (entry of _.statement_of_initializer.slice()) {
            if (entry.expr == initializer) return entry.stmt_num;
        }
        return null;
    }

    fn ensure_reads(*_, hir: HirView) {
        if (!_.has_reads) {
            _.statement_of_read = find_statements_of_reads(hir);
            _.has_reads = true;
        }
    }

    /// Like `is_read_behind`, for a read in a function too.
    fn is_initialized_at(*_, hir: HirView, bound: BoundView, read: ExprId, initializer: ExprId): bool {
        const initialized = _.initializer_statement(initializer) ?? return false;
        _.ensure_reads(hir);
        const stmt = _.statement_of_read.slice()[read as usize];
        if (stmt == 0) {
            const first = _.first_function_use ?? FunctionUses.find_first(hir, bound);
            _.first_function_use = first;
            return initialized < first;
        }
        return stmt >= initialized;
    }

    fn is_read_behind(*_, hir: HirView, read: ExprId, initializer: ExprId): bool {
        const initialized = _.initializer_statement(initializer) ?? return false;
        _.ensure_reads(hir);
        return _.statement_of_read.slice()[read as usize] >= initialized;
    }
}
