// Source: bun-v1.5.0 src/sema/check/aot/early_errors/patterns.rs | Eco: standalone
//! Early grammar checks for binding patterns, assignment patterns, and loop/unary targets.

pub type FileId = u32; pub type ExprId = u32; pub type PatId = u32;
pub type PropId = u32; pub type VarDeclId = u32; pub type StmtId = u32;
pub const EXPR_NONE: ExprId = 0xFFFF_FFFF; pub const RARE_ODD_TARGET: u32 = 1 << 0;
pub enum ForLoop: u8 { Of, In }
pub enum VarKind: u8 { Var, Let, Const, Using, AwaitUsing }
pub enum UnOp: u8 { PreInc, PreDec, PostInc, PostDec, Other }
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread }
pub struct Span { start: u32 = 0, len: u32 = 0 }
pub struct FileSpan { file: FileId, start: u32, end: u32 }
pub struct AssignInfo { has_op: bool, target: ExprId, value: ExprId }
pub struct UnaryInfo { op: UnOp, operand: ExprId }
pub union(enum) PatParent { None, Var: VarDeclId, Param: u32, Prop: u32, Elem: u32 }
pub union(enum) PatKind { Object: Span, Array: Span, Ident: u32, Missing }
pub union(enum) ExprKind { Object: Span, Array: Span, Assign: AssignInfo, Unary: UnaryInfo, Spread: ExprId, Missing, Other }
pub struct PatPropInfo { is_private: bool, is_rest: bool, has_key: bool, key_pos: u32, value: PatId, default_expr: ExprId }
pub struct PatElemInfo { is_rest: bool, pat: PatId, default_expr: ExprId }
pub struct ObjPropInfo { kind: PropKind, value: ExprId, pos: u32 }

/// Small inline worklist (`SmallVec<[ExprId; 8]>`) with RAII heap overflow cleanup.
pub struct PatternWorklist {
    inline_buf: [8]ExprId = [0, 0, 0, 0, 0, 0, 0, 0],
    heap_buf: []ExprId = [],
    len: usize = 0,

    fn push(*_, id: ExprId) {
        if (_.heap_buf.len == 0 && _.len < 8) { _.inline_buf[_.len] = id; _.len += 1; return; }
        if (_.len == _.heap_buf.len) {
            const new_cap: usize = if (_.heap_buf.len == 0) 16 else _.heap_buf.len * 2;
            const next = unsafe { std.heap.c_allocator.alloc(ExprId, new_cap) catch return };
            if (_.heap_buf.len == 0) @memcpy(next[0.._.len], _.inline_buf[0.._.len])
            else { @memcpy(next[0.._.len], _.heap_buf[0.._.len]); unsafe { std.heap.c_allocator.free(_.heap_buf); } }
            _.heap_buf = next;
        }
        _.heap_buf[_.len] = id;
        _.len += 1;
    }

    fn pop(*_): ExprId? {
        if (_.len == 0) return null;
        _.len -= 1;
        return if (_.heap_buf.len == 0) _.inline_buf[_.len] else _.heap_buf[_.len];
    }

    ~init() {
        if (_.heap_buf.len > 0) { unsafe { std.heap.c_allocator.free(_.heap_buf); } _.heap_buf = []; }
        _.len = 0;
    }
}

pub struct HirPatternsView {
    ctx: *!? = null,
    has_parse_diagnostics: *const fn (*!?) bool,
    rare_syntax: *const fn (*!?) u32,
    is_parenthesized: *const fn (*!?, ExprId) bool,
    expr_kind: *const fn (*!?, ExprId) ExprKind,
    expr_pos: *const fn (*!?, ExprId) u32,
    var_kind: *const fn (*!?, VarDeclId) VarKind,
    is_var_stmt: *const fn (*!?, StmtId) bool,
    pats_len: *const fn (*!?) usize,
    pat_kind: *const fn (*!?, PatId) PatKind,
    pat_prop: *const fn (*!?, u32) PatPropInfo,
    pat_elem: *const fn (*!?, u32) PatElemInfo,
    obj_prop: *const fn (*!?, PropId) ObjPropInfo,
    id_at: *const fn (*!?, Span, u32) ExprId,
}

pub struct BoundPatternsView {
    ctx: *!? = null,
    pat_parent: *const fn (*!?, usize) PatParent,
    var_stmt: *const fn (*!?, VarDeclId) StmtId?,
    is_reached: *const fn (*!?, ExprId) bool,
}

fn is_pattern(hir: HirPatternsView, e: ExprId): bool {
    const is_destr = switch (hir.expr_kind(hir.ctx, e)) {
        .Object, .Array => true,
        else => false,
    };
    return is_destr && !hir.is_parenthesized(hir.ctx, e);
}

fn is_lexical_declaration(hir: HirPatternsView, bound: BoundPatternsView, decl: VarDeclId): bool {
    const is_lex = switch (hir.var_kind(hir.ctx, decl)) {
        .Var => false,
        .Let, .Const, .Using, .AwaitUsing => true,
    };
    if (!is_lex) return false;
    if (stmt := bound.var_stmt(bound.ctx, decl)) return hir.is_var_stmt(hir.ctx, stmt);
    return false;
}

pub struct PatternEarlyErrorChecker {
    ctx: *!? = null,
    hir_of: *const fn (*!?, FileId) HirPatternsView,
    bound_of: *const fn (*!?, FileId) BoundPatternsView,
    assign_exprs_of: *const fn (*!?, FileId) []const ExprId,
    unary_exprs_of: *const fn (*!?, FileId) []const ExprId,
    check_grammar_let_const_name: *const fn (*!?, FileId, PatId),
    check_grammar_rest_element: *const fn (*!?, FileId, PatId, bool, bool, ExprId),
    check_reference_expression: *const fn (*!?, FileId, ExprId, u32, u32),
    span_of_token: *const fn (*!?, FileId, u32) FileSpan,
    early_error_at: *const fn (*!?, FileSpan, u32),
    early_error_on_prop: *const fn (*!?, FileId, PropId, u32),
    early_grammar_error_after: *const fn (*!?, FileId, u32, u8, u32),
    start_of_dots_before: *const fn (*!?, FileId, ExprId) u32?,
    start_of_equals_before: *const fn (*!?, FileId, ExprId) u32?,
    end_of_prop: *const fn (*!?, FileId, PropId) u32,
    end_of_expr: *const fn (*!?, FileId, ExprId) u32,

    fn check_binding_pattern_early_errors(*_, file: FileId) {
        const hir = _.hir_of(_.ctx, file);
        const bound = _.bound_of(_.ctx, file);
        if (hir.has_parse_diagnostics(hir.ctx)) return;
        const n = hir.pats_len(hir.ctx);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const pat_id: PatId = @intCast(i);
            switch (bound.pat_parent(bound.ctx, i)) {
                .None => continue,
                .Var decl => { if (is_lexical_declaration(hir, bound, decl)) _.check_grammar_let_const_name(_.ctx, file, pat_id); }
                .Param, .Prop, .Elem => {}
            }
            switch (hir.pat_kind(hir.ctx, pat_id)) {
                .Object props => {
                    let idx: u32 = 0;
                    while (idx < props.len) : (idx += 1) {
                        const prop = hir.pat_prop(hir.ctx, props.start + idx);
                        if (prop.is_private) _.early_error_at(_.ctx, _.span_of_token(_.ctx, file, prop.key_pos), 1003);
                        if (prop.is_rest) _.check_grammar_rest_element(_.ctx, file, prop.value, idx + 1 == props.len, prop.has_key, prop.default_expr);
                    }
                }
                .Array elems => {
                    let idx: u32 = 0;
                    while (idx < elems.len) : (idx += 1) {
                        const elem = hir.pat_elem(hir.ctx, elems.start + idx);
                        if (elem.is_rest) _.check_grammar_rest_element(_.ctx, file, elem.pat, idx + 1 == elems.len, false, elem.default_expr);
                    }
                }
                .Ident, .Missing => {}
            }
        }
    }

    fn check_loop_target_early_errors(*_, file: FileId, target: ExprId, for_loop: ForLoop) {
        if (is_pattern(_.hir_of(_.ctx, file), target)) _.check_assignment_pattern_early_errors(file, target)
        else if (for_loop == .In) _.check_reference_expression(_.ctx, file, target, 2406, 2780)
        else _.check_reference_expression(_.ctx, file, target, 2487, 2781);
    }

    fn check_target_early_errors(*_, file: FileId) {
        const hir = _.hir_of(_.ctx, file);
        const bound = _.bound_of(_.ctx, file);
        if ((hir.rare_syntax(hir.ctx) & RARE_ODD_TARGET) == 0) return;
        for (e of _.assign_exprs_of(_.ctx, file)) {
            if (!bound.is_reached(bound.ctx, e)) continue;
            switch (hir.expr_kind(hir.ctx, e)) {
                .Assign info => {
                    if (!info.has_op && is_pattern(hir, info.target)) _.check_assignment_pattern_early_errors(file, info.target)
                    else _.check_reference_expression(_.ctx, file, info.target, 2364, 2779);
                }
                else => {}
            }
        }
        for (e of _.unary_exprs_of(_.ctx, file)) {
            if (!bound.is_reached(bound.ctx, e)) continue;
            switch (hir.expr_kind(hir.ctx, e)) {
                .Unary info => {
                    if (info.op != .Other) _.check_reference_expression(_.ctx, file, info.operand, 2357, 2777);
                }
                else => {}
            }
        }
    }

    fn check_assignment_pattern_early_errors(*_, file: FileId, root: ExprId) {
        const hir = _.hir_of(_.ctx, file);
        let worklist = PatternWorklist{};
        worklist.push(root);
        while (e := worklist.pop()) {
            const unparen = !hir.is_parenthesized(hir.ctx, e);
            switch (hir.expr_kind(hir.ctx, e)) {
                .Object props => if (unparen) _.check_object_assignment_pattern(file, props, *worklist) else _.check_reference_expression(_.ctx, file, e, 2364, 2779),
                .Array elements => if (unparen) _.check_array_assignment_pattern(file, elements, *worklist) else _.check_reference_expression(_.ctx, file, e, 2364, 2779),
                .Assign info => { if (!unparen || info.has_op) _.check_reference_expression(_.ctx, file, e, 2364, 2779); }
                else => _.check_reference_expression(_.ctx, file, e, 2364, 2779),
            }
        }
    }

    fn check_object_assignment_pattern(*_, file: FileId, props: Span, worklist: *PatternWorklist) {
        const hir = _.hir_of(_.ctx, file);
        let i: u32 = 0;
        while (i < props.len) : (i += 1) {
            const p: PropId = props.start + i;
            const info = hir.obj_prop(hir.ctx, p);
            if (info.value == EXPR_NONE) continue;
            switch (info.kind) {
                .Init, .Shorthand => worklist.push(info.value),
                .Method, .Getter, .Setter => _.early_error_on_prop(_.ctx, file, p, 1136),
                .Spread => {
                    const end = _.end_of_prop(_.ctx, file, p);
                    if (i + 1 < props.len) {
                        const start = _.start_of_dots_before(_.ctx, file, info.value) ?? info.pos;
                        _.early_error_at(_.ctx, FileSpan{ file: file, start: start, end: end }, 2462);
                    } else {
                        _.early_grammar_error_after(_.ctx, file, end, ',', 1013);
                        const is_nested = switch (hir.expr_kind(hir.ctx, info.value)) {
                            .Object, .Array => true,
                            else => false,
                        };
                        if (!is_nested) _.check_reference_expression(_.ctx, file, info.value, 2701, 2778);
                    }
                }
            }
        }
    }

    fn check_array_assignment_pattern(*_, file: FileId, elements: Span, worklist: *PatternWorklist) {
        const hir = _.hir_of(_.ctx, file);
        let i: u32 = 0;
        while (i < elements.len) : (i += 1) {
            const element = hir.id_at(hir.ctx, elements, i);
            switch (hir.expr_kind(hir.ctx, element)) {
                .Spread rest => {
                    const end = _.end_of_expr(_.ctx, file, element);
                    if (i + 1 < elements.len) {
                        _.early_error_at(_.ctx, FileSpan{ file: file, start: hir.expr_pos(hir.ctx, element), end: end }, 2462);
                    } else {
                        let handled = false;
                        if (!hir.is_parenthesized(hir.ctx, rest)) {
                            switch (hir.expr_kind(hir.ctx, rest)) {
                                .Assign info => {
                                    if (!info.has_op) {
                                        handled = true;
                                        if (start := _.start_of_equals_before(_.ctx, file, info.value)) {
                                            _.early_error_at(_.ctx, FileSpan{ file: file, start: start, end: start + 1 }, 1186);
                                        }
                                    }
                                }
                                else => {}
                            }
                        }
                        if (!handled) {
                            _.early_grammar_error_after(_.ctx, file, end, ',', 1013);
                            worklist.push(rest);
                        }
                    }
                }
                .Missing => {}
                else => worklist.push(element),
            }
        }
    }
}
