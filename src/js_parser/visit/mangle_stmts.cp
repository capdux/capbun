// Source: bun-v1.5.0 src/js_parser/visit/mangle_stmts.rs | Eco: decouple
//! Minifies statements that have been visited.

import kv from "../../ast/known_value.cp";
import simp from "../../ast/simplify.cp";

pub const Loc = kv.Loc; pub const Ref = kv.Ref; pub const StackCheck = kv.StackCheck;
pub const OpCode = kv.OpCode; pub const Known = kv.Known;
pub const AstStore = simp.AstStore; pub const OwnedBuf = simp.OwnedBuf;
pub const HelperContext = simp.HelperContext;
pub const Expr = simp.Expr; pub const ExprData = simp.ExprData;
pub const MAX_NESTING: usize = simp.MAX_NESTING;

pub enum CaseLiveness {
    can_match,
    /// Only runs after the case before it.
    fall_through,
    /// Never runs, but declares something that the other cases see.
    declares,
    dead,
}

pub enum StmtsKind { fn_body, loop_body, other }
pub enum LocalKind { k_var, k_let, k_const }
pub enum LocalOrigin { normal, other }
pub enum Equality { equal, not_equal, unknown, require_main_and_module }
pub enum BindingKind { b_identifier, b_other }

pub struct LocRef { loc: Loc = Loc.EMPTY, ref_: Ref = Ref{} }
pub struct Decl { binding_kind: BindingKind = .b_identifier, binding_ref: Ref = Ref{}, binding_loc: Loc = Loc.EMPTY, value: Expr? = null }

pub struct SLocal {
    kind: LocalKind = .k_let,
    is_export: bool = false,
    origin: LocalOrigin = .normal,
    decls: OwnedBuf<Decl>,
    static fn init(kind: LocalKind, is_export: bool, origin: LocalOrigin): SLocal {
        return SLocal{ kind: kind, is_export: is_export, origin: origin, decls: OwnedBuf<Decl>.init() };
    }
    ~init() {}
    fn canMergeWith(other: SLocal): bool {
        return _.kind == other.kind && _.is_export == other.is_export && _.origin == other.origin;
    }
}

pub struct SExpr { value: Expr, does_not_affect_tree_shaking: bool = false }
pub struct SIf { test: Expr, yes: Stmt, no: Stmt? = null, else_loc: Loc = Loc.EMPTY }
pub struct SReturn { value: Expr? = null }
pub struct SThrow { value: Expr }
pub struct SBreak { label: LocRef? = null }
pub struct SContinue { label: LocRef? = null }
pub struct SFor { init: Stmt? = null, test: Expr? = null, update: Expr? = null, body: Stmt }
pub struct SBlock { stmts: []const Stmt = [] }
pub struct Case { loc: Loc = Loc.EMPTY, value: Expr? = null, body: []const Stmt = [] }
pub struct SSwitch { test: Expr, body_loc: Loc = Loc.EMPTY, cases: []Case = [] }
pub struct Catch { body: []const Stmt = [] }
pub struct Finally { loc: Loc = Loc.EMPTY, stmts: []const Stmt = [] }
pub struct STry { body_loc: Loc = Loc.EMPTY, body: []const Stmt = [], catch_clause: Catch? = null, finally_clause: Finally? = null }

pub union(enum) StmtData {
    s_empty: void, s_local: *SLocal!, s_expr: *SExpr!, s_switch: *SSwitch!,
    s_if: *SIf!, s_return: *SReturn!, s_throw: *SThrow!, s_break: *SBreak!,
    s_continue: *SContinue!, s_for: *SFor!, s_block: *SBlock!, s_try: *STry!,
    s_class: void, s_comment: void, s_debugger: void, s_other: void,
}

pub struct Stmt {
    data: StmtData,
    loc: Loc = Loc.EMPTY,
    static fn init(data: StmtData, loc: Loc): Stmt { return Stmt{ data: data, loc: loc }; }
}

pub struct SymbolUse { use_count_estimate: u32 = 0 }

pub struct MangleStmtsOptions {
    bundle: bool = false,
    should_mangle: bool = true,
    minifies_for_size: bool = true,
    is_library: bool = false,
    minify_keep_names: bool = false,
    is_in_module_scope: bool = false,
    contains_direct_eval: bool = false,
    is_async_generator: bool = false,
    is_outside_fn_or_arrow: bool = false,
    may_be_commonjs_with_imports: bool = false,
}

pub const RemoveConstFn = *const fn (*!?, []Stmt);
pub const KeepDeadStmtFn = *const fn (*!?, Stmt) bool;
pub const KeepDeadStmtsFn = *const fn (*!?, []const Stmt) bool;
pub const RefVoidFn = *const fn (*!?, Ref);
pub const SubstStmtFn = *const fn (*!?, Stmt, Ref, Decl, *usize!) bool;
pub const RefBoolFn = *const fn (*!?, Ref) bool;
pub const RefU32Fn = *const fn (*!?, Ref) u32;
pub const RefSetU32Fn = *const fn (*!?, Ref, u32);
pub const ExprBoolFn = *const fn (*!?, Expr) bool;
pub const StmtBoolFn = *const fn (*!?, Stmt) bool;
pub const ToBoolFn = *const fn (*!?, ExprData) Known?;
pub const StrictEqlFn = *const fn (*!?, ExprData, ExprData) Equality;

pub struct MangleStmtsCallbacks {
    user_ctx: *!? = null,
    remove_inlined_constants: RemoveConstFn? = null,
    should_keep_stmt_in_dead_cf: KeepDeadStmtFn? = null,
    should_keep_stmts_in_dead_cf: KeepDeadStmtsFn? = null,
    ignore_usage: RefVoidFn? = null,
    substitute_single_use_in_stmt: SubstStmtFn? = null,
    is_dynamic_import_ns_local: RefBoolFn? = null,
    get_ns_tracked_uses: RefU32Fn? = null,
    set_ns_tracked_uses: RefSetU32Fn? = null,
    has_auto_accessor_class: ExprBoolFn? = null,
    is_anonymous_named: ExprBoolFn? = null,
    can_skip_evaluating: ExprBoolFn? = null,
    statement_cares_about_scope: StmtBoolFn? = null,
    to_boolean: ToBoolFn? = null,
    strict_eql: StrictEqlFn? = null,
}

pub struct StmtMangler {
    store: *AstStore!,
    helper: HelperContext,
    options: MangleStmtsOptions = MangleStmtsOptions{},
    stack_check: StackCheck = StackCheck{},
    is_control_flow_dead: bool = false,
    symbols: OwnedBuf<SymbolUse>,
    callbacks: MangleStmtsCallbacks = MangleStmtsCallbacks{},

    static fn init(store: *AstStore!, helper: HelperContext, options: MangleStmtsOptions, callbacks: MangleStmtsCallbacks): StmtMangler {
        return StmtMangler{
            store: store, helper: helper, options: options,
            symbols: OwnedBuf<SymbolUse>.init(), callbacks: callbacks,
        };
    }
    ~init() {}

    /// Whether `mangleStmts` can change them.
    fn mayMangleStmts(stmts: []const Stmt): bool {
        if (stmts.len == 0) return false;
        if (stmts.len == 1 && !_.options.should_mangle) {
            switch (stmts[0].data) { .s_local, .s_empty => return true, else => return false }
        }
        return true;
    }

    fn mangleStmts(*_, stmts: []Stmt, kind: StmtsKind): OwnedBuf<Stmt> {
        _.removeInlinedConstants(stmts);
        return _.mergeAdjacentStmts(stmts, kind, 0);
    }

    /// Whether a statement that follows a "throw" or another jump in its list has to stay.
    fn shouldKeepUnreachableStmt(stmt: Stmt): bool {
        // An "export {id}" anywhere in the file can name a declaration of the module scope
        let is_exportable = false;
        if (_.options.is_in_module_scope) {
            switch (stmt.data) {
                .s_class => is_exportable = true,
                .s_local => |local| is_exportable = unsafe { local.*.kind != .k_var },
                else => {}
            }
        }
        return is_exportable || _.shouldKeepStmtInDeadCf(stmt);
    }

    fn mergeAdjacentStmts(*_, stmts: []const Stmt, kind: StmtsKind, nesting: usize): OwnedBuf<Stmt> {
        // Ignore top-level declarations, direct eval scopes, and library builds.
        const can_inline = !_.options.is_in_module_scope && !_.options.contains_direct_eval && !_.options.is_library;
        let result = OwnedBuf<Stmt>.init();
        result.reserve(stmts.len);
        let is_cf_dead = false;
        let early_return = false;
        let nestable_tail_len: usize? = if (nesting > 0) stmts.len else null;
        let merged_tests: usize = 0;
        let idx: usize = 0;
        while (idx < stmts.len) : (idx += 1) {
            const stmt = stmts[idx];
            const rest = stmts[idx + 1..];
            if (is_cf_dead && !_.shouldKeepUnreachableStmt(stmt)) continue;

            let did_inline = false;
            let steps: usize = 0;
            while (can_inline && _.inlineLastDeclaration(&result, stmt, &steps)) did_inline = true;

            const prev_opt: StmtData? = if (result.isEmpty()) null else unsafe { result.ptr[result.len() - 1].data };
            switch (stmt.data) {
                .s_empty => continue,
                .s_local => |s| {
                    // Merge adjacent local statements
                    if (prev := prev_opt) {
                        switch (prev) {
                            .s_local => |prev_local| {
                                if (unsafe { s.*.canMergeWith(prev_local.*) }) {
                                    unsafe { prev_local.*.decls.appendSlice(s.*.decls.slice()); }
                                    continue;
                                }
                            }
                            else => {}
                        }
                    }
                }
                .s_expr => |s| {
                    if (did_inline && _.options.should_mangle) {
                        if (val := simp.simplifyUnusedExpr(&_.helper, unsafe { s.value })) {
                            unsafe { s.value = val; }
                        } else continue;
                    }
                    // Merge adjacent expression statements
                    if (prev_expr := _.lastExprStmt(result.slice())) {
                        unsafe {
                            prev_expr.does_not_affect_tree_shaking = prev_expr.does_not_affect_tree_shaking && s.does_not_affect_tree_shaking;
                            prev_expr.value = simp.binary(_.store, .bin_comma, prev_expr.value, s.value);
                        }
                        continue;
                    }
                    // "var a; a = b;" => "var a = b;"
                    if (prev := prev_opt) {
                        switch (prev) {
                            .s_local => |prev_local| {
                                const pl = unsafe { prev_local.* };
                                if (pl.kind == .k_var && pl.decls.len() == 1) {
                                    const d0 = unsafe { pl.decls.ptr[0] };
                                    if (d0.value == null && d0.binding_kind == .b_identifier) {
                                        switch (unsafe { s.*.value.data }) {
                                            .e_binary => |assign| {
                                                const ab = unsafe { assign.* };
                                                if (ab.op == .bin_assign) {
                                                    switch (ab.left.data) {
                                                        .e_identifier => |id| {
                                                            if (d0.binding_ref.eql(id.ref_)) {
                                                                unsafe { prev_local.*.decls.ptr[0].value = ab.right; }
                                                                _.ignoreUsage(id.ref_);
                                                                continue;
                                                            }
                                                        }
                                                        else => {}
                                                    }
                                                }
                                            }
                                            else => {}
                                        }
                                    }
                                }
                            }
                            else => {}
                        }
                    }
                }
                .s_switch => |s| {
                    let test_e = unsafe { s.*.test };
                    * = _.absorbLastExprStmt(&result, &test_e);
                    unsafe { s.*.test = test_e; }
                }
                .s_if => |s| {
                    let test_e = unsafe { s.*.test };
                    * = _.absorbLastExprStmt(&result, &test_e);
                    unsafe { s.*.test = test_e; }

                    const s_yes = unsafe { s.*.yes };
                    if (_.options.should_mangle && isJumpStatement(s_yes)) {
                        // "if (a) return c; if (b) return c;" => "if (a || b) return c;"
                        let did_merge_if = false;
                        if (!result.isEmpty()) {
                            const last_data = unsafe { result.ptr[result.len() - 1].data };
                            switch (last_data) {
                                .s_if => |prev_if| {
                                    const p = unsafe { prev_if.* };
                                    if (p.no == null && _.jumpStmtsLookTheSame(p.yes, s_yes) && (merged_tests % 32 != 0 || !simp.isNestedTooDeep(p.test))) {
                                        const is_chain = simp.operandsOf(test_e, .bin_logical_or) != null;
                                        merged_tests = if (is_chain) 0 else merged_tests + 1;
                                        test_e = simp.joinWithOr(_.store, p.test, test_e);
                                        unsafe { s.*.test = test_e; }
                                        * = result.pop();
                                        did_merge_if = true;
                                    }
                                }
                                else => {}
                            }
                        }
                        if (!did_merge_if) merged_tests = 0;

                        // "while (x) { if (y) continue; z(); }" => "while (x) { if (!y) z(); }"
                        if (isImplicitJump(s_yes, kind) && nesting < MAX_NESTING && _.stack_check.isSafeToRecurse()) {
                            let tail_len: usize = 0;
                            if (cached := nestable_tail_len) {
                                tail_len = cached;
                            } else {
                                let k: usize = stmts.len;
                                while (k > 0) {
                                    k -= 1;
                                    if (_.statementCaresAboutScope(stmts[k])) break;
                                    tail_len += 1;
                                }
                                nestable_tail_len = tail_len;
                            }
                            if (rest.len <= tail_len) {
                                let combined = OwnedBuf<Stmt>.init();
                                if (no_stmt := unsafe { s.*.no }) combined.push(no_stmt);
                                combined.appendSlice(rest);
                                _.stack_check = _.stack_check.next();
                                const body = _.mergeAdjacentStmts(combined.slice(), kind, nesting + 1);
                                _.stack_check.depth -= 1;
                                const body_loc = if (body.isEmpty()) s_yes.loc else unsafe { body.ptr[0].loc };
                                const neg_test = simp.simplifyBooleanExpr(&_.helper, simp.exprNot(_.store, test_e));
                                const yes_single = _.stmtsToSingleStmt(body_loc, body.slice());
                                _.mangleIf(&result, stmt.loc, neg_test, yes_single, null);
                                early_return = true;
                                break;
                            }
                        }

                        // "if (a) return b; else if (c) return d; else return e;" => "if (a) return b; if (c) return d; return e;"
                        if (!isIfNestedTooDeep(stmt)) {
                            let last = stmt;
                            while (true) {
                                let next_no: Stmt? = null;
                                switch (last.data) {
                                    .s_if => |if_ptr| {
                                        if (isJumpStatement(unsafe { if_ptr.*.yes })) {
                                            if (no_s := unsafe { if_ptr.*.no }) {
                                                unsafe { if_ptr.*.no = null; }
                                                next_no = no_s;
                                            }
                                        }
                                    }
                                    else => {}
                                }
                                if (no_s := next_no) {
                                    result.push(last);
                                    last = no_s;
                                } else break;
                            }
                            _.appendIfOrLabelBodyPreservingScope(&result, last);
                            if (!result.isEmpty() && isJumpStatement(unsafe { result.ptr[result.len() - 1] })) is_cf_dead = true;
                            continue;
                        }
                    }
                }
                .s_return => |s| {
                    let is_merged = false;
                    if (val := unsafe { s.value }) {
                        let v = val;
                        is_merged = _.absorbLastExprStmt(&result, &v);
                        unsafe { s.value = v; }
                    }
                    is_cf_dead = !is_merged || _.options.should_mangle;
                }
                .s_throw => |s| {
                    let v = unsafe { s.value };
                    const is_merged = _.absorbLastExprStmt(&result, &v);
                    unsafe { s.value = v; }
                    is_cf_dead = !is_merged || _.options.should_mangle;
                }
                .s_break, .s_continue => is_cf_dead = true,
                .s_for => |s| {
                    if (_.options.should_mangle) _.absorbIntoForInit(&result, s);
                }
                else => {}
            }
            result.push(stmt);
        }

        if (!early_return && _.options.should_mangle) {
            _.dropTrailingJump(&result, kind);
            _.mergeIntoTrailingJump(&result);
        }
        return move result;
    }

    /// "let x = fn(); return x.y();" => "return fn().y();"
    fn inlineLastDeclaration(*_, result: *OwnedBuf<Stmt>, stmt: Stmt, steps: *usize): bool {
        if (result.isEmpty()) return false;
        let local_ptr: *SLocal! = undefined;
        switch (unsafe { result.ptr[result.len() - 1].data }) {
            .s_local => |lp| local_ptr = lp,
            else => return false,
        }
        const local = unsafe { local_ptr.* };
        if ((local.kind != .k_let && local.kind != .k_const) || local.is_export) return false;
        if (local.decls.isEmpty()) return false;
        const last = unsafe { local.decls.ptr[local.decls.len() - 1] };
        if (last.binding_kind != .b_identifier) return false;
        const id = last.binding_ref;
        const sym_idx: usize = @as(usize, @intCast(id.inner_index));
        if (sym_idx >= _.symbols.len() || unsafe { _.symbols.ptr[sym_idx].use_count_estimate } != 1) return false;

        let must_stay = false;
        if (val := last.value) {
            if (_.hasAutoAccessorClass(val)) {
                must_stay = true;
            } else {
                must_stay = (!_.options.bundle || _.options.minify_keep_names) && _.isAnonymousNamed(val);
            }
        } else {
            must_stay = !_.options.should_mangle;
        }
        if (must_stay || !_.substituteSingleUseInStmt(stmt, id, last, steps)) return false;

        // `const ns = await import(x); return ns` — mark namespace as escaping if untracked.
        if (_.isDynamicImportNsLocal(id) && _.getNsTrackedUses(id) == 0) {
            _.setNsTrackedUses(id, std.math.maxInt(u32));
        }
        unsafe {
            * = local_ptr.*.decls.pop();
            if (local_ptr.*.decls.isEmpty()) * = result.pop();
        }
        return true;
    }

    /// The last statement, if it can be joined to the next one with a comma.
    fn lastExprStmt(result: []const Stmt): (*SExpr!)? {
        if (result.len == 0 || !_.options.minifies_for_size) return null;
        switch (result[result.len - 1].data) {
            .s_expr => |s| return s,
            else => return null,
        }
    }

    /// "a(); return b;" => "return a(), b;"
    fn absorbLastExprStmt(result: *OwnedBuf<Stmt>, into: *Expr): bool {
        const prev = _.lastExprStmt(result.slice()) ?? return false;
        into.* = simp.binary(_.store, .bin_comma, unsafe { prev.*.value }, into.*);
        * = result.pop();
        return true;
    }

    fn absorbIntoForInit(result: *OwnedBuf<Stmt>, s: *SFor!) {
        if (result.isEmpty()) return;
        const prev_data = unsafe { result.ptr[result.len() - 1].data };
        if (hasBareArrowOrPattern(prev_data)) return;

        const init_opt = unsafe { s.*.init };
        if (init_stmt := init_opt) {
            switch (init_stmt.data) {
                // "a(); for (b();;) ;" => "for (a(), b();;) ;"
                .s_expr => |init_expr| {
                    let v = unsafe { init_expr.value };
                    * = _.absorbLastExprStmt(result, &v);
                    unsafe { init_expr.value = v; }
                    return;
                }
                else => {}
            }
        } else if (_.lastExprStmt(result.slice()) != null) {
            unsafe { s.*.init = result.pop(); }
            return;
        }

        // "var a; for (var b;;) ;" => "for (var a, b;;) ;"
        switch (prev_data) {
            .s_local => |prev_local| {
                const pl = unsafe { prev_local.* };
                if (pl.kind == .k_var && !pl.is_export && pl.origin == .normal && !(_.options.bundle && _.options.is_in_module_scope)) {
                    if (init_stmt := init_opt) {
                        switch (init_stmt.data) {
                            .s_local => |init_local| {
                                if (unsafe { init_local.*.kind } != .k_var) return;
                                unsafe { prev_local.*.decls.appendSlice(init_local.*.decls.slice()); }
                            }
                            else => { return; }
                        }
                    }
                    unsafe { s.*.init = result.pop(); }
                }
            }
            else => {}
        }
    }

    fn jumpStmtsLookTheSame(left: Stmt, right: Stmt): bool {
        switch (left.data) {
            .s_break => |a| switch (right.data) { .s_break => |b| return optLocRefEql(unsafe { a.*.label }, unsafe { b.*.label }), else => return false },
            .s_continue => |a| switch (right.data) { .s_continue => |b| return optLocRefEql(unsafe { a.*.label }, unsafe { b.*.label }), else => return false },
            .s_return => |a| switch (right.data) {
                .s_return => |b| {
                    const av = unsafe { a.*.value };
                    const bv = unsafe { b.*.value };
                    if (va := av) {
                        if (vb := bv) return simp.valuesLookTheSame(_.helper, va, vb);
                        return false;
                    }
                    return bv == null;
                }
                else => return false,
            },
            .s_throw => |a| switch (right.data) {
                .s_throw => |b| return simp.valuesLookTheSame(_.helper, unsafe { a.*.value }, unsafe { b.*.value }),
                else => return false,
            },
            else => return false,
        }
    }

    fn dropTrailingJump(*_, result: *OwnedBuf<Stmt>, kind: StmtsKind) {
        if (result.isEmpty()) return;
        const last = unsafe { result.ptr[result.len() - 1] };
        if (isImplicitJump(last, kind)) {
            * = result.pop();
            return;
        }
        if (kind == .fn_body && !_.options.is_async_generator) {
            switch (last.data) {
                .s_return => |s| {
                    if (val := unsafe { s.*.value }) {
                        let is_undef_or_void = simp.operandOf(val, .un_void) != null;
                        switch (val.data) { .e_undefined => is_undef_or_void = true, else => {} }
                        if (is_undef_or_void) {
                            // "function f() { return void x(); }" => "function f() { x(); }"
                            * = result.pop();
                            _.appendSideEffects(result, last.loc, val);
                        }
                    }
                }
                else => {}
            }
        }
    }

    /// "if (a) return b; if (c) return d; return e;" => "return a ? b : c ? d : e;"
    /// "if (a) throw b; if (c) throw d; throw e;" => "throw a ? b : c ? d : e;"
    fn mergeIntoTrailingJump(*_, result: *OwnedBuf<Stmt>) {
        if (result.isEmpty()) return;
        const last = unsafe { result.ptr[result.len() - 1] };
        let val_opt: Expr? = null;
        let is_throw = false;
        switch (last.data) {
            .s_return => |s| val_opt = unsafe { s.*.value },
            .s_throw => |s| { val_opt = unsafe { s.*.value }; is_throw = true; }
            else => { return; }
        }
        * = result.pop();

        let nesting: usize = 0;
        while (!result.isEmpty()) {
            if (v := val_opt) {
                let mv = v;
                if (_.absorbLastExprStmt(result, &mv)) { val_opt = mv; continue; }
            }
            const prev = unsafe { result.ptr[result.len() - 1] };
            let if_node = SIf{ test: Expr.init(.e_undefined, prev.loc), yes: prev };
            switch (prev.data) { .s_if => |sp| if_node = unsafe { sp.* }, else => break }
            let yes_opt: Expr? = null;
            let matched = false;
            switch (if_node.yes.data) {
                .s_return => |jump| { if (!is_throw) { yes_opt = unsafe { jump.*.value }; matched = true; } }
                .s_throw => |jump| { if (is_throw) { yes_opt = unsafe { jump.*.value }; matched = true; } }
                else => {}
            }
            if (!matched || if_node.no != null || nesting == MAX_NESTING || (_.options.is_async_generator && (yes_opt == null || val_opt == null))) break;

            const yes_e = yes_opt ?? Expr.init(.e_undefined, if_node.yes.loc);
            const no_e = val_opt ?? Expr.init(.e_undefined, last.loc);
            val_opt = simp.mangleIfExpr(&_.helper, if_node.test.loc, if_node.test, yes_e, no_e);
            nesting += 1;
            * = result.pop();
        }
        switch (last.data) {
            .s_return => |s| { unsafe { s.value = val_opt; } }
            .s_throw => |s| { if (v := val_opt) unsafe { s.value = v; } }
            else => {}
        }
        result.push(last);
    }

    fn appendSideEffects(*_, stmts: *OwnedBuf<Stmt>, loc: Loc, unused: Expr) {
        if (val := simp.simplifyUnusedExpr(&_.helper, unused)) {
            stmts.push(_.allocSExpr(val, loc));
        }
    }

    fn appendIfOrLabelBodyPreservingScope(*_, stmts: *OwnedBuf<Stmt>, body: Stmt) {
        switch (body.data) {
            .s_block => |block| {
                const bs = unsafe { block.*.stmts };
                if (!_.stmtsCareAboutScope(bs)) { stmts.appendSlice(bs); return; }
            }
            else => {}
        }
        const one: [1]Stmt = [body];
        _.appendBlockPreservingScope(stmts, body.loc, one[0..1]);
    }

    fn appendBlockPreservingScope(*_, stmts: *OwnedBuf<Stmt>, loc: Loc, body: []const Stmt) {
        if (_.stmtsCareAboutScope(body)) {
            stmts.push(_.stmtsToSingleStmt(loc, body));
        } else {
            stmts.appendSlice(body);
        }
    }

    /// Appends the branch that is taken, if that is known and the other one can be dropped.
    fn appendTakenBranch(*_, stmts: *OwnedBuf<Stmt>, test_e: Expr, yes: Stmt, no: Stmt?): bool {
        const known = _.toBoolean(test_e.data) ?? return false;
        const live: Stmt? = if (known.value) yes else no;
        const dead: Stmt? = if (known.value) no else yes;
        if (d := dead) { if (_.shouldKeepStmtInDeadCf(d)) return false; }
        if (known.could_have_side_effects) {
            if (val := simp.simplifyUnusedExpr(&_.helper, test_e)) stmts.push(_.allocSExpr(val, val.loc));
        }
        if (l := live) _.appendIfOrLabelBodyPreservingScope(stmts, l);
        return true;
    }

    /// Appends the shortest way to write "if (test) yes; else no;".
    fn mangleIf(*_, stmts: *OwnedBuf<Stmt>, loc: Loc, test_in: Expr, yes_in: Stmt, no_in: Stmt?) {
        if (_.appendTakenBranch(stmts, test_in, yes_in, no_in)) return;
        let test_e = test_in;
        let yes = yes_in;
        let no = no_in;
        // Use "1" and "0" instead of "true" and "false" to be shorter
        if (known := _.toBoolean(test_e.data)) {
            if (val := known.withoutSideEffects()) {
                test_e = Expr.init(.{ .e_number = if (val) 1.0 else 0.0 }, test_e.loc);
            }
        }
        const negated = simp.operandOf(test_e, .un_not);
        let expr_opt: Expr? = null;
        switch (yes.data) {
            .s_expr => |ys| {
                const yv = unsafe { ys.*.value };
                if (!simp.isNestedTooDeep(yv)) {
                    if (ns := no) {
                        switch (ns.data) {
                            .s_expr => |ne| {
                                const nv = unsafe { ne.*.value };
                                if (!simp.isNestedTooDeep(nv)) expr_opt = simp.mangleIfExpr(&_.helper, loc, test_e, yv, nv);
                            }
                            else => {}
                        }
                    } else if (a := negated) {
                        expr_opt = simp.joinWithOr(_.store, a, yv);
                    } else {
                        expr_opt = simp.joinWithAnd(_.store, test_e, yv);
                    }
                }
            }
            .s_empty => {
                if (ns := no) {
                    switch (ns.data) {
                        .s_expr => |ne| {
                            const nv = unsafe { ne.*.value };
                            if (!simp.isNestedTooDeep(nv)) {
                                expr_opt = if (a := negated) simp.joinWithAnd(_.store, a, nv) else simp.joinWithOr(_.store, test_e, nv);
                            }
                        }
                        else => {}
                    }
                } else {
                    if (_.canSkipEvaluating(test_e)) return;
                    expr_opt = test_e;
                }
            }
            else => {}
        }
        if (expr := expr_opt) { _.appendSideEffects(stmts, loc, expr); return; }

        let skip_restructure = false;
        switch (yes.data) { .s_expr => skip_restructure = true, else => {} }
        if (!skip_restructure) {
            let no_too_deep = false;
            if (ns := no) no_too_deep = isIfNestedTooDeep(ns) || isJumpValueTooDeep(ns);
            if (!no_too_deep) {
                let handled = false;
                switch (yes.data) {
                    .s_empty => {
                        if (other := no) {
                            test_e = negated ?? simp.exprNot(_.store, test_e);
                            yes = other;
                            no = null;
                            handled = true;
                        }
                    }
                    .s_if => |inner| {
                        const in_n = unsafe { inner.* };
                        if (no == null && in_n.no == null && !isLongChain(in_n.test)) {
                            test_e = simp.joinWithAnd(_.store, test_e, in_n.test);
                            yes = in_n.yes;
                            handled = true;
                        }
                    }
                    else => {}
                }
                if (!handled) {
                    if (other := no) {
                        if (a := negated) {
                            const prev_yes = yes;
                            test_e = a;
                            yes = other;
                            no = prev_yes;
                        }
                    }
                }
            }
        }
        stmts.push(_.allocSIf(SIf{ test: test_e, yes: yes, no: no, else_loc: Loc.EMPTY }, loc));
    }

    fn mangleFor(*_, s: *SFor!) {
        const body = unsafe { s.*.body };
        const single_body: [1]Stmt = [body];
        let body_stmts: []const Stmt = single_body[0..1];
        switch (body.data) { .s_block => |blk| body_stmts = unsafe { blk.*.stmts }, else => {} }
        if (body_stmts.len == 0) return;
        const first = body_stmts[0];
        const rest = body_stmts[1..];
        let branch = SIf{ test: Expr.init(.e_undefined, first.loc), yes: first };
        switch (first.data) { .s_if => |bp| branch = unsafe { bp.* }, else => return }
        // The test would no longer see what the body declares
        if (_.stmtsCareAboutScope(rest)) return;

        let new_test: Expr = branch.test;
        let first_opt: Stmt? = null;
        if (isUnlabeledBreak(branch.yes)) {
            // "for (; a;) if (x) break; else y();" => "for (; a && !x;) y();"
            new_test = simp.operandOf(branch.test, .un_not) ?? simp.exprNot(_.store, branch.test);
            first_opt = branch.no;
        } else if (no_s := branch.no) {
            if (!isUnlabeledBreak(no_s)) return;
            // "for (; a;) if (x) y(); else break;" => "for (; a && x;) y();"
            new_test = branch.test;
            first_opt = branch.yes;
        } else return;

        const merged_test = if (outer := unsafe { s.*.test }) simp.joinWithAnd(_.store, outer, new_test) else new_test;
        unsafe { s.*.test = merged_test; }
        let combined = OwnedBuf<Stmt>.init();
        if (fs := first_opt) combined.push(fs);
        combined.appendSlice(rest);
        unsafe { s.*.body = _.stmtsToSingleStmt(body.loc, combined.slice()); }
    }

    /// Whether a "case" or "catch" that cannot run is dead code, so that a bundle leaves out what it imports.
    fn shouldFindDeadClauses(): bool {
        if (_.options.may_be_commonjs_with_imports) return false;
        return _.options.should_mangle || (_.options.bundle && !_.options.is_library && _.options.is_outside_fn_or_arrow);
    }

    /// Returns false if the statement has to stay.
    fn mangleTry(*_, stmts: *OwnedBuf<Stmt>, s: *STry!, has_return: bool): bool {
        const body = unsafe { s.*.body };
        if (body.len == 0) {
            // "try {} catch { var a }" still declares "a"
            if (c := unsafe { s.*.catch_clause }) {
                if (_.shouldKeepStmtsInDeadCf(c.body)) return false;
            }
            if (fin := unsafe { s.*.finally_clause }) {
                _.appendBlockPreservingScope(stmts, fin.loc, fin.stmts);
            }
            return true;
        }
        // Without the "finally", "return f()" is a tail call, which drops the frame of the function.
        if (!has_return && unsafe { s.*.catch_clause == null }) {
            if (fin := unsafe { s.*.finally_clause }) {
                if (fin.stmts.len == 0) {
                    unsafe { s.*.finally_clause = null; }
                    _.appendBlockPreservingScope(stmts, unsafe { s.*.body_loc }, body);
                    return true;
                }
            }
        }
        return false;
    }

    /// Whether "switch (test)" jumps to "case value:" when it gets that far.
    fn caseMatches(test_e: Expr, case_item: Case): bool? {
        const val = case_item.value ?? return null;
        switch (_.strictEql(test_e.data, val.data)) {
            .equal => return true,
            .not_equal => return false,
            .unknown, .require_main_and_module => return null,
        }
    }

    fn analyzeSwitchCasesForLiveness(s: SSwitch): OwnedBuf<CaseLiveness> {
        let taken: usize? = null;
        let i: usize = 0;
        while (i < s.cases.len) : (i += 1) {
            if (m := _.caseMatches(s.test, s.cases[i])) {
                if (m) { taken = i; break; }
            }
        }
        let liveness = OwnedBuf<CaseLiveness>.init();
        liveness.reserve(s.cases.len);
        let is_fall_through = false;
        let j: usize = 0;
        while (j < s.cases.len) : (j += 1) {
            const c = s.cases[j];
            let can_match = false;
            let blocked_by_taken = false;
            if (t := taken) { if (j > t || c.value == null) blocked_by_taken = true; }
            if (!blocked_by_taken) {
                can_match = _.caseMatches(s.test, c) ?? true;
            }
            const is_live = can_match || is_fall_through;
            is_fall_through = is_live && caseBodyCouldHaveFallThrough(c.body);
            if (can_match) liveness.push(.can_match)
            else if (is_live) liveness.push(.fall_through)
            else if (_.stmtsCareAboutScope(c.body)) liveness.push(.declares)
            else liveness.push(.dead);
        }
        return move liveness;
    }

    /// Leaves out the labels that a switch on a constant never jumps to.
    fn removeDeadCases(*_, s: *SSwitch!) {
        const cases_slice = unsafe { s.*.cases };
        const liveness = _.analyzeSwitchCasesForLiveness(unsafe { s.* });
        let kept = OwnedBuf<Case>.init();
        let i: usize = 0;
        while (i < cases_slice.len) : (i += 1) {
            const c = cases_slice[i];
            const lv = liveness.slice()[i];
            if (lv == .fall_through && !kept.isEmpty()) {
                let merged = OwnedBuf<Stmt>.init();
                const prev = unsafe { kept.ptr[kept.len() - 1] };
                merged.appendSlice(prev.body);
                merged.appendSlice(c.body);
                unsafe { kept.ptr[kept.len() - 1].body = _.store.allocSlice(Stmt, merged.slice()); }
            } else if (lv == .dead && !_.shouldKeepStmtsInDeadCf(c.body)) {
                // dropped
            } else {
                kept.push(Case{ loc: c.loc, value: c.value, body: _.store.allocSlice(Stmt, c.body) });
            }
        }
        const out_slice = _.store.allocSlice(Case, kept.slice());
        unsafe { s.*.cases = @constCast(out_slice); }
    }

    /// Returns false if the statement has to stay.
    fn minifySwitchStmt(*_, stmts: *OwnedBuf<Stmt>, loc: Loc, s: *SSwitch!): bool {
        // Only hoisted declarations are left in dead code
        if (_.is_control_flow_dead) {
            let body = OwnedBuf<Stmt>.init();
            for (c of unsafe { s.*.cases }) body.appendSlice(c.body);
            _.appendBlockPreservingScope(stmts, unsafe { s.*.body_loc }, body.slice());
            return true;
        }
        const test_e = unsafe { s.*.test };
        if (isConstantExpr(test_e)) {
            if (!_.shouldFindDeadClauses()) return false;
            _.removeDeadCases(s);
        }
        // "switch (x) { case 0: default: y() }" => "switch (x) { default: y() }"
        let cases_len = unsafe { s.*.cases.len };
        while (cases_len >= 2) {
            const prev = unsafe { s.*.cases[cases_len - 2] };
            const last = unsafe { s.*.cases[cases_len - 1] };
            let prev_is_const = false;
            if (pv := prev.value) prev_is_const = isConstantExpr(pv);
            if (last.value == null && prev.body.len == 0 && prev_is_const) {
                unsafe {
                    s.*.cases[cases_len - 2] = last;
                    s.*.cases[cases_len - 1] = prev;
                    cases_len -= 1;
                    s.*.cases = s.*.cases[0..cases_len];
                }
            } else break;
        }

        const cases = unsafe { s.*.cases };
        let yes_case = Case{};
        let no_case: Case? = null;
        if (cases.len == 0) {
            _.appendSideEffects(stmts, test_e.loc, test_e);
            return true;
        } else if (cases.len == 1) {
            const only = cases[0];
            let only_const = true;
            if (ov := only.value) only_const = isConstantExpr(ov);
            if (!only_const && _.stmtsCareAboutScope(only.body)) return false;
            yes_case = only;
        } else if (cases.len == 2) {
            const a = cases[0];
            const b = cases[1];
            if (caseBodyCouldHaveFallThrough(a.body) || _.stmtsCareAboutScope(a.body) || _.stmtsCareAboutScope(b.body)) return false;
            if (b.value == null) { yes_case = a; no_case = b; }
            else if (a.value == null) { yes_case = b; no_case = a; }
            else return false;
        } else return false;

        const yes_body = _.tryToInlineCaseBody(yes_case) ?? return false;
        // "switch (x) { default: y() }" => "x, y()"
        if (yes_val := yes_case.value) {
            // "switch (x) { case y: a(); break; default: b() }" => "if (x === y) a(); else b();"
            let no_body: Stmt? = null;
            if (nc := no_case) {
                const nb = _.tryToInlineCaseBody(nc) ?? return false;
                switch (nb.data) { .s_empty => {} else => no_body = nb }
            }
            let if_test: Expr = simp.binary(_.store, .bin_strict_eq, test_e, yes_val);
            if (matched := _.caseMatches(test_e, yes_case)) {
                if_test = Expr.init(.{ .e_boolean = matched }, test_e.loc);
            }
            _.mangleIf(stmts, loc, if_test, yes_body, no_body);
            return true;
        }
        _.appendSideEffects(stmts, test_e.loc, test_e);
        _.appendIfOrLabelBodyPreservingScope(stmts, yes_body);
        return true;
    }

    /// The body as a statement that means the same outside of the switch.
    fn tryToInlineCaseBody(*_, case_item: Case): Stmt? {
        const body = caseBodyWithoutBreak(case_item) ?? return null;
        return _.stmtsToSingleStmt(case_item.loc, body);
    }

    fn stmtsToSingleStmt(*_, loc: Loc, stmts: []const Stmt): Stmt {
        if (stmts.len == 0) return Stmt.init(.s_empty, loc);
        if (stmts.len == 1) return stmts[0];
        const copied = _.store.allocSlice(Stmt, stmts);
        const blk = _.store.allocNode(SBlock, SBlock{ stmts: copied });
        return Stmt.init(.{ .s_block = unsafe { @constCast(blk) } }, loc);
    }

    fn allocSExpr(*_, val: Expr, loc: Loc): Stmt {
        const node = _.store.allocNode(SExpr, SExpr{ value: val });
        return Stmt.init(.{ .s_expr = unsafe { @constCast(node) } }, loc);
    }

    fn allocSIf(*_, s: SIf, loc: Loc): Stmt {
        const node = _.store.allocNode(SIf, s);
        return Stmt.init(.{ .s_if = unsafe { @constCast(node) } }, loc);
    }

    fn stmtsCareAboutScope(stmts: []const Stmt): bool {
        for (s of stmts) { if (_.statementCaresAboutScope(s)) return true; }
        return false;
    }

    fn removeInlinedConstants(stmts: []Stmt) { if (f := _.callbacks.remove_inlined_constants) f(_.callbacks.user_ctx, stmts); }
    fn shouldKeepStmtInDeadCf(stmt: Stmt): bool { if (f := _.callbacks.should_keep_stmt_in_dead_cf) return f(_.callbacks.user_ctx, stmt); return false; }
    fn shouldKeepStmtsInDeadCf(stmts: []const Stmt): bool { if (f := _.callbacks.should_keep_stmts_in_dead_cf) return f(_.callbacks.user_ctx, stmts); return false; }
    fn ignoreUsage(ref_: Ref) { if (f := _.callbacks.ignore_usage) f(_.callbacks.user_ctx, ref_); }
    fn substituteSingleUseInStmt(stmt: Stmt, ref_: Ref, decl: Decl, steps: *usize!): bool { if (f := _.callbacks.substitute_single_use_in_stmt) return f(_.callbacks.user_ctx, stmt, ref_, decl, steps); return false; }
    fn isDynamicImportNsLocal(ref_: Ref): bool { if (f := _.callbacks.is_dynamic_import_ns_local) return f(_.callbacks.user_ctx, ref_); return false; }
    fn getNsTrackedUses(ref_: Ref): u32 { if (f := _.callbacks.get_ns_tracked_uses) return f(_.callbacks.user_ctx, ref_); return 0; }
    fn setNsTrackedUses(ref_: Ref, count: u32) { if (f := _.callbacks.set_ns_tracked_uses) f(_.callbacks.user_ctx, ref_, count); }
    fn hasAutoAccessorClass(expr: Expr): bool { if (f := _.callbacks.has_auto_accessor_class) return f(_.callbacks.user_ctx, expr); return false; }
    fn isAnonymousNamed(expr: Expr): bool { if (f := _.callbacks.is_anonymous_named) return f(_.callbacks.user_ctx, expr); return false; }
    fn canSkipEvaluating(expr: Expr): bool { if (f := _.callbacks.can_skip_evaluating) return f(_.callbacks.user_ctx, expr); return false; }
    fn statementCaresAboutScope(stmt: Stmt): bool { if (f := _.callbacks.statement_cares_about_scope) return f(_.callbacks.user_ctx, stmt); return false; }
    fn toBoolean(data: ExprData): Known? { if (f := _.callbacks.to_boolean) return f(_.callbacks.user_ctx, data); return null; }
    fn strictEql(a: ExprData, b: ExprData): Equality { if (f := _.callbacks.strict_eql) return f(_.callbacks.user_ctx, a, b); return .unknown; }
}

pub fn caseBodyWithoutBreak(case_item: Case): ([]const Stmt)? {
    let stmts = case_item.body;
    while (stmts.len == 1) {
        switch (stmts[0].data) {
            .s_block => |blk| stmts = unsafe { blk.*.stmts },
            else => break,
        }
    }
    if (stmts.len > 0 && isUnlabeledBreak(stmts[stmts.len - 1])) stmts = stmts[0..stmts.len - 1];
    // Anything else could have a "break" in it
    for (s of stmts) {
        switch (s.data) {
            .s_comment, .s_expr, .s_debugger, .s_continue, .s_return, .s_throw, .s_local => {}
            else => return null,
        }
    }
    return stmts;
}

/// This counts the links of an "else if" chain too, or else the links before a long one would nest again.
pub fn isIfNestedTooDeep(stmt: Stmt): bool { return isIfTooDeepRec(stmt, 0); }
fn isIfTooDeepRec(stmt: Stmt, depth: usize): bool {
    switch (stmt.data) {
        .s_if => |s| {
            if (depth == MAX_NESTING) return true;
            if (no_s := unsafe { s.*.no }) { if (isIfTooDeepRec(no_s, depth + 1)) return true; }
            return isIfTooDeepRec(unsafe { s.*.yes }, depth + 1);
        }
        // "if (a) return; else if (b) c();" is now "{ if (a) return; if (b) c(); }"
        .s_block => |blk| {
            const bs = unsafe { blk.*.stmts };
            return bs.len > 0 && isIfTooDeepRec(bs[bs.len - 1], depth);
        }
        else => return false,
    }
}

pub fn isJumpValueTooDeep(stmt: Stmt): bool {
    switch (stmt.data) {
        .s_return => |s| { if (v := unsafe { s.*.value }) return simp.isNestedTooDeep(v); return false; }
        .s_throw => |s| return simp.isNestedTooDeep(unsafe { s.*.value }),
        else => return false,
    }
}

/// In the initializer of a "for", JavaScriptCore rejects an "in" anywhere inside of these. esbuild moves them there anyway.
pub fn hasBareArrowOrPattern(stmt: StmtData): bool {
    let pending = OwnedBuf<Expr>.init();
    switch (stmt) {
        .s_expr => |s| pending.push(unsafe { s.*.value }),
        .s_local => |s| {
            for (d of unsafe { s.*.decls.slice() }) { if (v := d.value) pending.push(v); }
        }
        else => return false,
    }
    while (expr := pending.pop()) {
        switch (expr.data) {
            .e_arrow => return true,
            .e_binary => |b| {
                const bn = unsafe { b.* };
                switch (bn.left.data) { .e_array, .e_object => return true, else => {} }
                pending.push(bn.left);
                pending.push(bn.right);
            }
            .e_if => |e| {
                const n = unsafe { e.* };
                pending.push(n.yes);
                pending.push(n.no);
            }
            // The linker can turn "identity(a)" into "a", and "empty(a, b)" into "a, b"
            .e_call => |c| {
                const cn = unsafe { c.* };
                let has_this = false;
                switch (cn.target.data) { .e_dot, .e_index => has_this = true, else => {} }
                if (!has_this) pending.appendSlice(cn.args);
            }
            else => {}
        }
    }
    return false;
}

/// Putting an operand in front of "a && b && c" copies all of it.
pub fn isLongChain(expr: Expr): bool {
    let cur = expr;
    let count: usize = 0;
    while (count < 32) : (count += 1) {
        if (pair := simp.operandsOf(cur, .bin_logical_and)) { cur = pair.left; } else return false;
    }
    return true;
}

pub fn isJumpStatement(stmt: Stmt): bool {
    switch (stmt.data) { .s_break, .s_continue, .s_return, .s_throw => return true, else => return false }
}

/// Whether `stmt` goes where the end of the list does.
pub fn isImplicitJump(stmt: Stmt, kind: StmtsKind): bool {
    switch (stmt.data) {
        .s_continue => |s| return kind == .loop_body && unsafe { s.*.label == null },
        .s_return => |s| return kind == .fn_body && unsafe { s.*.value == null },
        else => return false,
    }
}

pub fn caseBodyCouldHaveFallThrough(stmts_in: []const Stmt): bool {
    let stmts = stmts_in;
    while (stmts.len > 0) {
        const last = stmts[stmts.len - 1];
        switch (last.data) {
            .s_block => |blk| stmts = unsafe { blk.*.stmts },
            else => return !isJumpStatement(last),
        }
    }
    return true;
}

fn isUnlabeledBreak(stmt: Stmt): bool {
    switch (stmt.data) { .s_break => |s| return unsafe { s.*.label == null }, else => return false }
}
fn isConstantExpr(expr: Expr): bool {
    switch (expr.data) {
        .e_inlined_enum => |e| return unsafe { e.*.value.isPrimitiveLiteral() },
        else => return expr.isPrimitiveLiteral(),
    }
}
fn optLocRefEql(a: LocRef?, b: LocRef?): bool {
    if (la := a) { if (lb := b) return la.ref_.eql(lb.ref_); return false; }
    return b == null;
}
