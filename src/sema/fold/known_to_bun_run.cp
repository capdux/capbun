// Source: bun-v1.5.0 src/sema/fold/known_to_bun_run.rs | Eco: standalone
//! Constant-folding knowledge rules matching what `bun run` folds vs build-only folding.

pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32; pub type VarDeclId = u32;
pub type EnumId = u32; pub type EnumMemberId = u32; pub type SwitchCaseId = u32;
pub type CallId = u32; pub type BranchesId = u32;

pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const ATOM_EMPTY: Atom = 0;
pub const ATOM_RESOLVE: Atom = 1;
pub const ATOM_HOT: Atom = 2;
pub const ATOM_CONSTRUCTOR: Atom = 3;

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,

    fn slice(): []const T { return if (_.len == 0) [] else unsafe { _.ptr.?[0.._.len] }; }

    fn reserve(*_, extra: usize) {
        const need = _.len + extra;
        if (need <= _.cap) return;
        let nc = if (_.cap == 0) 8 else _.cap;
        while (nc < need) nc *= 2;
        unsafe {
            const mem = if (_.cap == 0) std.heap.c_allocator.alloc(T, nc) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap = mem.len;
        }
    }

    fn push(*_, item: T) {
        if (_.len == _.cap) _.reserve(1);
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }

    fn fill(*_, count: usize, val: T) {
        _.reserve(count);
        let i: usize = 0;
        while (i < count) : (i += 1) unsafe { _.ptr.?[i] = val; }
        _.len = count;
    }

    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub enum BinOp: u8 {
    Add, Sub, Mul, Div, Rem, Pow, Shl, Shr, UShr, BitAnd, BitOr, BitXor,
    Lt, Le, Gt, Ge, EqEq, NotEq, EqEqEq, NotEqEq, InOp, Instanceof,
    And, Or, Nullish, Comma,
}

pub enum UnOp: u8 { Plus, Minus, BitNot, Not, Typeof, Void, Delete }
pub enum CommonJsVariable: u8 { Require, Exports, Module }
pub enum Effects: u8 { None, LeftOutByBunRun, LeftOutUnderMinifySyntax, Unknown }

pub union(enum) ConstantVal { Undefined, Null, Boolean: bool, Number: f64, String: Atom, BigInt: u64 }

pub union(enum) EvalValue {
    Known: ConstantVal,
    Unknown,

    fn isNumber(): bool {
        return switch (_) { .Known c => switch (c) { .Number => true, else => false }, .Unknown => false };
    }

    fn isBooleanOrFiniteNumber(): bool {
        return switch (_) {
            .Known c => switch (c) { .Boolean => true, .Number n => std.math.isFinite(n), else => false },
            .Unknown => false,
        };
    }
}

pub struct Folded { value: EvalValue = .Unknown, effects: Effects = .Unknown }
pub union(enum) DefineValue { Constant: ConstantVal, Data: u32 }
pub union(enum) Parent { None, Expr: ExprId, Stmt: StmtId, VarInit: VarDeclId, EnumInit: EnumMemberId }
pub struct Branches { yes: ExprId = 0, no: ExprId = 0 }
pub struct CallData { callee: ExprId = 0 }
pub struct SpanRange { start: u32 = 0, len: u32 = 0 }
pub struct RegexData { pattern: Atom = 0, flags: Atom = 0 }
pub struct DotData { object: ExprId = 0, key: Atom = 0 }
pub struct IndexData { object: ExprId = 0, index: ExprId = 0 }
pub struct UnaryData { op: UnOp = .Plus, operand: ExprId = 0 }
pub struct BinaryData { op: BinOp = .Add, left: ExprId = 0, right: ExprId = 0 }
pub struct AssignData { op: BinOp? = null }
pub struct CondData { test_expr: ExprId = 0, branches: BranchesId = 0 }

pub union(enum) ExprKind {
    String: Atom, Ident: Atom, BigInt: u64, Regex: RegexData, Template: SpanRange,
    Dot: DotData, Index: IndexData, Unary: UnaryData, Binary: BinaryData,
    Assign: AssignData, Cond: CondData, Call: CallId, New, ImportCall,
    ImportMeta, Fn, Class, Object, Array, TypeAssert: ExprId, Other,
}

pub struct HirExpr { kind: ExprKind = .Other, pos: u32 = 0, end: u32 = 0 }
pub union(enum) StmtKind { Switch: SpanRange, Other }
pub struct HirStmt { kind: StmtKind = .Other }
pub struct SwitchCase { end: u32 = 0 }
pub struct HirEnum { stmt: StmtId = 0 }
pub struct MemberKeyResult { object: ExprId = 0, name: Atom = 0 }

pub struct HirView {
    text: string = "",
    exprs: []const HirExpr = [],
    stmts: []const HirStmt = [],
    cases: []const SwitchCase = [],
    enums: []const HirEnum = [],
    calls: []const CallData = [],
    branches_list: []const Branches = [],
    id_pool: []const ExprId = [],

    fn skipTypeAssertions(start: ExprId): ExprId {
        let e = start;
        while (@as(usize, e) < _.exprs.len) {
            switch (_.exprs[@as(usize, e)].kind) {
                .TypeAssert inner => { e = inner; },
                else => break,
            }
        }
        return e;
    }

    fn memberKey(e: ExprId): MemberKeyResult? {
        const idx: usize = @as(usize, e);
        if (idx >= _.exprs.len) return null;
        return switch (_.exprs[idx].kind) {
            .Dot d => MemberKeyResult{ object: d.object, name: d.key },
            else => null,
        };
    }
}

pub struct BoundView {
    expr_parents: []const Parent = [],
    stmt_parents: []const Parent = [],
    var_stmt: []const StmtId = [],
    enum_member_owner: []const EnumId = [],
    free_require_exprs: []const bool = [],

    fn parentOfExpr(e: ExprId): Parent {
        const idx: usize = @as(usize, e);
        return if (idx < _.expr_parents.len) _.expr_parents[idx] else .None;
    }

    fn parentOfStmt(s: StmtId): Parent {
        const idx: usize = @as(usize, s);
        return if (idx < _.stmt_parents.len) _.stmt_parents[idx] else .None;
    }

    fn isFreeRequire(e: ExprId): bool {
        const idx: usize = @as(usize, e);
        return idx < _.free_require_exprs.len && _.free_require_exprs[idx];
    }
}

pub struct PositionSet {
    bits: VecBuf<u64> = VecBuf<u64>{},
    count: usize = 0,

    static fn init(count: usize): PositionSet {
        let bits = VecBuf<u64>{};
        bits.fill((count + 63) / 64, 0);
        return PositionSet{ bits: move bits, count: count };
    }

    ~init() { _.bits.~init(); }

    fn insert(*_, idx: usize) {
        if (idx >= _.count) return;
        unsafe { _.bits.ptr.?[idx / 64] |= (@as(u64, 1) << @as(u6, @intCast(idx % 64))); }
    }

    fn contains(idx: usize): bool {
        if (idx >= _.count) return false;
        return (unsafe { _.bits.ptr.?[idx / 64] } & (@as(u64, 1) << @as(u6, @intCast(idx % 64)))) != 0;
    }
}

pub struct ExcludedOperand {
    operand: ExprId = 0,
    is_excluded_by_bun_run: bool = false,
    is_excluded_under_minify_syntax: bool = false,
}

pub struct FolderInputs {
    minifies_syntax: bool = false,
    held_to_minified_syntax: bool = false,
    patterns_prototype_locked: bool = false,
}

pub struct Evaluator {
    atoms: []const string = [],

    fn isNullish(val: ConstantVal): bool { return switch (val) { .Undefined, .Null => true, else => false }; }
    fn isString(val: ConstantVal): bool { return switch (val) { .String => true, else => false }; }
    fn isAscii(val: ConstantVal): bool {
        switch (val) {
            .String a => {
                const idx: usize = @as(usize, a);
                if (idx >= _.atoms.len) return true;
                for (b of _.atoms[idx]) if (b >= 0x80) return false;
                return true;
            },
            else => return true,
        }
    }
    fn isComputedByBunRun(op: BinOp, left: ConstantVal, right: ConstantVal): bool {
        * = left; * = right;
        return switch (op) { .InOp, .Instanceof => false, else => true };
    }
}

pub fn isLogical(op: BinOp): bool { return op == .And || op == .Or || op == .Nullish; }

pub fn isComputedOnlyAmongConstants(op: BinOp): bool {
    return switch (op) {
        .Add, .Sub, .Mul, .Div, .Rem, .Pow,
        .Shl, .Shr, .UShr, .BitAnd, .BitOr, .BitXor,
        .Lt, .Le, .Gt, .Ge => true,
        .EqEq, .NotEq, .EqEqEq, .NotEqEq,
        .InOp, .Instanceof, .And, .Or, .Nullish, .Comma => false,
    };
}

pub struct Folder {
    hir: HirView = HirView{},
    bound: BoundView = BoundView{},
    inputs: FolderInputs = FolderInputs{},
    evaluator: Evaluator = Evaluator{},
    assumes_minify_syntax: bool = false,
    folded_by_build_alone: PositionSet,
    folded_under_minify_syntax: PositionSet,
    conditions_told_by_shape: PositionSet,
    conditions_told_under_minify_syntax: PositionSet,
    numbers_of_parser: PositionSet,
    places_always_computed: PositionSet,
    places_computed_ready: bool = false,
    folded_table: []const Folded = [],
    conditions: []const (bool?) = [],
    nullish_logical_results: VecBuf<bool?> = VecBuf<bool?>{},
    written_in_place: []const (ExprId?) = [],
    enum_written_in_place: []const bool = [],
    removed_if_unused: []const bool = [],
    always_string: []const bool = [],
    constant_prefix_stmts: []const bool = [],
    user_defined_values: []const (DefineValue?) = [],
    assignment_targets: []const bool = [],
    excluded_operands: VecBuf<ExcludedOperand> = VecBuf<ExcludedOperand>{},

    static fn init(expr_count: usize): Folder {
        let nullish = VecBuf<bool?>{};
        nullish.fill(expr_count, null);
        return Folder{
            folded_by_build_alone: PositionSet.init(expr_count),
            folded_under_minify_syntax: PositionSet.init(expr_count),
            conditions_told_by_shape: PositionSet.init(expr_count),
            conditions_told_under_minify_syntax: PositionSet.init(expr_count),
            numbers_of_parser: PositionSet.init(expr_count),
            places_always_computed: PositionSet.init(expr_count),
            nullish_logical_results: move nullish,
        };
    }

    ~init() {
        _.folded_by_build_alone.~init(); _.folded_under_minify_syntax.~init();
        _.conditions_told_by_shape.~init(); _.conditions_told_under_minify_syntax.~init();
        _.numbers_of_parser.~init(); _.places_always_computed.~init();
        _.nullish_logical_results.~init(); _.excluded_operands.~init();
    }

    fn foldedOf(e: ExprId): Folded { const i = @as(usize, e); return if (i < _.folded_table.len) _.folded_table[i] else Folded{}; }
    fn conditionOf(e: ExprId): bool? { const i = @as(usize, e); return if (i < _.conditions.len) _.conditions[i] else null; }
    fn isNullishOf(e: ExprId): bool? { return switch (_.foldedOf(e).value) { .Known c => _.evaluator.isNullish(c), .Unknown => null }; }
    fn isAlwaysString(e: ExprId): bool { const i = @as(usize, e); return i < _.always_string.len && _.always_string[i]; }
    fn isEnumMemberWrittenInPlace(e: ExprId): bool { const i = @as(usize, e); return i < _.enum_written_in_place.len && _.enum_written_in_place[i]; }
    fn isRemovedIfUnusedByBunRun(e: ExprId): bool { const i = @as(usize, e); return i < _.removed_if_unused.len && _.removed_if_unused[i]; }
    fn removesUnusedValue(e: ExprId): bool { return _.isRemovedIfUnusedByBunRun(e); }
    fn isAssignmentTarget(e: ExprId): bool { const i = @as(usize, e); return i < _.assignment_targets.len && _.assignment_targets[i]; }
    fn markFoldedByBuildAlone(*_, e: ExprId) { _.folded_by_build_alone.insert(@as(usize, e)); }
    fn minifiesSyntax(): bool { return _.inputs.minifies_syntax || _.assumes_minify_syntax; }

    fn isFoldedByBunRun(e: ExprId): bool {
        const i = @as(usize, e);
        return !_.folded_by_build_alone.contains(i) || (_.assumes_minify_syntax && _.folded_under_minify_syntax.contains(i));
    }

    fn markFoldedUnderMinifySyntaxAlone(*_, e: ExprId) {
        if (!_.inputs.minifies_syntax) { _.markFoldedByBuildAlone(e); _.folded_under_minify_syntax.insert(@as(usize, e)); }
    }

    fn noteFoldUnderMinifySyntax(*_, e: ExprId, val: EvalValue) {
        const idx: usize = @as(usize, e);
        const is_add = if (idx < _.hir.exprs.len) switch (_.hir.exprs[idx].kind) {
            .Binary b => b.op == .Add,
            else => false,
        } else false;
        const is_known = switch (val) { .Known => true, .Unknown => false };
        if (_.inputs.minifies_syntax || !(is_add || is_known || _.conditionOf(e) != null)) return;
        const prev = _.assumes_minify_syntax;
        _.assumes_minify_syntax = true;
        const no_build_only = !_.hasOperandFoldedByBuildAlone(e);
        const by_shape = _.tellsConditionByShape(e);
        _.assumes_minify_syntax = prev;
        if (no_build_only) {
            _.folded_under_minify_syntax.insert(idx);
        } else if (by_shape) {
            _.conditions_told_under_minify_syntax.insert(idx);
        }
    }

    fn isConditionToldByShape(e: ExprId): bool {
        const i = @as(usize, e);
        return _.conditions_told_by_shape.contains(i) || (_.assumes_minify_syntax && _.conditions_told_under_minify_syntax.contains(i));
    }
    fn computesWithConstants(*_, e: ExprId): bool {
        if (_.minifiesSyntax()) return true;
        _.ensurePlacesAlwaysComputed();
        return _.places_always_computed.contains(@as(usize, e));
    }

    fn ensurePlacesAlwaysComputed(*_) {
        if (_.places_computed_ready) return;
        _.places_computed_ready = true;
        let idx = _.hir.exprs.len;
        while (idx > 0) {
            idx -= 1;
            const e: ExprId = @as(ExprId, @intCast(idx));
            let is_computed = false;
            switch (_.bound.parentOfExpr(e)) {
                .EnumInit => { is_computed = true; },
                .Expr parent => {
                    if (parent != NONE_ID) {
                        is_computed = _.places_always_computed.contains(@as(usize, parent))
                            || _.isOperandOfLoader(parent, e);
                    }
                },
                else => {},
            }
            if (is_computed) _.places_always_computed.insert(idx);
        }
        _.addPlacesBehindImports();
    }

    fn addPlacesBehindImports(*_) {
        let switched_on_by: usize? = null;
        let idx: usize = 0;
        while (idx < _.hir.exprs.len) : (idx += 1) {
            const expr = _.hir.exprs[idx];
            const parent = _.bound.parentOfExpr(@as(ExprId, @intCast(idx)));
            if (import_idx := switched_on_by) {
                _.places_always_computed.insert(idx);
                let holds_in_args = false;
                switch (expr.kind) {
                    .Call call_id => {
                        const ci: usize = @as(usize, call_id);
                        if (ci < _.hir.calls.len && @as(usize, _.hir.calls[ci].callee) < import_idx) {
                            holds_in_args = true;
                        }
                    },
                    else => {},
                }
                const holds_import = expr.pos <= _.hir.exprs[import_idx].pos;
                const is_enum_init = switch (parent) { .EnumInit => true, else => false };
                if (holds_in_args || (holds_import && is_enum_init)) switched_on_by = null;
            } else {
                const is_import_call = switch (expr.kind) { .ImportCall => true, else => false };
                const has_parent = switch (parent) { .None => false, else => true };
                if (is_import_call && has_parent) switched_on_by = idx;
            }
        }
    }

    fn isOperandOfLoader(call: ExprId, operand: ExprId): bool {
        const idx: usize = @as(usize, call);
        if (idx >= _.hir.exprs.len) return false;
        switch (_.hir.exprs[idx].kind) {
            .ImportCall => return true,
            .Call call_id => {
                const ci: usize = @as(usize, call_id);
                if (ci >= _.hir.calls.len) return false;
                const raw_callee = _.hir.calls[ci].callee;
                if (raw_callee == operand) return false;
                const callee = _.hir.skipTypeAssertions(raw_callee);
                if (mk := _.hir.memberKey(callee)) {
                    return mk.name == ATOM_RESOLVE && _.bound.isFreeRequire(_.hir.skipTypeAssertions(mk.object));
                }
                return _.bound.isFreeRequire(callee);
            },
            else => return false,
        }
    }

    fn hasUnknownEffects(folded: Folded): bool {
        return switch (folded.effects) {
            .Unknown => true,
            .LeftOutUnderMinifySyntax => !_.minifiesSyntax(),
            else => false,
        };
    }

    fn canBeConstValue(init_expr: ExprId): bool {
        const folded = _.foldedOf(init_expr);
        const val = switch (folded.value) { .Known c => c, .Unknown => return false };
        if (_.hasUnknownEffects(folded)) return false;
        return switch (val) {
            .Undefined, .Null, .Boolean, .Number => true,
            .BigInt => false,
            .String text => _.isKeptInOnePiece(init_expr, text),
        };
    }

    fn isKeptInOnePiece(expression: ExprId, text: Atom): bool {
        let e = expression;
        while (true) {
            e = _.hir.skipTypeAssertions(e);
            const idx: usize = @as(usize, e);
            if (idx >= _.hir.exprs.len) return false;
            let next_expr: ExprId? = null;
            switch (_.hir.exprs[idx].kind) {
                .String, .Ident, .Unary => return true,
                .Template span => return span.len == 0 || _.evaluator.isAscii(ConstantVal{ String: text }),
                .Dot, .Index => {
                    if (idx < _.written_in_place.len) {
                        if (w := _.written_in_place[idx]) { next_expr = w; } else return true;
                    } else return true;
                },
                .Cond cond => {
                    const bi: usize = @as(usize, cond.branches);
                    if (bi < _.hir.branches_list.len) {
                        if (truthy := _.conditionOf(cond.test_expr)) {
                            const br = _.hir.branches_list[bi];
                            next_expr = if (truthy) br.yes else br.no;
                        }
                    }
                },
                .Binary bin => {
                    let takes_right: bool? = null;
                    if (bin.op == .Comma) takes_right = true
                    else if (bin.op == .And) takes_right = _.conditionOf(bin.left)
                    else if (bin.op == .Or) { if (t := _.conditionOf(bin.left)) takes_right = !t; }
                    else if (bin.op == .Nullish) takes_right = _.isNullishOf(bin.left);
                    if (tr := takes_right) next_expr = if (tr) bin.right else bin.left;
                },
                else => {},
            }
            if (w := next_expr) { e = w; } else return false;
        }
    }

    fn isHotOfImportMeta(e: ExprId): bool {
        if (mk := _.hir.memberKey(e)) {
            if (mk.name != ATOM_HOT) return false;
            const oi: usize = @as(usize, _.hir.skipTypeAssertions(mk.object));
            if (oi >= _.hir.exprs.len) return false;
            return switch (_.hir.exprs[oi].kind) { .ImportMeta => true, else => false };
        }
        return false;
    }

    fn findTextWrittenForConstructor(e: ExprId): string? {
        const clean = _.hir.skipTypeAssertions(e);
        const idx: usize = @as(usize, clean);
        if (idx >= _.hir.exprs.len) return null;
        const is_dot = switch (_.hir.exprs[idx].kind) { .Dot => true, else => false };
        if (!is_dot) return null;
        if (mk := _.hir.memberKey(clean)) {
            if (mk.name != ATOM_CONSTRUCTOR) return null;
            const oi: usize = @as(usize, _.hir.skipTypeAssertions(mk.object));
            if (oi >= _.hir.exprs.len) return null;
            return switch (_.hir.exprs[oi].kind) {
                .String => "function String() { [native code] }",
                .Regex => "function RegExp() { [native code] }",
                else => null,
            };
        }
        return null;
    }

    fn findTextOfPattern(e: ExprId): EvalValue? {
        const by_transpiler = _.inputs.held_to_minified_syntax;
        if (_.findTextWrittenForConstructor(e) != null) {
            if (!by_transpiler) return null;
            return EvalValue{ Known: ConstantVal{ String: ATOM_CONSTRUCTOR } };
        }
        const idx: usize = @as(usize, _.hir.skipTypeAssertions(e));
        if (idx >= _.hir.exprs.len) return null;
        switch (_.hir.exprs[idx].kind) {
            .Regex r => {
                const fi: usize = @as(usize, r.flags);
                let flags_sorted = true;
                if (fi < _.evaluator.atoms.len) {
                    const bytes = _.evaluator.atoms[fi];
                    let i: usize = 1;
                    while (i < bytes.len) : (i += 1) {
                        if (bytes[i] < bytes[i - 1]) { flags_sorted = false; break; }
                    }
                }
                if (!by_transpiler && !(flags_sorted && _.inputs.patterns_prototype_locked)) return null;
                return EvalValue{ Known: ConstantVal{ String: r.pattern } };
            },
            else => return null,
        }
    }

    fn isEmptyStringExpr(e: ExprId): bool {
        const i = @as(usize, e);
        return i < _.hir.exprs.len && switch (_.hir.exprs[i].kind) { .String a => a == ATOM_EMPTY, else => false };
    }
    fn isTextExpr(e: ExprId): bool {
        if (_.isAlwaysString(e)) return true;
        const i = @as(usize, e);
        return i < _.hir.exprs.len && switch (_.hir.exprs[i].kind) {
            .Binary b => b.op == .Add && (_.isAlwaysString(b.left) || _.isAlwaysString(b.right)),
            else => false,
        };
    }
    fn findTextJoinedWithNothing(left: ExprId, right: ExprId): ExprId? {
        if (_.isEmptyStringExpr(right) && _.isTextExpr(left)) return left;
        if (_.isEmptyStringExpr(left) && _.isTextExpr(right)) return right;
        return null;
    }
    fn isTextInPieces(e: ExprId): bool {
        return switch (_.foldedOf(e).value) {
            .Known c => switch (c) { .String text => !_.isKeptInOnePiece(e, text), else => false },
            .Unknown => false,
        };
    }

    fn isInConstantPrefix(init_expr: ExprId): bool {
        switch (_.bound.parentOfExpr(init_expr)) {
            .VarInit decl => {
                const di: usize = @as(usize, decl);
                if (di >= _.bound.var_stmt.len) return false;
                const si: usize = @as(usize, _.bound.var_stmt[di]);
                return si < _.constant_prefix_stmts.len && _.constant_prefix_stmts[si];
            },
            else => return false,
        }
    }

    fn isInLaterCase(ident: ExprId, init_expr: ExprId): bool {
        switch (_.bound.parentOfExpr(init_expr)) {
            .VarInit decl => {
                const di: usize = @as(usize, decl);
                if (di >= _.bound.var_stmt.len) return false;
                switch (_.bound.parentOfStmt(_.bound.var_stmt[di])) {
                    .Stmt parent => {
                        const pi: usize = @as(usize, parent);
                        if (pi >= _.hir.stmts.len) return false;
                        switch (_.hir.stmts[pi].kind) {
                            .Switch cases => {
                                const init_end = _.hir.exprs[@as(usize, init_expr)].end;
                                const ident_end = _.hir.exprs[@as(usize, ident)].end;
                                let ci: u32 = 0;
                                while (ci < cases.len) : (ci += 1) {
                                    const case_end = _.hir.cases[@as(usize, cases.start + ci)].end;
                                    if (case_end >= init_end) return ident_end > case_end;
                                }
                            },
                            else => {},
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
        return false;
    }

    fn isInEnumBeside(ident: ExprId, init_expr: ExprId): bool {
        let decl_id: VarDeclId = 0;
        switch (_.bound.parentOfExpr(init_expr)) { .VarInit decl => { decl_id = decl; }, else => return false }
        if (_.hir.enums.len == 0) return false;
        let e = ident;
        let member_id: EnumMemberId = 0;
        while (true) {
            switch (_.bound.parentOfExpr(e)) {
                .Expr parent => { if (parent == NONE_ID) return false; e = parent; },
                .EnumInit member => { member_id = member; break; },
                else => return false,
            }
        }
        const owner = _.bound.enum_member_owner[@as(usize, member_id)];
        const p1 = _.bound.parentOfStmt(_.hir.enums[@as(usize, owner)].stmt);
        const p2 = _.bound.parentOfStmt(_.bound.var_stmt[@as(usize, decl_id)]);
        return switch (p1) {
            .Stmt s1 => switch (p2) { .Stmt s2 => s1 == s2, else => false },
            .None => switch (p2) { .None => true, else => false },
            else => false,
        };
    }

    fn isTruthyInBunRun(e: ExprId): bool? {
        if (cond := _.conditionOf(e)) {
            if (_.isFoldedByBunRun(e) || _.isConditionToldByShape(e)) return cond;
        }
        return null;
    }

    fn isTestTruthyInBunRun(test_expr: ExprId): bool? {
        let e = test_expr;
        let is_negated = false;
        while (true) {
            e = _.hir.skipTypeAssertions(e);
            if (truthy := _.isTruthyInBunRun(e)) return truthy != is_negated;
            const idx: usize = @as(usize, e);
            if (idx >= _.hir.exprs.len) return null;
            switch (_.hir.exprs[idx].kind) {
                .Unary u => {
                    if (u.op == .Not) { is_negated = !is_negated; e = u.operand; } else return null;
                },
                .Binary b => {
                    if ((b.op == .And || b.op == .Or)
                        && _.isTruthyInBunRun(b.right) == (b.op == .And)
                        && _.tellsConditionWithoutEffects(b.right))
                    {
                        e = b.left;
                    } else return null;
                },
                else => return null,
            }
        }
    }

    fn tellsConditionByShape(e: ExprId): bool {
        const idx: usize = @as(usize, e);
        if (idx >= _.hir.exprs.len) return false;
        switch (_.hir.exprs[idx].kind) {
            .Unary u => return switch (u.op) {
                .Typeof, .Void => true,
                .Not => _.isTruthyInBunRun(u.operand) != null,
                else => false,
            },
            .Binary b => return switch (b.op) {
                .Comma => _.isTruthyInBunRun(b.right) != null,
                .And => _.isTruthyInBunRun(b.left) == false || _.isTruthyInBunRun(b.right) == false,
                .Or => _.isTruthyInBunRun(b.left) == true || _.isTruthyInBunRun(b.right) == true,
                .Nullish => _.isNullishInBunRun(b.left) == true
                    && _.isLiteralToBunRun(b.left)
                    && _.isTruthyInBunRun(b.right) != null,
                .Lt, .Le, .Gt, .Ge => _.isLiteralToBunRun(b.left)
                    && _.foldedOf(b.left).value.isBooleanOrFiniteNumber()
                    && _.isLiteralToBunRun(b.right)
                    && _.foldedOf(b.right).value.isBooleanOrFiniteNumber(),
                else => false,
            },
            .Cond c => {
                const bi: usize = @as(usize, c.branches);
                if (bi >= _.hir.branches_list.len) return false;
                const br = _.hir.branches_list[bi];
                if (t := _.isTestTruthyInBunRun(c.test_expr)) {
                    return _.isTruthyInBunRun(if (t) br.yes else br.no) != null;
                }
                return false;
            },
            .TypeAssert inner => return _.isTruthyInBunRun(inner) != null,
            else => return false,
        }
    }

    fn isNullishInBunRun(expr_in: ExprId): bool? {
        let e = expr_in;
        while (true) {
            e = _.hir.skipTypeAssertions(e);
            const idx: usize = @as(usize, e);
            if (idx >= _.hir.exprs.len) return null;
            const kind = _.hir.exprs[idx].kind;
            switch (kind) {
                .Binary b => {
                    if (isLogical(b.op)) {
                        const s = _.nullish_logical_results.slice();
                        return if (idx < s.len) s[idx] else null;
                    }
                },
                else => {},
            }
            switch (_.foldedOf(e).value) {
                .Known c => { if (_.isFoldedByBunRun(e)) return _.evaluator.isNullish(c); },
                .Unknown => {},
            }
            if (def := _.findUserDefinedValue(e)) {
                switch (def) { .Data => return false, .Constant => {} }
            }
            switch (kind) {
                .Regex, .Fn, .Class, .Object, .Array, .BigInt => return false,
                .New => return if (_.isTruthyInBunRun(e) != null) false else null,
                .Unary u => return u.op == .Void,
                .Binary b => { if (b.op == .Comma) { e = b.right; continue; } return false; },
                .Assign a => { if (op := a.op) return if (!isLogical(op)) false else null; return null; },
                else => return null,
            }
        }
    }

    fn noteNullishLogicalResult(*_, e: ExprId, op: BinOp, left: ExprId, right: ExprId) {
        let is_left_result: bool? = null;
        if (op == .And) { if (t := _.isTruthyInBunRun(left)) is_left_result = !t; }
        else if (op == .Or) { is_left_result = _.isTruthyInBunRun(left); }
        else { if (n := _.isNullishInBunRun(left)) is_left_result = !n; }
        let result_expr: ExprId = left;
        if (is_left := is_left_result) {
            if (is_left) result_expr = left
            else if (_.isLiteralToBunRun(left)) result_expr = right
            else return;
        } else return;
        if (is_nullish := _.isNullishInBunRun(result_expr)) {
            const idx: usize = @as(usize, e);
            if (idx < _.nullish_logical_results.len) unsafe { _.nullish_logical_results.ptr.?[idx] = is_nullish; }
        }
    }

    fn isLiteralToBunRun(e: ExprId): bool {
        const folded = _.foldedOf(e);
        const is_known = switch (folded.value) { .Known => true, .Unknown => false };
        return is_known && !_.hasUnknownEffects(folded) && _.isFoldedByBunRun(e);
    }

    fn tellsConditionWithoutEffects(expr_in: ExprId): bool {
        let e = _.hir.skipTypeAssertions(expr_in);
        while (true) {
            if (_.isLiteralToBunRun(e)) return true;
            const idx: usize = @as(usize, e);
            if (idx >= _.hir.exprs.len) return false;
            switch (_.hir.exprs[idx].kind) {
                .Fn, .Regex => return true,
                .Dot, .Index => return _.isConditionToldByShape(e),
                .Unary u => { if (u.op == .Not) e = _.hir.skipTypeAssertions(u.operand) else return false; },
                .Binary b => {
                    if (b.op == .Lt || b.op == .Le || b.op == .Gt || b.op == .Ge) return _.isConditionToldByShape(e);
                    return false;
                },
                else => return false,
            }
        }
    }

    fn leavesOutKnownTest(test_expr: ExprId): bool { return _.tellsConditionWithoutEffects(test_expr) || _.removesUnusedValue(test_expr); }
    fn excludeOperand(*_, operand: ExprId, by_bun_run: bool, under_minify: bool) {
        _.excluded_operands.push(ExcludedOperand{
            operand: operand, is_excluded_by_bun_run: by_bun_run, is_excluded_under_minify_syntax: under_minify,
        });
    }
    fn hasOperandFoldedByBuildAlone(*_, e: ExprId): bool {
        const i = @as(usize, e);
        if (i >= _.hir.exprs.len) return false;
        return switch (_.hir.exprs[i].kind) {
            .Unary, .Binary, .Cond, .Template, .TypeAssert, .BigInt => _.hasOperandFoldedByBuildAloneSlow(e),
            else => false,
        };
    }

    fn hasOperandFoldedByBuildAloneSlow(*_, e: ExprId): bool {
        const idx: usize = @as(usize, e);
        switch (_.hir.exprs[idx].kind) {
            .Unary u => {
                const is_typeof_req = u.op == .Typeof && _.bound.isFreeRequire(u.operand);
                if (u.op == .Void) return !_.isRemovedIfUnusedByBunRun(u.operand);
                if (u.op == .Not) {
                    return _.isTruthyInBunRun(u.operand) == null
                        || !(_.tellsConditionWithoutEffects(u.operand) || _.isRemovedIfUnusedByBunRun(u.operand));
                }
                if (u.op == .BitNot && !_.computesWithConstants(e)) return true;
                if (u.op == .Typeof && _.isEnumMemberWrittenInPlace(u.operand)) return true;
                if (u.op == .Typeof && _.isWrittenWithRadix(u.operand)) return false;
                if ((u.op == .Plus || u.op == .Minus || u.op == .BitNot) && _.isTextInPieces(u.operand)) return true;
                return !is_typeof_req && !_.isFoldedByBunRun(u.operand);
            },
            .Binary b => {
                const left_only = !_.isFoldedByBunRun(b.left);
                const right_only = !_.isFoldedByBunRun(b.right);
                if (b.op == .Comma) {
                    return !_.minifiesSyntax() || right_only
                        || (_.conditionOf(b.right) != null && !_.removesUnusedValue(b.left));
                }
                if (_.leavesLiteralsAlone(e, b.op, b.left, b.right)) return true;
                const is_eq = b.op == .EqEq || b.op == .NotEq || b.op == .EqEqEq || b.op == .NotEqEq;
                if (is_eq && (_.isWrittenWithRadix(b.left) || _.isWrittenWithRadix(b.right))) {
                    return !_.comparesBigIntWrittenWithRadix(b.left, b.right);
                }
                if (is_eq) {
                    const lu = switch (_.foldedOf(b.left).value) { .Unknown => true, else => false };
                    const ru = switch (_.foldedOf(b.right).value) { .Unknown => true, else => false };
                    if (lu || ru) return true;
                }
                if ((b.op == .And || b.op == .Or)
                    && _.isTruthyInBunRun(b.left) == (b.op == .And)
                    && !_.tellsConditionWithoutEffects(b.left))
                {
                    return true;
                }
                if (!left_only && !right_only) return false;
                if ((b.op == .And || b.op == .Or) && _.tellsConditionWithoutEffects(b.left)) {
                    const selects_right = _.isTruthyInBunRun(b.left) == (b.op == .And);
                    return !_.isFoldedByBunRun(if (selects_right) b.right else b.left);
                }
                if (b.op == .And || b.op == .Or) return if (_.isTruthyInBunRun(b.left) == null) true else left_only;
                if (b.op == .Nullish) return left_only || _.isNullishOf(b.left) != false;
                return true;
            },
            .Cond c => {
                const bi: usize = @as(usize, c.branches);
                if (bi >= _.hir.branches_list.len) return true;
                const br = _.hir.branches_list[bi];
                const cond = _.conditionOf(c.test_expr);
                return _.isTestTruthyInBunRun(c.test_expr) == null
                    || !_.leavesOutKnownTest(c.test_expr)
                    || (cond != false && !_.isFoldedByBunRun(br.yes))
                    || (cond != true && !_.isFoldedByBunRun(br.no));
            },
            .Template span => {
                let i: u32 = 0;
                while (i < span.len) : (i += 1) {
                    if (!_.isFoldedByBunRun(_.hir.id_pool[@as(usize, span.start + i)])) return true;
                }
                return span.len > 0 && !(_.computesWithConstants(e) && _.joinsTemplate(e));
            },
            .TypeAssert inner => return !_.isFoldedByBunRun(inner),
            .BigInt => return _.isWrittenWithRadix(e),
            else => return false,
        }
    }

    fn joinsTemplate(template: ExprId): bool {
        const idx: usize = @as(usize, template);
        if (idx >= _.hir.exprs.len) return false;
        switch (_.hir.exprs[idx].kind) {
            .Template span => {
                let i: u32 = 0;
                while (i < span.len) : (i += 1) {
                    const sub = _.hir.id_pool[@as(usize, span.start + i)];
                    const ok = switch (_.foldedOf(sub).value) {
                        .Known c => _.evaluator.isAscii(c),
                        .Unknown => false,
                    };
                    if (!ok) return false;
                }
                return true;
            },
            else => return false,
        }
    }

    fn findWrittenBigInt(e: ExprId): string? {
        const idx: usize = @as(usize, _.hir.skipTypeAssertions(e));
        if (idx >= _.hir.exprs.len) return null;
        const is_bigint = switch (_.hir.exprs[idx].kind) { .BigInt => true, else => false };
        if (!is_bigint) return null;
        const pos: usize = @as(usize, _.hir.exprs[idx].pos);
        if (pos >= _.hir.text.len) return null;
        const written = _.hir.text[pos..];
        if (end := std.mem.indexOfScalar(u8, written, 'n')) return written[0..end];
        return null;
    }

    fn isWrittenWithRadix(e: ExprId): bool {
        if (s := _.findWrittenBigInt(e)) return s.len >= 2 && s[0] == '0';
        return false;
    }

    fn comparesBigIntWrittenWithRadix(left: ExprId, right: ExprId): bool {
        if (_.isNullishInBunRun(left) == true || _.isNullishInBunRun(right) == true) return true;
        if (ls := _.findWrittenBigInt(left)) {
            if (rs := _.findWrittenBigInt(right)) {
                let li: usize = 0;
                let ri: usize = 0;
                while (true) {
                    while (li < ls.len && ls[li] == '_') li += 1;
                    while (ri < rs.len && rs[ri] == '_') ri += 1;
                    if (li >= ls.len && ri >= rs.len) return true;
                    if (li >= ls.len || ri >= rs.len) return false;
                    if (ls[li] != rs[ri]) return false;
                    li += 1; ri += 1;
                }
            }
        }
        return false;
    }

    fn convertsAnOperandToANumber(e: ExprId): bool {
        const idx: usize = @as(usize, e);
        if (idx >= _.hir.exprs.len) return false;
        switch (_.hir.exprs[idx].kind) {
            .Binary b => {
                const is_arith = b.op == .Add || b.op == .Sub || b.op == .Mul
                    || b.op == .Div || b.op == .Rem || b.op == .Pow;
                return is_arith
                    && !(_.foldedOf(b.left).value.isNumber() && _.foldedOf(b.right).value.isNumber());
            },
            else => return false,
        }
    }

    fn isComputedByParser(e: ExprId): bool {
        const idx: usize = @as(usize, e);
        if (idx >= _.hir.exprs.len) return false;
        switch (_.hir.exprs[idx].kind) {
            .Unary u => return (u.op == .Plus || u.op == .Minus || u.op == .BitNot)
                && _.numbers_of_parser.contains(@as(usize, u.operand)),
            .Binary b => {
                const lv = switch (_.foldedOf(b.left).value) { .Known c => c, .Unknown => return false };
                const rv = switch (_.foldedOf(b.right).value) { .Known c => c, .Unknown => return false };
                return _.numbers_of_parser.contains(@as(usize, b.left))
                    && _.numbers_of_parser.contains(@as(usize, b.right))
                    && isComputedOnlyAmongConstants(b.op)
                    && _.evaluator.isComputedByBunRun(b.op, lv, rv);
            },
            .TypeAssert inner => return _.numbers_of_parser.contains(@as(usize, inner)),
            else => return false,
        }
    }

    fn leavesLiteralsAlone(*_, e: ExprId, op: BinOp, left: ExprId, right: ExprId): bool {
        let lval = _.foldedOf(left).value;
        let rval = _.foldedOf(right).value;
        if (op == .Add) {
            if (p := _.findTextOfPattern(left)) lval = p;
            if (p := _.findTextOfPattern(right)) rval = p;
        }
        const lc = switch (lval) { .Known c => c, .Unknown => return false };
        const rc = switch (rval) { .Known c => c, .Unknown => return false };
        return !_.evaluator.isComputedByBunRun(op, lc, rc)
            || (isComputedOnlyAmongConstants(op) && !_.computesWithConstants(e))
            || _.comparesWithMemberOfOtherKind(op, left, right);
    }

    fn comparesWithMemberOfOtherKind(op: BinOp, left: ExprId, right: ExprId): bool {
        const is_cmp = op == .EqEq || op == .NotEq || op == .EqEqEq || op == .NotEqEq;
        if (!is_cmp || !_.isEnumMemberWrittenInPlace(right)) return false;
        if (_.foldedOf(left).value.isNumber() && _.foldedOf(right).value.isNumber()) return false;
        const ls = switch (_.foldedOf(left).value) { .Known c => _.evaluator.isString(c), .Unknown => false };
        const rs = switch (_.foldedOf(right).value) { .Known c => _.evaluator.isString(c), .Unknown => false };
        return !(ls && rs);
    }

    fn findUserDefinedValue(e: ExprId): DefineValue? {
        const idx: usize = @as(usize, e);
        if (idx >= _.user_defined_values.len) return null;
        if (val := _.user_defined_values[idx]) {
            if (!_.isAssignmentTarget(e)) return val;
        }
        return null;
    }
}
