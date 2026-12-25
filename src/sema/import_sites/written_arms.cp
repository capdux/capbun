// Source: bun-v1.5.0 src/sema/import_sites/written_arms.rs | Eco: standalone
//! Collects string specifier arms read or written by the transpiler/bundler at an import site.

pub type Atom = u32;
pub type ExprId = u32;
pub type SymbolId = u32;

pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;

pub enum ImportSiteKind: u8 {
    Require,
    ImportMetaRequire,
    ImportCall,
    Other,
}

pub struct ImportSite {
    kind: ImportSiteKind = .Other,
    specifier_node: ExprId = EXPR_NONE,
}

pub enum BinOp: u8 {
    Or,
    Nullish,
    Other,
}

pub enum ExprKindTag: u8 {
    Cond,
    Binary,
    Ident,
    Other,
}

pub struct ExprInfo {
    kind: ExprKindTag = .Other,
    op: BinOp = .Other,
    left: ExprId = EXPR_NONE,
    right: ExprId = EXPR_NONE,
}

pub struct SmallAtomVec {
    inline_buf: [2]Atom = [0, 0],
    heap_ptr: ([*]Atom!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn slice(): []const Atom {
        if (p := _.heap_ptr) return unsafe { p[0.._.len_val] };
        return _.inline_buf[0.._.len_val];
    }

    fn push(*_, atom: Atom) {
        if (_.cap_val == 0 && _.len_val < 2) {
            _.inline_buf[_.len_val] = atom;
            _.len_val += 1;
            return;
        }
        if (_.cap_val == 0) {
            const new_cap: usize = 4;
            unsafe {
                let mem = std.heap.c_allocator.alloc(Atom, new_cap) catch @panic("OOM");
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) mem[i] = _.inline_buf[i];
                _.heap_ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        } else if (_.len_val == _.cap_val) {
            const new_cap = _.cap_val * 2;
            unsafe {
                if (p := _.heap_ptr) {
                    const mem = std.heap.c_allocator.realloc(p[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.heap_ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            if (_.heap_ptr != null) {
                let p = _.heap_ptr.?;
                p[_.len_val] = atom;
            }
        }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.heap_ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.heap_ptr = null;
            _.cap_val = 0;
        }
        _.len_val = 0;
    }
}

struct ExprStack {
    inline_buf: [4]ExprId = [0, 0, 0, 0],
    heap_ptr: ([*]ExprId!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn push(*_, expr: ExprId) {
        if (_.cap_val == 0 && _.len_val < 4) {
            _.inline_buf[_.len_val] = expr;
            _.len_val += 1;
            return;
        }
        if (_.cap_val == 0) {
            const new_cap: usize = 8;
            unsafe {
                let mem = std.heap.c_allocator.alloc(ExprId, new_cap) catch @panic("OOM");
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) mem[i] = _.inline_buf[i];
                _.heap_ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        } else if (_.len_val == _.cap_val) {
            const new_cap = _.cap_val * 2;
            unsafe {
                if (p := _.heap_ptr) {
                    const mem = std.heap.c_allocator.realloc(p[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.heap_ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            if (_.heap_ptr != null) {
                let p = _.heap_ptr.?;
                p[_.len_val] = expr;
            }
        }
        _.len_val += 1;
    }

    fn pop(*_): ExprId? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        if (p := _.heap_ptr) return unsafe { p[_.len_val] };
        return _.inline_buf[_.len_val];
    }

    ~init() {
        if (p := _.heap_ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.heap_ptr = null;
            _.cap_val = 0;
        }
        _.len_val = 0;
    }
}

struct SmallSymbolVec {
    inline_buf: [2]SymbolId = [0, 0],
    heap_ptr: ([*]SymbolId!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn contains(sym: SymbolId): bool {
        let i: usize = 0;
        if (p := _.heap_ptr) {
            while (i < _.len_val) : (i += 1) {
                if (unsafe { p[i] } == sym) return true;
            }
            return false;
        }
        while (i < _.len_val) : (i += 1) {
            if (_.inline_buf[i] == sym) return true;
        }
        return false;
    }

    fn push(*_, sym: SymbolId) {
        if (_.cap_val == 0 && _.len_val < 2) {
            _.inline_buf[_.len_val] = sym;
            _.len_val += 1;
            return;
        }
        if (_.cap_val == 0) {
            const new_cap: usize = 4;
            unsafe {
                let mem = std.heap.c_allocator.alloc(SymbolId, new_cap) catch @panic("OOM");
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) mem[i] = _.inline_buf[i];
                _.heap_ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        } else if (_.len_val == _.cap_val) {
            const new_cap = _.cap_val * 2;
            unsafe {
                if (p := _.heap_ptr) {
                    const mem = std.heap.c_allocator.realloc(p[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.heap_ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            if (_.heap_ptr != null) {
                let p = _.heap_ptr.?;
                p[_.len_val] = sym;
            }
        }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.heap_ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.heap_ptr = null;
            _.cap_val = 0;
        }
        _.len_val = 0;
    }
}

pub type OptAtom = Atom?;
pub type OptSymbolId = SymbolId?;
pub type OptExprId = ExprId?;
pub const SitePredFn = *const fn (*!?, ImportSiteKind) bool;
pub const SkipTypeAssertionsFn = *const fn (*!?, ExprId) ExprId;
pub const ExprPredFn = *const fn (*!?, ExprId) bool;
pub const ConstantStringFn = *const fn (*!?, ExprId) OptAtom;
pub const ExprInfoFn = *const fn (*!?, ExprId) ExprInfo;
pub const BindingSymbolFn = *const fn (*!?, ExprId) OptSymbolId;
pub const StableBindingFn = *const fn (*!?, SymbolId) bool;
pub const BindingInitExprFn = *const fn (*!?, SymbolId) OptExprId;

pub struct WrittenArmsView {
    ctx: *!? = null,
    is_linked_by_bundler: SitePredFn,
    is_name_read_by_transpiler: SitePredFn,
    skip_type_assertions: SkipTypeAssertionsFn,
    is_dead_expr: ExprPredFn,
    is_constant_under_minify_syntax: ExprPredFn,
    constant_string: ConstantStringFn,
    expr_info: ExprInfoFn,
    binding_symbol: BindingSymbolFn,
    is_stable_binding: StableBindingFn,
    binding_init_expr: BindingInitExprFn,
}

pub fn findNamesReadByTranspiler(view: WrittenArmsView, site: ImportSite): SmallAtomVec {
    if (site.specifier_node == EXPR_NONE
        || !view.is_linked_by_bundler(view.ctx, site.kind)
        || !view.is_name_read_by_transpiler(view.ctx, site.kind))
    {
        return SmallAtomVec{};
    }
    return findNamesFoldedByTranspiler(view, site.specifier_node);
}

pub fn findNamesFoldedByTranspiler(view: WrittenArmsView, name: ExprId): SmallAtomVec {
    let names = SmallAtomVec{};
    let pending = ExprStack{};
    pending.push(name);
    while (raw_expr := pending.pop()) {
        const expr = view.skip_type_assertions(view.ctx, raw_expr);
        if (view.is_dead_expr(view.ctx, expr)) continue;
        if (!view.is_constant_under_minify_syntax(view.ctx, expr)) {
            const info = view.expr_info(view.ctx, expr);
            if (info.kind == .Cond) {
                pending.push(info.left);
                pending.push(info.right);
            }
            continue;
        }
        if (text := view.constant_string(view.ctx, expr)) {
            names.push(text);
        }
    }
    return names;
}

pub fn findWrittenArms(view: WrittenArmsView, site: ImportSite): SmallAtomVec {
    const loads = site.kind == .Require
        || site.kind == .ImportMetaRequire
        || site.kind == .ImportCall;
    if (!loads) return SmallAtomVec{};

    let arms = SmallAtomVec{};
    let followed = SmallSymbolVec{};
    let pending = ExprStack{};
    pending.push(site.specifier_node);
    while (raw_expr := pending.pop()) {
        const expr = view.skip_type_assertions(view.ctx, raw_expr);
        if (view.is_dead_expr(view.ctx, expr)) continue;
        if (text := view.constant_string(view.ctx, expr)) {
            arms.push(text);
            continue;
        }
        const info = view.expr_info(view.ctx, expr);
        if (info.kind == .Cond) {
            pending.push(info.left);
            pending.push(info.right);
        } else if (info.kind == .Binary && (info.op == .Or || info.op == .Nullish)) {
            pending.push(info.left);
            pending.push(info.right);
        } else if (info.kind == .Ident) {
            if (sym := view.binding_symbol(view.ctx, expr)) {
                if (view.is_stable_binding(view.ctx, sym) && !followed.contains(sym)) {
                    if (val := view.binding_init_expr(view.ctx, sym)) {
                        followed.push(sym);
                        pending.push(val);
                    }
                }
            }
        }
    }
    return arms;
}
