// Source: bun-v1.5.0 src/sema/fold/folder_operators.rs | Eco: standalone
//! Constant folding for unary, binary, logical, conditional, template, and cast operators.

pub type ExprId = u32;
pub type CallId = u32;
pub type FnId = u32;
pub type Atom = u32;
pub type ValId = u32;
pub type PathStateId = u32;

pub const ATOM_FUNCTION: Atom = 1;
pub const ATOM_OBJECT: Atom = 2;
pub const ATOM_SYMBOL: Atom = 3;
pub const ATOM_REGEXP: Atom = 4;
pub const EXPR_FLAG_PASSED_LITERAL: u32 = 1 << 0;

pub enum LogicalOperator: u8 { And, Or, Nullish }
pub enum UnOp: u8 { Typeof, Not, Void, Plus, Minus, BitNot, Delete }
pub enum BinOp: u8 { Add, And, Or, Nullish, Comma, EqEq, EqEqEq, NotEq, NotEqEq, In, Pow, Other }
pub enum Chain: u8 { No, Start, Continue }
pub enum RuntimeValueKind: u8 { Function, Object, Symbol }
pub enum Binding: u8 { Local, Free }
pub enum CommonJsVariable: u8 { Require, Module, Exports }

pub enum Effects: u8 {
    Unknown = 0, MemberRead = 1, TypeTest = 2, None = 3,
    fn min(other: Effects): Effects { return if (@intFromEnum(_) <= @intFromEnum(other)) _ else other; }
}

pub union(enum) Constant { Boolean: bool, String: Atom, Number: f64, Null: void, Undefined: void }
pub union(enum) Value {
    Known: ValId, Unknown: void,
    fn isKnown(): bool { return switch (_) { .Known _ => true, .Unknown => false }; }
}

pub struct Folded {
    value: Value = Value{ Unknown: {} },
    effects: Effects = .Unknown,
    static fn create(value: Value, effects: Effects): Folded { return Folded{ value: value, effects: effects }; }
}

pub const FOLDED_UNKNOWN: Folded = Folded{ value: Value{ Unknown: {} }, effects: .Unknown };
pub struct Branches { yes: ExprId, no: ExprId }
pub struct UnaryData { op: UnOp, operand: ExprId }
pub struct BinaryData { op: BinOp, left: ExprId, right: ExprId }
pub struct CondData { test_expr: ExprId, branches: Branches }
pub struct MemberData { obj: ExprId, chain: Chain }

pub union(enum) ExprKind {
    Unary: UnaryData, Binary: BinaryData, Cond: CondData, Template: []const ExprId,
    Cast: ExprId, AsExpr: ExprId, Ident: Atom, Member: MemberData,
    ImportMeta: void, ThisExpr: void, Call: CallId, ImportCall: []const ExprId,
    NewCall: CallId, ArrayLit: []const ExprId, ObjectLit: u32, RegexLit: void,
    FnLit: FnId, ClassLit: u32, StringLit: Atom, Other: void,
}

pub struct CondEntry { expr: ExprId, truthy: bool }

pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn push(*_, item: T) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    fn reverse(*_) {
        if (_.ptr != null) {
            let lo: usize = 0; let hi = _.len_val;
            while (lo + 1 < hi) { hi -= 1; unsafe { let p = _.ptr.?; const tmp = p[lo]; p[lo] = p[hi]; p[hi] = tmp; } lo += 1; }
        }
    }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

fn exprListContains(list: List<ExprId>, item: ExprId): bool {
    for (v of list.slice()) { if (v == item) return true; }
    return false;
}

pub struct CondMap {
    items: List<CondEntry> = List<CondEntry>{},

    fn get(expr: ExprId): bool? {
        for (e of _.items.slice()) { if (e.expr == expr) return e.truthy; }
        return null;
    }
    fn insert(*_, expr: ExprId, truthy: bool) {
        if (_.items.ptr != null) {
            let i: usize = 0;
            while (i < _.items.len_val) : (i += 1) {
                if (unsafe { _.items.ptr.?[i].expr } == expr) {
                    unsafe { let p = _.items.ptr.?; p[i].truthy = truthy; }
                    return;
                }
            }
        }
        _.items.push(CondEntry{ expr: expr, truthy: truthy });
    }
    ~init() { _.items.~init(); }
}

pub type OptBool = bool?;
pub type OptAtom = Atom?;
pub type OptExprId = ExprId?;
pub type OptValue = Value?;
pub type OptFolded = Folded?;
pub type OptRuntimeKind = RuntimeValueKind?;
pub type OptBinding = Binding?;
pub type OptPathState = PathStateId?;

pub struct FolderVTable {
    expr_kind_fn: *const fn (*!?, ExprId) ExprKind,
    expr_flags_fn: *const fn (*!?, ExprId) u32,
    is_js_fn: *const fn (*!?) bool,
    may_name_own_path_fn: *const fn (*!?) bool,
    template_texts_fn: *const fn (*!?, []const ExprId) []const Atom,
    call_args_fn: *const fn (*!?, CallId) []const ExprId,
    call_callee_fn: *const fn (*!?, CallId) ExprId,
    skip_type_assertions_fn: *const fn (*!?, ExprId) ExprId,
    type_assertion_operand_fn: *const fn (*!?, ExprId) OptExprId,
    parent_expr_fn: *const fn (*!?, ExprId) OptExprId,
    static_binding_fn: *const fn (*!?, ExprId) OptBinding,
    is_evaluated_fn: *const fn (*!?, FnId) bool,
    copied_factory_fn: *const fn (*!?, ExprId) OptExprId,
    folded_fn: *const fn (*!?, ExprId) Folded,
    condition_fn: *const fn (*!?, ExprId) OptBool,
    val_from_const_fn: *const fn (*!?, Constant) Value,
    to_const_fn: *const fn (*!?, ValId) Constant,
    eval_unary_fn: *const fn (*!?, UnOp, Value) Value,
    eval_binary_fn: *const fn (*!?, BinOp, Value, Value) Value,
    eval_is_nullish_fn: *const fn (*!?, ValId) bool,
    eval_is_string_fn: *const fn (*!?, ValId) bool,
    eval_is_power_truthy_fn: *const fn (*!?, Value, Value) OptBool,
    eval_max_pattern_bytes_fn: *const fn (*!?) usize,
    eval_add_all_fn: *const fn (*!?, []const Value) Value,
    eval_add_all_within_fn: *const fn (*!?, usize, []const Value) Value,
    eval_concat_fn: *const fn (*!?, []const Atom, []const Value) Value,
    eval_concat_within_fn: *const fn (*!?, usize, []const Atom, []const Value) Value,
    literal_const_fn: *const fn (*!?, ExprId) OptFolded,
    is_free_cjs_fn: *const fn (*!?, ExprId, CommonJsVariable) bool,
    type_of_loader_val_fn: *const fn (*!?, ExprId) OptAtom,
    type_of_own_obj_fn: *const fn (*!?, ExprId) OptAtom,
    runtime_val_kind_fn: *const fn (*!?, ExprId) OptRuntimeKind,
    tells_cond_no_effects_fn: *const fn (*!?, ExprId) bool,
    removed_if_unused_bun_run_fn: *const fn (*!?, ExprId) bool,
    minifies_syntax_fn: *const fn (*!?) bool,
    removes_unused_val_fn: *const fn (*!?, ExprId) bool,
    effects_if_unused_fn: *const fn (*!?, ExprId, bool) Effects,
    find_text_joined_nothing_fn: *const fn (*!?, ExprId, ExprId) OptExprId,
    find_text_for_ctor_fn: *const fn (*!?, ExprId) OptAtom,
    find_main_mod_eq_fn: *const fn (*!?, ExprId) OptBool,
    has_member_every_run_fn: *const fn (*!?, ExprId, Atom) bool,
    is_truthy_bun_run_fn: *const fn (*!?, ExprId) OptBool,
    is_nullish_bun_run_fn: *const fn (*!?, ExprId) OptBool,
    is_literal_bun_run_fn: *const fn (*!?, ExprId) bool,
    is_test_truthy_bun_run_fn: *const fn (*!?, ExprId) OptBool,
    leaves_out_known_test_fn: *const fn (*!?, ExprId) bool,
    find_text_of_pattern_fn: *const fn (*!?, ExprId) OptValue,
    mark_folded_build_fn: *const fn (*!?, ExprId) void,
    mark_folded_minify_fn: *const fn (*!?, ExprId) void,
    note_path_own_dir_fn: *const fn (*!?, ExprId, Atom) void,
    note_read_own_obj_fn: *const fn (*!?, ExprId) void,
    note_nullish_logical_fn: *const fn (*!?, ExprId, BinOp, ExprId, ExprId) void,
    note_array_lit_fn: *const fn (*!?, ExprId, []const ExprId) void,
    note_object_lit_fn: *const fn (*!?, ExprId, u32) void,
    exclude_operand_fn: *const fn (*!?, ExprId, bool) void,
    decide_bool_fn: *const fn (*!?, ExprId, bool) Folded,
    fold_ident_fn: *const fn (*!?, ExprId, Atom) Folded,
    fold_short_circuit_fn: *const fn (*!?, ExprId, ExprId, Chain) OptFolded,
    fold_member_fn: *const fn (*!?, ExprId, Chain) Folded,
    fold_import_meta_fn: *const fn (*!?, ExprId) Folded,
    fold_this_fn: *const fn (*!?, ExprId) Folded,
    fold_call_fn: *const fn (*!?, ExprId, CallId) Folded,
    fold_import_call_fn: *const fn (*!?, []const ExprId) Folded,
    fold_construction_fn: *const fn (*!?, ExprId, CallId) Folded,
    copy_loader_val_fn: *const fn (*!?, ExprId, ExprId) void,
    get_path_state_fn: *const fn (*!?, ExprId) OptPathState,
    set_path_state_fn: *const fn (*!?, ExprId, PathStateId) void,
}

pub struct Folder {
    ctx: *!? = null, vt: FolderVTable, conditions: CondMap = CondMap{},
    stands_alone_in_bun_run: List<ExprId> = List<ExprId>{},
    goes_on_to_the_right: List<ExprId> = List<ExprId>{},
    data_literals: List<ExprId> = List<ExprId>{},

    fn copyCondition(*_, dst: ExprId, src: ExprId) { if (t := _.conditions.get(src)) _.conditions.insert(dst, t); }
    fn constFolded(c: Constant): Folded { return Folded.create(_.vt.val_from_const_fn(_.ctx, c), .None); }

    pub fn foldExpr(*_, e: ExprId): Folded {
        const kind = _.vt.expr_kind_fn(_.ctx, e);
        if ((_.vt.expr_flags_fn(_.ctx, e) & EXPR_FLAG_PASSED_LITERAL) != 0) _.vt.mark_folded_build_fn(_.ctx, e);
        switch (kind) {
            .Unary u => {
                const folded = _.foldUnary(u.op, u.operand);
                if (u.op == .Typeof && !folded.value.isKnown()) _.conditions.insert(e, true);
                return folded;
            },
            .Binary b => {
                if (_.vt.may_name_own_path_fn(_.ctx) && b.op == .Add) {
                    switch (_.vt.expr_kind_fn(_.ctx, b.right)) {
                        .StringLit end_atom => _.vt.note_path_own_dir_fn(_.ctx, e, end_atom),
                        else => {},
                    }
                }
                return _.foldBinary(e, b.op, b.left, b.right);
            },
            .Cond c => return _.foldConditional(e, c.test_expr, c.branches),
            .Template exprs => {
                if (_.vt.may_name_own_path_fn(_.ctx)) {
                    const texts = _.vt.template_texts_fn(_.ctx, exprs);
                    if (texts.len > 0) _.vt.note_path_own_dir_fn(_.ctx, e, texts[texts.len - 1]);
                }
                return _.foldTemplate(e, exprs);
            },
            .Cast operand => return _.foldCast(e, operand, false),
            .AsExpr operand => return _.foldCast(e, operand, true),
            .Ident name => {
                const folded = _.vt.fold_ident_fn(_.ctx, e, name);
                if (!folded.value.isKnown()) _.vt.note_read_own_obj_fn(_.ctx, e);
                return folded;
            },
            .Member m => {
                if (m.chain != .No) {
                    if (f := _.vt.fold_short_circuit_fn(_.ctx, e, m.obj, m.chain)) return f;
                }
                const folded = _.vt.fold_member_fn(_.ctx, e, m.chain);
                if (m.chain == .No && !folded.value.isKnown()) _.vt.note_read_own_obj_fn(_.ctx, e);
                return folded;
            },
            .ImportMeta => return _.vt.fold_import_meta_fn(_.ctx, e),
            .ThisExpr => return _.vt.fold_this_fn(_.ctx, e),
            .Call call_id => {
                if (_.vt.may_name_own_path_fn(_.ctx)) {
                    const args = _.vt.call_args_fn(_.ctx, call_id);
                    if (args.len > 0) {
                        switch (_.vt.expr_kind_fn(_.ctx, args[args.len - 1])) {
                            .StringLit end_atom => _.vt.note_path_own_dir_fn(_.ctx, e, end_atom),
                            else => {},
                        }
                    }
                }
                return _.vt.fold_call_fn(_.ctx, e, call_id);
            },
            .ImportCall args => return _.vt.fold_import_call_fn(_.ctx, args),
            .NewCall call_id => return _.vt.fold_construction_fn(_.ctx, e, call_id),
            .ArrayLit items => {
                _.vt.note_array_lit_fn(_.ctx, e, items);
                _.conditions.insert(e, true);
                return FOLDED_UNKNOWN;
            },
            .ObjectLit props => {
                _.vt.note_object_lit_fn(_.ctx, e, props);
                _.conditions.insert(e, true);
                return FOLDED_UNKNOWN;
            },
            .RegexLit, .FnLit, .ClassLit => {
                _.conditions.insert(e, true);
                return FOLDED_UNKNOWN;
            },
            else => {
                if (lit := _.vt.literal_const_fn(_.ctx, e)) return lit;
                return FOLDED_UNKNOWN;
            },
        }
    }

    pub fn collectAddends(outermost: ExprId): List<ExprId> {
        let addends = List<ExprId>{};
        let leftmost = outermost;
        while (true) {
            switch (_.vt.expr_kind_fn(_.ctx, leftmost)) {
                .Binary b => {
                    if (b.op == .Add) { addends.push(b.right); leftmost = b.left; continue; }
                    break;
                },
                else => break,
            }
        }
        addends.push(leftmost);
        addends.reverse();
        return addends;
    }

    fn foldUnary(op: UnOp, operand: ExprId): Folded {
        if (op == .Typeof) {
            if (_.vt.is_free_cjs_fn(_.ctx, operand, .Require)) return _.constFolded(Constant{ String: ATOM_FUNCTION });
            if (tn := _.vt.type_of_loader_val_fn(_.ctx, operand)) return _.constFolded(Constant{ String: tn });
            if (tn := _.vt.type_of_own_obj_fn(_.ctx, operand)) return _.constFolded(Constant{ String: tn });
            if (rk := _.vt.runtime_val_kind_fn(_.ctx, operand)) {
                const atom: Atom = switch (rk) { .Function => ATOM_FUNCTION, .Object => ATOM_OBJECT, .Symbol => ATOM_SYMBOL };
                return Folded.create(_.vt.val_from_const_fn(_.ctx, Constant{ String: atom }), _.vt.folded_fn(_.ctx, operand).effects);
            }
            const lit_type: Atom? = switch (_.vt.expr_kind_fn(_.ctx, operand)) {
                .FnLit f => if (!_.vt.is_evaluated_fn(_.ctx, f)) ATOM_FUNCTION else null,
                .RegexLit => ATOM_OBJECT,
                else => null,
            };
            if (tn := lit_type) return _.constFolded(Constant{ String: tn });
        }
        const effects: Effects = switch (op) {
            .Not => _.vt.effects_if_unused_fn(_.ctx, operand, _.vt.tells_cond_no_effects_fn(_.ctx, operand) || _.vt.removed_if_unused_bun_run_fn(_.ctx, operand)),
            .Void => _.vt.effects_if_unused_fn(_.ctx, operand, _.vt.removed_if_unused_bun_run_fn(_.ctx, operand)),
            else => _.vt.folded_fn(_.ctx, operand).effects,
        };
        if (op == .Not) {
            if (is_truthy := _.conditions.get(operand)) {
                return Folded.create(_.vt.val_from_const_fn(_.ctx, Constant{ Boolean: !is_truthy }), effects);
            }
        }
        return Folded.create(_.vt.eval_unary_fn(_.ctx, op, _.vt.folded_fn(_.ctx, operand).value), effects);
    }

    fn foldBinary(*_, e: ExprId, op: BinOp, left: ExprId, right: ExprId): Folded {
        switch (op) {
            .Add => {
                const sum = _.foldAddition(e);
                if (!sum.value.isKnown()) {
                    if (text := _.vt.find_text_joined_nothing_fn(_.ctx, left, right)) {
                        _.copyCondition(e, text);
                        _.vt.mark_folded_minify_fn(_.ctx, e);
                    }
                    if (_.isStringPlusCtor(left, right) || _.isStringPlusCtor(right, left)) {
                        _.conditions.insert(e, true);
                        _.vt.mark_folded_minify_fn(_.ctx, e);
                    }
                }
                return sum;
            },
            .And, .Or, .Nullish => {
                _.vt.note_nullish_logical_fn(_.ctx, e, op, left, right);
                const lop: LogicalOperator = switch (op) { .And => .And, .Or => .Or, else => .Nullish };
                return _.foldLogical(e, lop, left, right);
            },
            .Comma => {
                if (_.vt.copied_factory_fn(_.ctx, e) != null) return _.vt.folded_fn(_.ctx, right);
                _.copyCondition(e, right);
                const r_folded = _.vt.folded_fn(_.ctx, right);
                const drop_left = r_folded.value.isKnown() && _.vt.minifies_syntax_fn(_.ctx) && _.vt.removes_unused_val_fn(_.ctx, left);
                const eff_left = _.vt.effects_if_unused_fn(_.ctx, left, drop_left);
                return Folded.create(r_folded.value, eff_left.min(r_folded.effects));
            },
            .EqEq, .EqEqEq => {
                if (is_eq := _.vt.find_main_mod_eq_fn(_.ctx, e)) return _.decideMainModuleEquality(e, is_eq);
                return _.foldEquality(op, left, right);
            },
            .NotEq, .NotEqEq => {
                if (is_eq := _.vt.find_main_mod_eq_fn(_.ctx, e)) return _.decideMainModuleEquality(e, !is_eq);
                return _.foldEquality(op, left, right);
            },
            .In => return _.foldMembership(left, right),
            .Pow => {
                const power = _.foldOperands(op, left, right);
                if (!power.value.isKnown()) {
                    if (t := _.vt.eval_is_power_truthy_fn(_.ctx, _.vt.folded_fn(_.ctx, left).value, _.vt.folded_fn(_.ctx, right).value)) {
                        _.conditions.insert(e, t);
                    }
                }
                return power;
            },
            else => return _.foldOperands(op, left, right),
        }
    }

    fn isStringPlusCtor(text: ExprId, ctor: ExprId): bool {
        const is_str = switch (_.vt.expr_kind_fn(_.ctx, text)) { .StringLit _ => true, else => false };
        return is_str && _.vt.find_text_for_ctor_fn(_.ctx, ctor) != null;
    }

    fn decideMainModuleEquality(*_, e: ExprId, answer: bool): Folded {
        _.vt.mark_folded_build_fn(_.ctx, e);
        return _.vt.decide_bool_fn(_.ctx, e, answer);
    }

    fn foldMembership(name: ExprId, object: ExprId): Folded {
        const f = _.vt.folded_fn(_.ctx, name);
        let is_member = false;
        switch (f.value) {
            .Known vid => switch (_.vt.to_const_fn(_.ctx, vid)) {
                .String s => { is_member = _.vt.has_member_every_run_fn(_.ctx, object, s); },
                else => {},
            },
            .Unknown => {},
        }
        if (is_member) return Folded.create(_.vt.val_from_const_fn(_.ctx, Constant{ Boolean: true }), f.effects.min(.MemberRead));
        return _.foldOperands(.In, name, object);
    }

    fn foldOperands(op: BinOp, left: ExprId, right: ExprId): Folded {
        const fl = _.vt.folded_fn(_.ctx, left);
        const fr = _.vt.folded_fn(_.ctx, right);
        return Folded.create(_.vt.eval_binary_fn(_.ctx, op, fl.value, fr.value), fl.effects.min(fr.effects));
    }

    fn foldEquality(op: BinOp, left: ExprId, right: ExprId): Folded {
        const ln = _.isNullish(left);
        const rn = _.isNullish(right);
        let one_nullish = false;
        if (lv := ln) { if (rv := rn) one_nullish = lv != rv; }
        if (!one_nullish) return _.foldOperands(op, left, right);
        const eff = _.vt.folded_fn(_.ctx, left).effects.min(_.vt.folded_fn(_.ctx, right).effects);
        return Folded.create(_.vt.val_from_const_fn(_.ctx, Constant{ Boolean: op == .NotEq || op == .NotEqEq }), eff);
    }

    pub fn isNullish(e: ExprId): bool? {
        switch (_.vt.folded_fn(_.ctx, e).value) {
            .Known vid => return _.vt.eval_is_nullish_fn(_.ctx, vid),
            .Unknown => {
                if (t := _.conditions.get(e)) { if (t) return false; }
                return null;
            },
        }
    }

    fn foldLogical(*_, e: ExprId, op: LogicalOperator, left: ExprId, right: ExprId): Folded {
        let decided_by_left: bool? = null;
        switch (op) {
            .And => { if (t := _.vt.condition_fn(_.ctx, left)) decided_by_left = !t; },
            .Or => { decided_by_left = _.vt.condition_fn(_.ctx, left); },
            .Nullish => {
                let n = _.isNullish(left);
                if (n == null) n = _.vt.is_nullish_bun_run_fn(_.ctx, left);
                if (v := n) decided_by_left = !v;
            },
        }
        if (decided := decided_by_left) {
            if (decided) {
                const excl = switch (op) {
                    .And, .Or => _.vt.is_truthy_bun_run_fn(_.ctx, left) != null,
                    .Nullish => _.vt.is_nullish_bun_run_fn(_.ctx, left) != null,
                };
                if (excl) _.stands_alone_in_bun_run.push(left);
                _.vt.exclude_operand_fn(_.ctx, right, excl);
                _.copyCondition(e, left);
                return _.vt.folded_fn(_.ctx, left);
            } else {
                _.goes_on_to_the_right.push(e);
                let left_out = false;
                switch (op) {
                    .And, .Or => { left_out = _.vt.is_truthy_bun_run_fn(_.ctx, left) != null && _.vt.tells_cond_no_effects_fn(_.ctx, left); },
                    .Nullish => {
                        if (v := _.vt.is_nullish_bun_run_fn(_.ctx, left)) left_out = v && _.vt.is_literal_bun_run_fn(_.ctx, left);
                    },
                }
                if (left_out) _.stands_alone_in_bun_run.push(right);
                _.copyCondition(e, right);
                const eff_left = _.vt.effects_if_unused_fn(_.ctx, left, op != .Nullish && _.vt.tells_cond_no_effects_fn(_.ctx, left));
                const fr = _.vt.folded_fn(_.ctx, right);
                return Folded.create(fr.value, eff_left.min(fr.effects));
            }
        }
        const cond_res: bool? = switch (op) { .And => false, .Or => true, .Nullish => null };
        if (t := cond_res) {
            if (rc := _.vt.condition_fn(_.ctx, right)) { if (rc == t) _.conditions.insert(e, t); }
        }
        return FOLDED_UNKNOWN;
    }

    pub fn isLeftAddend(e: ExprId): bool {
        const parent_opt = _.vt.parent_expr_fn(_.ctx, e);
        if (parent_opt == null) return false;
        return switch (_.vt.expr_kind_fn(_.ctx, parent_opt.?)) {
            .Binary b => b.op == .Add && b.left == e,
            else => false,
        };
    }

    fn foldAddition(outermost: ExprId): Folded {
        if (_.isLeftAddend(outermost)) return FOLDED_UNKNOWN;
        const addends = _.collectAddends(outermost);
        const slice = addends.slice();
        let first_text: usize? = null;
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            switch (_.vt.folded_fn(_.ctx, slice[i]).value) {
                .Known vid => { if (_.vt.eval_is_string_fn(_.ctx, vid)) { first_text = i; break; } },
                .Unknown => {},
            }
        }
        let values = List<Value>{};
        let has_eff = false;
        let eff: Effects = .None;
        i = 0;
        while (i < slice.len) : (i += 1) {
            let beside = false;
            if (ft := first_text) beside = ft < i || ft == 1;
            let f = _.vt.folded_fn(_.ctx, slice[i]);
            if (beside) {
                if (txt := _.vt.find_text_of_pattern_fn(_.ctx, slice[i])) f = Folded.create(txt, .None);
            }
            values.push(f.value);
            eff = if (has_eff) eff.min(f.effects) else f.effects;
            has_eff = true;
        }
        const sum = if (_.isPatternOfRegExp(outermost))
            _.vt.eval_add_all_within_fn(_.ctx, _.vt.eval_max_pattern_bytes_fn(_.ctx), values.slice())
        else
            _.vt.eval_add_all_fn(_.ctx, values.slice());
        return Folded.create(sum, if (has_eff) eff else .Unknown);
    }

    fn isPatternOfRegExp(text: ExprId): bool {
        let argument = text;
        let parent = _.vt.parent_expr_fn(_.ctx, argument);
        while (p := parent) {
            if (op := _.vt.type_assertion_operand_fn(_.ctx, p)) {
                if (op == argument) { argument = p; parent = _.vt.parent_expr_fn(_.ctx, p); continue; }
            }
            break;
        }
        if (parent == null) return false;
        const call_id: CallId = switch (_.vt.expr_kind_fn(_.ctx, parent.?)) {
            .Call c => c,
            .NewCall c => c,
            else => return false,
        };
        const args = _.vt.call_args_fn(_.ctx, call_id);
        if (args.len == 0 || args[0] != argument) return false;
        const callee = _.vt.skip_type_assertions_fn(_.ctx, _.vt.call_callee_fn(_.ctx, call_id));
        const is_regexp = switch (_.vt.expr_kind_fn(_.ctx, callee)) { .Ident n => n == ATOM_REGEXP, else => false };
        if (!is_regexp) return false;
        if (b := _.vt.static_binding_fn(_.ctx, callee)) return b == .Free;
        return false;
    }

    fn foldConditional(*_, e: ExprId, test_expr: ExprId, branches: Branches): Folded {
        const cond_opt = _.vt.condition_fn(_.ctx, test_expr);
        if (cond_opt == null) return FOLDED_UNKNOWN;
        const is_true = cond_opt.?;
        const selected = if (is_true) branches.yes else branches.no;
        const excluded = if (is_true) branches.no else branches.yes;
        const test_truthy = _.vt.is_test_truthy_bun_run_fn(_.ctx, test_expr) != null;
        _.vt.exclude_operand_fn(_.ctx, excluded, test_truthy);
        if (test_truthy && _.vt.leaves_out_known_test_fn(_.ctx, test_expr)) _.stands_alone_in_bun_run.push(selected);
        _.copyCondition(e, selected);
        const eff_test = _.vt.effects_if_unused_fn(_.ctx, test_expr, _.vt.leaves_out_known_test_fn(_.ctx, test_expr));
        const f_sel = _.vt.folded_fn(_.ctx, selected);
        return Folded.create(f_sel.value, eff_test.min(f_sel.effects));
    }

    fn foldTemplate(e: ExprId, exprs: []const ExprId): Folded {
        let values = List<Value>{};
        let eff: Effects = .None;
        for (sub of exprs) {
            const f = _.vt.folded_fn(_.ctx, sub);
            if (!f.value.isKnown()) return FOLDED_UNKNOWN;
            values.push(f.value);
            eff = eff.min(f.effects);
        }
        const texts = _.vt.template_texts_fn(_.ctx, exprs);
        const joined = if (_.isPatternOfRegExp(e))
            _.vt.eval_concat_within_fn(_.ctx, _.vt.eval_max_pattern_bytes_fn(_.ctx), texts, values.slice())
        else
            _.vt.eval_concat_fn(_.ctx, texts, values.slice());
        return Folded.create(joined, eff);
    }

    fn foldCast(*_, e: ExprId, operand: ExprId, is_as_expr: bool): Folded {
        if (st := _.vt.get_path_state_fn(_.ctx, operand)) _.vt.set_path_state_fn(_.ctx, e, st);
        _.copyCondition(e, operand);
        const folded = _.vt.folded_fn(_.ctx, operand);
        if (!_.vt.is_js_fn(_.ctx) && is_as_expr) return Folded.create(folded.value, folded.effects.min(.TypeTest));
        _.vt.copy_loader_val_fn(_.ctx, e, operand);
        if (exprListContains(_.data_literals, operand)) _.data_literals.push(e);
        return folded;
    }

    ~init() { _.conditions.~init(); _.stands_alone_in_bun_run.~init(); _.goes_on_to_the_right.~init(); _.data_literals.~init(); }
}
