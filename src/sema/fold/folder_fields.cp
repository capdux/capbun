// Source: bun-v1.5.0 src/sema/fold/folder_fields.rs | Eco: standalone
//! Folds `typeof` and truthiness checks on non-escaping local object literals and their fields.

pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32; pub type PatId = u32;
pub type PropId = u32; pub type VarDeclId = u32; pub type CallId = u32; pub type FnId = u32; pub type SymbolId = u32;

pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const KNOWN_OBJECT: Atom = 1; pub const KNOWN_FUNCTION: Atom = 2;
pub const KNOWN_EXPORTS: Atom = 3; pub const KNOWN_PROTO: Atom = 4;
pub const FN_FLAG_ASYNC: u32 = 1 << 0; pub const FN_FLAG_GENERATOR: u32 = 1 << 1;

pub enum Effects: u8 { Unknown, LeftOutUnderMinifySyntax, LeftOutByBunRun, TypeTest, DeadZoneCheck, MemberRead, None }
pub enum UnOp: u8 { Typeof, Not, Void, Delete, Other }
pub enum BinOp: u8 { And, Or, EqEqEq, NotEqEq, EqEq, NotEq, Other }
pub enum PropKind: u8 { Init, Shorthand, Other }
pub enum CommonJsVariable: u8 { Module, Exports, Require }
pub enum Repeats: u8 { Never, Maybe }

pub union(enum) CodeUnit { file: void, function: FnId }
pub union(enum) Binding { symbol: SymbolId, commonjs: CommonJsVariable, arguments: u32, free: void }
pub union(enum) BindingInitializer { expression: ExprId, other: void }
pub union(enum) Decl { var_pat: PatId, other: void }
pub union(enum) PropKey { name: Atom, other: void }
pub union(enum) MemberKey { name: Atom, other: void }
pub union(enum) FnOwner { expr: ExprId, other: void }
pub union(enum) FnBody { block: []const StmtId, expr: ExprId }
pub union(enum) Node { expression: ExprId, statement: StmtId }
pub union(enum) Parent { none: void, expr: ExprId, prop: PropId, prop_key: PropId, var_init: VarDeclId, stmt: StmtId, fn_body: FnId, file: void }

pub enum ExprKindTag: u8 {
    Null, True, False, Number, Str, Regex, This, Fn, Ident, Dot,
    Unary, Binary, Cond, Call, TaggedTemplate, Object, Array, Jsx, Assign, TypeAssertion, Other,
}
pub struct ExprInfo {
    tag: ExprKindTag = .Other, pos: u32 = 0, end: u32 = 0, un_op: UnOp = .Other, bin_op: BinOp = .Other,
    left: ExprId = EXPR_NONE, right: ExprId = EXPR_NONE, target: ExprId = EXPR_NONE, callee: ExprId = EXPR_NONE,
    props: []const PropId = [], items_empty: bool = true, call_args: []const ExprId = [],
}

pub enum StmtKindTag: u8 { Empty, Fn, Directive, Expr, If, Var, Loop, Other }
pub struct StmtInfo { tag: StmtKindTag = .Other, test_expr: ExprId = EXPR_NONE, var_decls: []const VarDeclId = [] }
pub struct VarDeclInfo { pat: PatId = 0, init: ExprId = EXPR_NONE }
pub struct MemberKeyResult { object: ExprId, key: MemberKey }
pub struct SymExprPair { sym: SymbolId, expr: ExprId }
pub struct AtomExprPair { name: Atom, expr: ExprId }
pub struct CallInPlace { call: ExprId, callee: ExprId }
pub struct ExprAtomEntry { expr: ExprId, name: Atom }

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { return if (_.len == 0) [] else unsafe { _.ptr.?[0.._.len] }; }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(T, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }
    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub struct OwnLiteral {
    literal: ExprId,
    stores: VecBuf<AtomExprPair> = VecBuf<AtomExprPair>{},
    fn cloneLiteral(): OwnLiteral {
        let out = OwnLiteral{ literal: _.literal };
        for (s of _.stores.slice()) out.stores.push(s);
        return out;
    }
    ~init() {}
}

pub struct LiteralCacheEntry { sym: SymbolId, value: OwnLiteral? = null, ~init() {} }

pub struct OwnObjects {
    names_by_variable: VecBuf<SymExprPair> = VecBuf<SymExprPair>{},
    names_initialized: bool = false,
    literals: VecBuf<LiteralCacheEntry> = VecBuf<LiteralCacheEntry>{},
    types_of_reads: VecBuf<ExprAtomEntry> = VecBuf<ExprAtomEntry>{},

    fn getTypeOfRead(e: ExprId): Atom? {
        for (entry of _.types_of_reads.slice()) { if (entry.expr == e) return entry.name; }
        return null;
    }
    fn insertTypeOfRead(*_, e: ExprId, name: Atom) {
        let i: usize = 0;
        while (i < _.types_of_reads.len) : (i += 1) {
            if (unsafe { _.types_of_reads.ptr.?[i].expr } == e) {
                unsafe { _.types_of_reads.ptr.?[i].name = name; }
                return;
            }
        }
        _.types_of_reads.push(ExprAtomEntry{ expr: e, name: name });
    }
    fn findCachedLiteral(sym: SymbolId): (*const LiteralCacheEntry!)? {
        let i: usize = 0;
        while (i < _.literals.len) : (i += 1) {
            if (unsafe { _.literals.ptr.?[i].sym } == sym) return unsafe { &_.literals.ptr.?[i] };
        }
        return null;
    }
    ~init() {}
}

pub struct FolderHooks {
    ctx: *!? = null, expr_count: u32 = 0,
    expr_info_fn: *const fn (*!?, ExprId) ExprInfo,
    stmt_info_fn: *const fn (*!?, StmtId) StmtInfo,
    var_decl_info_fn: *const fn (*!?, VarDeclId) VarDeclInfo,
    pat_is_ident_fn: *const fn (*!?, PatId) bool,
    prop_key_fn: *const fn (*!?, PropId) PropKey,
    prop_kind_fn: *const fn (*!?, PropId) PropKind,
    prop_value_fn: *const fn (*!?, PropId) ExprId,
    prop_owner_fn: *const fn (*!?, PropId) ExprId?,
    member_key_fn: *const fn (*!?, ExprId) MemberKeyResult?,
    skip_type_assertions_fn: *const fn (*!?, ExprId) ExprId,
    type_assertion_operand_fn: *const fn (*!?, ExprId) ExprId?,
    outermost_assertion_fn: *const fn (*!?, ExprId) ExprId,
    parent_of_expr_fn: *const fn (*!?, ExprId) Parent,
    parent_of_stmt_fn: *const fn (*!?, StmtId) Parent,
    var_stmt_fn: *const fn (*!?, VarDeclId) StmtId,
    static_binding_fn: *const fn (*!?, ExprId) Binding?,
    binding_fn: *const fn (*!?, ExprId) Binding,
    is_stable_binding_fn: *const fn (*!?, SymbolId) bool,
    binding_init_fn: *const fn (*!?, SymbolId) BindingInitializer,
    symbol_single_var_decl_fn: *const fn (*!?, SymbolId) PatId?,
    is_exported_var_fn: *const fn (*!?, SymbolId) bool,
    is_visible_to_eval_fn: *const fn (*!?, SymbolId) bool,
    is_named_implicitly_fn: *const fn (*!?, SymbolId) bool,
    has_eval_scopes_fn: *const fn (*!?) bool,
    is_assignment_target_fn: *const fn (*!?, ExprId) bool,
    is_delete_operand_fn: *const fn (*!?, ExprId) bool,
    find_loader_name_fn: *const fn (*!?, ExprId) CommonJsVariable?,
    fn_flags_fn: *const fn (*!?, FnId) u32,
    fn_owner_fn: *const fn (*!?, FnId) FnOwner,
    fn_body_fn: *const fn (*!?, FnId) FnBody,
    fn_has_param_defaults_or_patterns_fn: *const fn (*!?, FnId) bool,
    is_called_only_where_written_fn: *const fn (*!?, FnId) bool,
    file_body_fn: *const fn (*!?) []const StmtId,
    record_condition_fn: *const fn (*!?, ExprId, bool) void,
    set_effect_fn: *const fn (*!?, ExprId, Effects) void,
    mark_folded_by_build_alone_fn: *const fn (*!?, ExprId) void,
}

fn codeUnitEq(a: CodeUnit, b: CodeUnit): bool {
    return switch (a) {
        .file => switch (b) { .file => true, .function => false },
        .function fa => switch (b) { .file => false, .function fb => fa == fb },
    };
}

pub struct FolderFields {
    hooks: FolderHooks,
    own_objects: OwnObjects = OwnObjects{},

    fn isTestedForTypeOrTruthiness(e_in: ExprId): bool {
        let e = e_in;
        while (true) {
            switch (_.hooks.parent_of_expr_fn(_.hooks.ctx, e)) {
                .expr parent => {
                    if (parent == EXPR_NONE) return false;
                    const info = _.hooks.expr_info_fn(_.hooks.ctx, parent);
                    switch (info.tag) {
                        .Unary => return info.un_op == .Typeof || info.un_op == .Not,
                        .Binary => return info.bin_op == .And || info.bin_op == .Or,
                        .Cond => return true,
                        .TypeAssertion => { if (info.left == e) { e = parent; continue; } return false; },
                        else => return false,
                    }
                },
                .stmt user => return _.hooks.stmt_info_fn(_.hooks.ctx, user).tag == .If,
                else => return false,
            }
        }
    }

    fn outermostAssertion(e: ExprId): ExprId { return _.hooks.outermost_assertion_fn(_.hooks.ctx, e); }

    fn parentExpr(e: ExprId): ExprId? {
        return switch (_.hooks.parent_of_expr_fn(_.hooks.ctx, e)) {
            .expr p => if (p != EXPR_NONE) p else null,
            else => null,
        };
    }

    fn noteReadOfOwnObject(*_, e: ExprId) {
        if (!_.isTestedForTypeOrTruthiness(e)) return;
        const tn_opt = _.findTypeOfOwnObject(e);
        if (tn_opt == null) return;
        _.own_objects.insertTypeOfRead(e, tn_opt.?);
        _.hooks.record_condition_fn(_.hooks.ctx, e, true);
        _.hooks.set_effect_fn(_.hooks.ctx, e, .MemberRead);
        _.hooks.mark_folded_by_build_alone_fn(_.hooks.ctx, e);
    }

    fn typeOfOwnObject(operand: ExprId): Atom? {
        return _.own_objects.getTypeOfRead(_.hooks.skip_type_assertions_fn(_.hooks.ctx, operand));
    }

    fn findTypeOfOwnObject(*_, e: ExprId): Atom? {
        const info = _.hooks.expr_info_fn(_.hooks.ctx, e);
        if (info.tag == .Ident) {
            const bind_opt = _.hooks.static_binding_fn(_.hooks.ctx, e); if (bind_opt == null) return null;
            const variable = switch (bind_opt.?) { .symbol s => s, else => return null };
            const lit_opt = _.findLiteralOf(variable); if (lit_opt == null) return null;
            const unit_opt = _.findDeclarationUnit(variable); if (unit_opt == null) return null;
            const lit_info = _.hooks.expr_info_fn(_.hooks.ctx, lit_opt.?);
            if (info.pos > lit_info.end) {
                if (c := _.climb(e, unit_opt.?, .Maybe)) { * = c; return KNOWN_OBJECT; }
            }
            return null;
        }
        if (info.tag != .Dot) return null;
        const mk_opt = _.hooks.member_key_fn(_.hooks.ctx, e); if (mk_opt == null) return null;
        const mk = mk_opt.?;
        const name = switch (mk.key) { .name n => n, .other => return null };
        if (_.hooks.is_assignment_target_fn(_.hooks.ctx, e) || _.hooks.is_delete_operand_fn(_.hooks.ctx, e)) return null;
        const obj = _.hooks.skip_type_assertions_fn(_.hooks.ctx, mk.object);
        if (_.hooks.expr_info_fn(_.hooks.ctx, obj).tag != .Ident) return null;
        const bind_opt = _.hooks.static_binding_fn(_.hooks.ctx, obj); if (bind_opt == null) return null;
        return switch (bind_opt.?) {
            .symbol variable => _.findTypeOfOwnField(e, variable, name),
            .commonjs cjs => blk: {
                if (cjs != .Module) break :blk null;
                const loader = _.hooks.find_loader_name_fn(_.hooks.ctx, obj);
                const is_mod = loader != null && loader.? == .Module;
                if (name == KNOWN_EXPORTS && is_mod && _.isFirstInFile(e)) break :blk KNOWN_OBJECT;
                break :blk null;
            },
            else => null,
        };
    }

    fn findLiteralOf(variable: SymbolId): ExprId? {
        if (!_.hooks.is_stable_binding_fn(_.hooks.ctx, variable)) return null;
        const val = switch (_.hooks.binding_init_fn(_.hooks.ctx, variable)) { .expression ex => ex, .other => return null };
        const literal = _.hooks.skip_type_assertions_fn(_.hooks.ctx, val);
        return if (_.hooks.expr_info_fn(_.hooks.ctx, literal).tag == .Object) literal else null;
    }

    fn findDeclarationUnit(variable: SymbolId): CodeUnit? {
        const pat_opt = _.hooks.symbol_single_var_decl_fn(_.hooks.ctx, variable); if (pat_opt == null) return null;
        const pattern = pat_opt.?;
        if (!_.hooks.pat_is_ident_fn(_.hooks.ctx, pattern)) return null;
        const lit_opt = _.findLiteralOf(variable); if (lit_opt == null) return null;
        const decl = switch (_.hooks.parent_of_expr_fn(_.hooks.ctx, _.outermostAssertion(lit_opt.?))) {
            .var_init d => d,
            else => return null,
        };
        if (_.hooks.var_decl_info_fn(_.hooks.ctx, decl).pat != pattern) return null;
        const stmt = _.hooks.var_stmt_fn(_.hooks.ctx, decl);
        return switch (_.hooks.parent_of_stmt_fn(_.hooks.ctx, stmt)) {
            .file => CodeUnit{ file: {} },
            .fn_body f => CodeUnit{ function: f },
            else => null,
        };
    }

    fn findTypeOfOwnField(*_, read: ExprId, variable: SymbolId, name: Atom): Atom? {
        const lit_opt = _.findLiteralOf(variable); if (lit_opt == null) return null;
        const lit_info = _.hooks.expr_info_fn(_.hooks.ctx, lit_opt.?);
        if (lit_info.tag != .Object) return null;
        let val_opt: ExprId? = null;
        for (pid of lit_info.props) {
            switch (_.hooks.prop_key_fn(_.hooks.ctx, pid)) {
                .name k => {
                    if (k == name) {
                        val_opt = _.hooks.skip_type_assertions_fn(_.hooks.ctx, _.hooks.prop_value_fn(_.hooks.ctx, pid));
                        break;
                    }
                },
                .other => {},
            }
        }
        if (val_opt == null) return null;
        const type_name: Atom = switch (_.hooks.expr_info_fn(_.hooks.ctx, val_opt.?).tag) {
            .Object, .Array, .Regex => KNOWN_OBJECT,
            .Fn => KNOWN_FUNCTION,
            else => return null,
        };
        const unit_opt = _.findDeclarationUnit(variable); if (unit_opt == null) return null;
        const unit = unit_opt.?;
        if (own_lit := _.findOwnLiteral(variable)) {
            const read_info = _.hooks.expr_info_fn(_.hooks.ctx, read);
            const own_lit_info = _.hooks.expr_info_fn(_.hooks.ctx, own_lit.literal);
            if (read_info.pos <= own_lit_info.end) return null;
            if (calls := _.climb(read, unit, .Never)) {
                for (st of own_lit.stores.slice()) {
                    if (st.name == name && !_.isEvaluatedBehind(st.expr, read, calls.slice(), unit)) return null;
                }
                return type_name;
            }
        }
        return null;
    }

    fn isEvaluatedBehind(later: ExprId, read: ExprId, calls: []const CallInPlace, unit: CodeUnit): bool {
        const pos = _.hooks.expr_info_fn(_.hooks.ctx, later).pos;
        if (pos < _.hooks.expr_info_fn(_.hooks.ctx, read).end) return false;
        for (it of calls) {
            const ci = _.hooks.expr_info_fn(_.hooks.ctx, it.call);
            const ce = _.hooks.expr_info_fn(_.hooks.ctx, it.callee);
            if (pos >= ci.pos && pos < ci.end && !(pos >= ce.pos && pos < ce.end)) return false;
        }
        if (c := _.climb(later, unit, .Maybe)) { * = c; return true; }
        return false;
    }

    fn ensureNamesIndex(*_) {
        if (_.own_objects.names_initialized) return;
        _.own_objects.names_initialized = true;
        let idx: u32 = 0;
        while (idx < _.hooks.expr_count) : (idx += 1) {
            if (_.hooks.expr_info_fn(_.hooks.ctx, idx).tag == .Ident) {
                switch (_.hooks.binding_fn(_.hooks.ctx, idx)) {
                    .symbol sym => _.own_objects.names_by_variable.push(SymExprPair{ sym: sym, expr: idx }),
                    else => {},
                }
            }
        }
        const n = _.own_objects.names_by_variable.len;
        let i: usize = 1;
        while (i < n) : (i += 1) {
            const key = unsafe { _.own_objects.names_by_variable.ptr.?[i] };
            let j = i;
            while (j > 0 && (unsafe { _.own_objects.names_by_variable.ptr.?[j - 1].sym }) > key.sym) : (j -= 1) {
                unsafe { _.own_objects.names_by_variable.ptr.?[j] = _.own_objects.names_by_variable.ptr.?[j - 1]; }
            }
            unsafe { _.own_objects.names_by_variable.ptr.?[j] = key; }
        }
    }

    fn namesOf(*_, variable: SymbolId): []const SymExprPair {
        _.ensureNamesIndex();
        const all = _.own_objects.names_by_variable.slice();
        let lo: usize = 0; let hi: usize = all.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (all[mid].sym < variable) lo = mid + 1 else hi = mid;
        }
        let end = lo;
        while (end < all.len && all[end].sym == variable) end += 1;
        return all[lo..end];
    }

    fn findOwnLiteral(*_, variable: SymbolId): OwnLiteral? {
        if (cached := _.own_objects.findCachedLiteral(variable)) {
            if (v := unsafe { cached.value }) return v.cloneLiteral();
            return null;
        }
        let found = _.inspectLiteralUses(variable);
        let copy: OwnLiteral? = null;
        if (v := found) copy = v.cloneLiteral();
        _.own_objects.literals.push(LiteralCacheEntry{ sym: variable, value: move found });
        return move copy;
    }

    fn inspectLiteralUses(*_, variable: SymbolId): OwnLiteral? {
        const lit_opt = _.findLiteralOf(variable); if (lit_opt == null) return null;
        const literal = lit_opt.?;
        const lit_info = _.hooks.expr_info_fn(_.hooks.ctx, literal);
        if (lit_info.tag != .Object) return null;
        if (_.hooks.is_exported_var_fn(_.hooks.ctx, variable) || _.hooks.is_visible_to_eval_fn(_.hooks.ctx, variable)
            || _.hooks.is_named_implicitly_fn(_.hooks.ctx, variable) || _.hooks.has_eval_scopes_fn(_.hooks.ctx))
        {
            return null;
        }
        let names = VecBuf<Atom>{};
        for (pid of lit_info.props) {
            const pname = switch (_.hooks.prop_key_fn(_.hooks.ctx, pid)) { .name n => n, .other => return null };
            const pkind = _.hooks.prop_kind_fn(_.hooks.ctx, pid);
            let dup = false;
            for (existing of names.slice()) { if (existing == pname) { dup = true; break; } }
            if ((pkind != .Init && pkind != .Shorthand) || pname == KNOWN_PROTO || dup) return null;
            names.push(pname);
        }
        let stores = VecBuf<AtomExprPair>{};
        for (pair of _.namesOf(variable)) {
            const mention = _.outermostAssertion(pair.expr);
            const user_opt = _.parentExpr(mention); if (user_opt == null) return null;
            const user = user_opt.?;
            const uinfo = _.hooks.expr_info_fn(_.hooks.ctx, user);
            if (uinfo.tag == .Unary && uinfo.un_op == .Typeof) continue;
            if (uinfo.tag != .Dot) return null;
            const mk_opt = _.hooks.member_key_fn(_.hooks.ctx, user); if (mk_opt == null) return null;
            const mk = mk_opt.?;
            const mname = switch (mk.key) { .name n => n, .other => return null };
            let in_names = false;
            for (existing of names.slice()) { if (existing == mname) { in_names = true; break; } }
            if (mk.object != mention || !in_names || _.isCalledOrDeleted(user)) return null;
            if (_.hooks.is_assignment_target_fn(_.hooks.ctx, user)) stores.push(AtomExprPair{ name: mname, expr: user });
        }
        return OwnLiteral{ literal: literal, stores: move stores };
    }

    fn isCalledOrDeleted(member: ExprId): bool {
        const user_opt = _.parentExpr(_.outermostAssertion(member)); if (user_opt == null) return false;
        const info = _.hooks.expr_info_fn(_.hooks.ctx, user_opt.?);
        return switch (info.tag) {
            .Call, .TaggedTemplate => _.hooks.skip_type_assertions_fn(_.hooks.ctx, info.callee) == member,
            .Unary => info.un_op == .Delete,
            else => false,
        };
    }

    fn climb(e: ExprId, unit: CodeUnit, repeats: Repeats): VecBuf<CallInPlace>? {
        let calls = VecBuf<CallInPlace>{};
        let node = Node{ expression: e };
        while (true) {
            const parent = switch (node) {
                .expression ch => _.hooks.parent_of_expr_fn(_.hooks.ctx, ch),
                .statement ch => _.hooks.parent_of_stmt_fn(_.hooks.ctx, ch),
            };
            switch (parent) {
                .expr user => {
                    if (user == EXPR_NONE || (repeats == .Never && _.isTargetOfPattern(node, user))) return null;
                    node = Node{ expression: user };
                },
                .prop pid => {
                    const owner = _.hooks.prop_owner_fn(_.hooks.ctx, pid); if (owner == null) return null;
                    if (repeats == .Never && _.hooks.expr_info_fn(_.hooks.ctx, owner.?).tag == .Jsx) return null;
                    node = Node{ expression: owner.? };
                },
                .prop_key pid => {
                    const owner = _.hooks.prop_owner_fn(_.hooks.ctx, pid); if (owner == null) return null;
                    if (repeats == .Never && _.hooks.expr_info_fn(_.hooks.ctx, owner.?).tag == .Jsx) return null;
                    node = Node{ expression: owner.? };
                },
                .var_init decl => node = Node{ statement: _.hooks.var_stmt_fn(_.hooks.ctx, decl) },
                .stmt user => {
                    if (repeats == .Never && _.hooks.stmt_info_fn(_.hooks.ctx, user).tag == .Loop) return null;
                    node = Node{ statement: user };
                },
                .fn_body f => {
                    if (codeUnitEq(unit, CodeUnit{ function: f })) return calls;
                    const cip = _.findCallInPlace(f); if (cip == null) return null;
                    calls.push(cip.?);
                    node = Node{ expression: cip.?.call };
                },
                .file => { if (codeUnitEq(unit, CodeUnit{ file: {} })) return calls; return null; },
                .none => return null,
            }
        }
    }

    fn isTargetOfPattern(node: Node, assignment: ExprId): bool {
        const info = _.hooks.expr_info_fn(_.hooks.ctx, assignment);
        if (info.tag != .Assign) return false;
        const ch = switch (node) { .expression x => x, .statement => return false };
        if (ch != info.target) return false;
        const ttag = _.hooks.expr_info_fn(_.hooks.ctx, info.target).tag;
        return ttag == .Array || ttag == .Object;
    }

    fn findCallInPlace(f: FnId): CallInPlace? {
        if ((_.hooks.fn_flags_fn(_.hooks.ctx, f) & (FN_FLAG_ASYNC | FN_FLAG_GENERATOR)) != 0) return null;
        if (!_.hooks.is_called_only_where_written_fn(_.hooks.ctx, f)) return null;
        const callee = switch (_.hooks.fn_owner_fn(_.hooks.ctx, f)) { .expr c => c, .other => return null };
        const call = _.parentExpr(callee); if (call == null) return null;
        return CallInPlace{ call: call.?, callee: callee };
    }

    fn isFirstInFile(e: ExprId): bool {
        let node = Node{ expression: e };
        while (true) {
            switch (node) {
                .expression ch => {
                    switch (_.hooks.parent_of_expr_fn(_.hooks.ctx, ch)) {
                        .expr user => {
                            if (user == EXPR_NONE) return false;
                            const uinfo = _.hooks.expr_info_fn(_.hooks.ctx, user);
                            let is_first = false;
                            switch (uinfo.tag) {
                                .Unary => is_first = true,
                                .Binary, .Cond => is_first = uinfo.left == ch || _.evaluatesConstantsAlone(uinfo.left),
                                .Call => {
                                    if (uinfo.callee == ch) {
                                        is_first = true;
                                        for (arg of uinfo.call_args) {
                                            if (!_.evaluatesConstantsAlone(arg)) { is_first = false; break; }
                                        }
                                    }
                                },
                                else => { if (op := _.hooks.type_assertion_operand_fn(_.hooks.ctx, user)) is_first = op == ch; },
                            }
                            if (!is_first) return false;
                            node = Node{ expression: user };
                        },
                        .stmt user => {
                            const stag = _.hooks.stmt_info_fn(_.hooks.ctx, user).tag;
                            if (stag != .Expr && stag != .If) return false;
                            node = Node{ statement: user };
                        },
                        else => return false,
                    }
                },
                .statement ch => {
                    switch (_.hooks.parent_of_stmt_fn(_.hooks.ctx, ch)) {
                        .file => return _.runsNothingBefore(ch, _.hooks.file_body_fn(_.hooks.ctx)),
                        .fn_body f => {
                            const stmts = switch (_.hooks.fn_body_fn(_.hooks.ctx, f)) { .block s => s, .expr => return false };
                            const cip = _.findCallInPlace(f); if (cip == null) return false;
                            if (_.hooks.fn_has_param_defaults_or_patterns_fn(_.hooks.ctx, f)) return false;
                            if (!_.runsNothingBefore(ch, stmts)) return false;
                            node = Node{ expression: cip.?.callee };
                        },
                        .stmt user => {
                            const sinfo = _.hooks.stmt_info_fn(_.hooks.ctx, user);
                            if (sinfo.tag == .If && _.evaluatesConstantsAlone(sinfo.test_expr)) {
                                node = Node{ statement: user };
                            } else return false;
                        },
                        else => return false,
                    }
                },
            }
        }
    }

    fn runsNothingBefore(target: StmtId, stmts: []const StmtId): bool {
        for (it of stmts) {
            if (it == target) return true;
            const sinfo = _.hooks.stmt_info_fn(_.hooks.ctx, it);
            switch (sinfo.tag) {
                .Empty, .Fn, .Directive => {},
                .Var => {
                    for (did of sinfo.var_decls) {
                        const vd = _.hooks.var_decl_info_fn(_.hooks.ctx, did);
                        if (!_.hooks.pat_is_ident_fn(_.hooks.ctx, vd.pat)) return false;
                        if (vd.init != EXPR_NONE && !_.evaluatesConstantsAlone(vd.init)) return false;
                    }
                },
                else => return false,
            }
        }
        return true;
    }

    fn evaluatesConstantsAlone(e_in: ExprId): bool {
        const e = _.hooks.skip_type_assertions_fn(_.hooks.ctx, e_in);
        const info = _.hooks.expr_info_fn(_.hooks.ctx, e);
        return switch (info.tag) {
            .Null, .True, .False, .Number, .Str, .Regex, .This, .Fn => true,
            .Ident => blk: {
                const bind = _.hooks.static_binding_fn(_.hooks.ctx, e);
                if (bind == null) break :blk false;
                break :blk switch (bind.?) { .symbol, .commonjs => true, else => false };
            },
            .Unary => (info.un_op == .Typeof || info.un_op == .Not || info.un_op == .Void) && _.evaluatesConstantsAlone(info.left),
            .Binary => (info.bin_op == .EqEqEq || info.bin_op == .NotEqEq || info.bin_op == .EqEq
                || info.bin_op == .NotEq || info.bin_op == .And || info.bin_op == .Or)
                && _.evaluatesTypeTestOrConstant(info.left) && _.evaluatesTypeTestOrConstant(info.right),
            .Object => info.props.len == 0,
            .Array => info.items_empty,
            else => false,
        };
    }

    fn evaluatesTypeTestOrConstant(e_in: ExprId): bool {
        const e = _.hooks.skip_type_assertions_fn(_.hooks.ctx, e_in);
        const tag = _.hooks.expr_info_fn(_.hooks.ctx, e).tag;
        if (tag == .Ident || tag == .This || tag == .Fn || tag == .Regex || tag == .Object || tag == .Array) return false;
        return _.evaluatesConstantsAlone(e);
    }

    ~init() {}
}
