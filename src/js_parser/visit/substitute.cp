// Source: bun-v1.5.0 src/js_parser/visit/substitute.rs | Eco: decouple
//! Moves the initializer of a variable into the only use of it.

import kv from "../../ast/known_value.cp";
import simp from "../../ast/simplify.cp";

pub const Loc = kv.Loc; pub const Ref = kv.Ref; pub const StackCheck = kv.StackCheck;
pub const OpCode = kv.OpCode; pub const Known = kv.Known;
pub const AstStore = simp.AstStore; pub const OwnedBuf = simp.OwnedBuf;
pub const OptionalChain = simp.OptionalChain; pub const PropertyKind = simp.PropertyKind;
pub const PropertyFlags = simp.PropertyFlags; pub const UnaryFlags = simp.UnaryFlags;

/// Each variable is searched for from the start of the statement. After this many operands in all, the search
/// no longer goes past side effects or into the body of an "if", which in generated code would be quadratic.
pub const MAX_STEPS: usize = 2048;
pub const ARGUMENTS_STR: []const u8 = "arguments";

pub enum UsedAs { value, call_target, template_tag, fn isCallee(): bool { return _ == .call_target; } }
pub enum AssignTarget { none, replace, update }
pub enum Consumer { none, catch_chain }
pub enum ScopeKind { entry, function_args, function_body, class_static_init, other }
pub enum SymbolKind { constant, other, imported, hoisted }
pub enum CallKind { normal, direct_eval, indirect_eval, as_printed }
pub enum SubstituteStatus { continue_walk, success, failure }
pub enum BindingKind { b_identifier, b_other }

pub struct DefineFlags {
    bits: u8 = 0,
    static const CAN_BE_REMOVED_IF_UNUSED: u8 = 1;
    fn contains(mask: u8): bool { return (_.bits & mask) == mask; }
}

pub union(enum) Test {
    operator: void,
    /// Until its value is inlined.
    variable: Ref,
    other: void,
    static fn of(expr: Expr): Test {
        switch (expr.data) {
            .e_identifier => |id| return .{ .variable = id.ref_ },
            else => return if (isOperator(expr)) .operator else .other,
        }
    }
    fn eql(other: Test): bool {
        switch (_) {
            .operator => switch (other) { .operator => return true, else => return false },
            .other => switch (other) { .other => return true, else => return false },
            .variable => |a| switch (other) { .variable => |b| return a.eql(b), else => return false },
        }
    }
}

/// An "if" or "switch" statement as it was before it was minified.
pub struct OriginalBranch { loc: Loc, body: Loc, test: Test }

pub struct Substitution {
    ref_: Ref, replacement: Expr, replacement_can_be_removed: bool, folds: bool,
    resolves: bool, body_start: i32, steps: usize, is_limited: bool,
}
pub struct ResolveInfo { resolves: bool, body_start: i32 }
pub struct EString { bytes: []const u8 = "", fn eqlBytes(other: []const u8): bool { return std.mem.eql(u8, _.bytes, other); } }
pub struct EIdentifier { ref_: Ref = Ref{}, must_keep_due_to_with_stmt: bool = false }
pub struct EUnary { op: OpCode, value: Expr, flags: UnaryFlags = UnaryFlags.EMPTY }
pub struct EBinary { op: OpCode, left: Expr, right: Expr }
pub struct EIf { test: Expr, yes: Expr, no: Expr }
pub struct EDot { target: Expr, name: []const u8 = "", name_loc: Loc = Loc.EMPTY, optional_chain: OptionalChain? = null }
pub struct EIndex { target: Expr, index: Expr, optional_chain: OptionalChain? = null }
pub struct ECall { target: Expr, args: []Expr = [], optional_chain: OptionalChain? = null, kind: CallKind = .normal }
pub struct ENew { target: Expr, args: []Expr = [] }
pub struct ESpread { value: Expr }
pub struct EAwait { value: Expr }
pub struct EYield { value: Expr? = null }
pub struct EImport { expr: Expr, options: Expr, has_phase_without_record: bool = true }
pub struct EArray { items: []Expr = [], was_originally_macro: bool = false }
pub struct Property { kind: PropertyKind = .normal, flags: PropertyFlags = PropertyFlags.EMPTY, key: Expr? = null, value: Expr? = null }
pub struct EObject { properties: []Property = [], was_originally_macro: bool = false }
pub struct TemplateTag { expr: Expr }
pub struct TemplatePart { value: Expr }
pub struct ETemplate { tag: TemplateTag? = null, parts: []TemplatePart = [] }
pub struct EClass { has_extends: bool = false }
pub struct EInlinedEnum { value: Expr }

pub union(enum) ExprData {
    e_null: void, e_undefined: void, e_boolean: bool, e_number: f64,
    e_string: *EString!, e_identifier: EIdentifier,
    e_import_identifier: Ref, e_commonjs_export_identifier: Ref,
    e_import_meta: void, e_require_call_target: void, e_require_resolve_call_target: void,
    e_unary: *EUnary!, e_binary: *EBinary!, e_if: *EIf!,
    e_dot: *EDot!, e_index: *EIndex!, e_call: *ECall!, e_new: *ENew!,
    e_spread: *ESpread!, e_await: *EAwait!, e_yield: *EYield!, e_import: *EImport!,
    e_array: *EArray!, e_object: *EObject!, e_template: *ETemplate!, e_class: *EClass!,
    e_inlined_enum: *EInlinedEnum!, e_other: void,
}

pub struct Expr {
    data: ExprData,
    loc: Loc = Loc.EMPTY,
    static fn init(data: ExprData, loc: Loc): Expr { return Expr{ data: data, loc: loc }; }
    fn isPrimitiveLiteral(): bool {
        switch (_.data) {
            .e_null, .e_undefined, .e_boolean, .e_number, .e_string => return true,
            else => return false,
        }
    }
    fn isString(): bool { switch (_.data) { .e_string => return true, else => return false } }
    fn unwrapInlined(): Expr { switch (_.data) { .e_inlined_enum => |e| return unsafe { e.*.value }, else => return _ } }
    fn hasValueForThisInCall(): bool {
        switch (_.data) { .e_dot, .e_index => return true, else => return false }
    }
    fn canBeMoved(): bool {
        switch (_.data) { .e_null, .e_undefined, .e_boolean, .e_number, .e_string => return true, else => return false }
    }
    fn endsInCall(): bool {
        switch (_.data) {
            .e_call => return true,
            .e_binary => |b| return unsafe { b.*.op == .bin_comma && b.*.right.endsInCall() },
            else => return false,
        }
    }
    fn isOptionalChain(): bool {
        switch (_.data) {
            .e_dot => |d| return unsafe { d.*.optional_chain != null },
            .e_index => |idx| return unsafe { idx.*.optional_chain != null },
            .e_call => |c| return unsafe { c.*.optional_chain != null },
            else => return false,
        }
    }
}

pub struct Decl { binding_kind: BindingKind = .b_identifier, binding_loc: Loc = Loc.EMPTY, value: Expr? = null }
pub struct SExpr { value: Expr }
pub struct SThrow { value: Expr }
pub struct SReturn { value: Expr? = null }
pub struct SIf { test: Expr }
pub struct SSwitch { test: Expr }
pub struct SLocal { decls: []Decl = [] }

pub union(enum) StmtData {
    s_expr: *SExpr!, s_throw: *SThrow!, s_return: *SReturn!,
    s_if: *SIf!, s_switch: *SSwitch!, s_local: *SLocal!, s_other: void,
}
pub struct Stmt { data: StmtData, loc: Loc = Loc.EMPTY }

pub struct SymbolInfo {
    kind: SymbolKind = .other, original_name: []const u8 = "",
    use_count_estimate: u32 = 0, has_been_assigned_to: bool = false, link: Ref? = null,
}
pub struct ScopeMember { name: []const u8 = "", ref_: Ref = Ref{} }
pub struct OpenScope {
    kind: ScopeKind = .other, members: []const ScopeMember = [],
    fn findMember(name: []const u8): Ref? { for (m of _.members) { if (std.mem.eql(u8, m.name, name)) return m.ref_; } return null; }
}
pub struct SubstOptions { bundle: bool = false, should_mangle: bool = true, allow_runtime: bool = true, is_strict_mode: bool = false }

pub const ExprBoolFn = *const fn (*!?, Expr) bool; pub const RefVoidFn = *const fn (*!?, Ref);
pub const NameFromRefFn = *const fn (*!?, Ref) []const u8; pub const UnboundNameFn = *const fn (*!?, Expr) ([]const u8)?;
pub const DefineFlagsFn = *const fn (*!?, []const u8) DefineFlags?; pub const KeepUnnamedFn = *const fn (*!?, Expr, *Expr);
pub const FoldIndexFn = *const fn (*!?, Loc, *EIndex) Expr?; pub const ObjectGetFn = *const fn (*!?, Expr, []const u8) Expr?;
pub const DotDefineFn = *const fn (*!?, Expr, []const u8, UsedAs) Expr?; pub const FindSymFn = *const fn (*!?, Loc, []const u8) Ref;
pub const RewritePropFn = *const fn (*!?, Loc, Expr, []const u8, Loc, UsedAs) Expr?;
pub const TransposeImportFn = *const fn (*!?, Expr, Expr, Loc, Consumer) Expr?;
pub const MacroRefFn = *const fn (*!?, Expr) Ref?; pub const ExpandMacroFn = *const fn (*!?, Ref, Expr, Expr) Expr?;
pub const FeatureFlagFn = *const fn (*!?, *ECall, Loc) Expr?; pub const TransposeReqFn = *const fn (*!?, Expr, Loc) Expr?;
pub const TransposeReqResFn = *const fn (*!?, Expr, Expr) Expr?; pub const VoidFn = *const fn (*!?);
pub const FoldUnaryFn = *const fn (*!?, Loc, *EUnary) Expr?; pub const FoldBinaryFn = *const fn (*!?, Loc, *EBinary) Expr?;
pub const FoldTemplateFn = *const fn (*!?, *ETemplate, Loc) Expr; pub const ToBoolFn = *const fn (*!?, ExprData) Known?;
pub const SimplifyBoolFn = *const fn (*!?, Expr) Expr; pub const SimplifyUnusedFn = *const fn (*!?, Expr) Expr?;
pub const JoinCommaFn = *const fn (*!?, Expr, Expr) Expr; pub const MayAssignFn = *const fn (*!?, []const u8) bool;

pub struct SubstCallbacks {
    user_ctx: *!? = null, expr_can_be_removed_if_unused: ExprBoolFn? = null, can_skip_evaluating: ExprBoolFn? = null,
    is_anonymous_named: ExprBoolFn? = null, ignore_usage: RefVoidFn? = null, record_usage: RefVoidFn? = null,
    load_name_from_ref: NameFromRefFn? = null, unbound_name: UnboundNameFn? = null, define_flags_for_ident: DefineFlagsFn? = null,
    keep_unnamed: KeepUnnamedFn? = null, fold_index_of_literal: FoldIndexFn? = null, object_get: ObjectGetFn? = null,
    find_dot_define_expr: DotDefineFn? = null, find_symbol: FindSymFn? = null, maybe_rewrite_property_access: RewritePropFn? = null,
    maybe_transpose_if_import: TransposeImportFn? = null, macro_ref_of: MacroRefFn? = null, expand_macro_call: ExpandMacroFn? = null,
    maybe_replace_bundler_feature_call: FeatureFlagFn? = null, maybe_transpose_if_require: TransposeReqFn? = null,
    record_usage_of_runtime_require: VoidFn? = null, maybe_transpose_if_require_resolve: TransposeReqResFn? = null,
    fold_visited_unary: FoldUnaryFn? = null, fold_visited_binary: FoldBinaryFn? = null, fold_template: FoldTemplateFn? = null,
    to_boolean: ToBoolFn? = null, simplify_boolean: SimplifyBoolFn? = null, simplify_unused_expr: SimplifyUnusedFn? = null,
    join_with_comma: JoinCommaFn? = null, may_reassign: MayAssignFn? = null,
}

pub struct Substituter {
    options: SubstOptions = SubstOptions{}, source_contents: []const u8 = "", stack_check: StackCheck = StackCheck{},
    macro_call_count: usize = 0, require_ref: Ref = Ref{}, module_ref: Ref = Ref{}, bundler_feature_flag_ref: Ref = Ref{},
    in_branch_condition: bool = false, try_body_count: u32 = 0, current_scope_kind: ScopeKind = .other,
    may_be_feature_test_flag: bool = false, symbols: OwnedBuf<SymbolInfo>, open_scopes: OwnedBuf<OpenScope>,
    original_branches: OwnedBuf<OriginalBranch>, callbacks: SubstCallbacks = SubstCallbacks{},

    static fn init(options: SubstOptions, source_contents: []const u8, callbacks: SubstCallbacks): Substituter {
        return Substituter{
            options: options, source_contents: source_contents, symbols: OwnedBuf<SymbolInfo>.init(),
            open_scopes: OwnedBuf<OpenScope>.init(), original_branches: OwnedBuf<OriginalBranch>.init(), callbacks: callbacks,
        };
    }
    ~init() {}

    fn substituteSingleUseSymbolInStmt(*_, stmt: *Stmt, ref_: Ref, decl: Decl, steps: *usize): bool {
        const replacement = decl.value ?? Expr.init(.e_undefined, decl.binding_loc);
        const original = stmt.*;
        let target_expr: (*Expr!)? = null;
        switch (stmt.data) {
            .s_expr => |s| target_expr = unsafe { &s.*.value },
            .s_throw => |s| target_expr = unsafe { &s.*.value },
            // `const value = call(); return value` is not a tail call. `return call()` is one, and it drops the frame of the function.
            .s_return => |s| {
                const ret_val = unsafe { s.*.value };
                if (val := ret_val) {
                    if (!replacement.endsInCall() || !_.anyInTailPosition(val, ref_)) {
                        target_expr = unsafe { &s.*.value.? };
                    }
                }
            }
            .s_if => |s| target_expr = unsafe { &s.*.test },
            .s_switch => |s| target_expr = unsafe { &s.*.test },
            // Destructuring could evaluate code
            .s_local => |s| {
                const decls = unsafe { s.*.decls };
                if (decls.len > 0 && decls[0].binding_kind == .b_identifier && decls[0].value != null) {
                    target_expr = unsafe { &decls[0].value.? };
                }
            }
            .s_other => {}
        }
        const expr_ptr = target_expr ?? return false;
        let expr_val = unsafe { expr_ptr.* };
        const res_info = _.resolvesInlinedValues(original, expr_val);

        // Only continue trying to insert this replacement into sub-expressions
        // after the first one if the replacement has no side effects.
        let sub = Substitution{
            ref_: ref_,
            replacement: replacement,
            replacement_can_be_removed: _.exprCanBeRemovedIfUnused(replacement),
            // In `bun run` too: "require.main === module" only works in an ES module once it is folded.
            folds: isOperator(expr_val) || ((_.options.bundle || _.options.should_mangle) && steps.* <= MAX_STEPS),
            resolves: res_info.resolves,
            body_start: res_info.body_start,
            steps: steps.*,
            is_limited: decl.value == null,
        };
        let status: SubstituteStatus = .failure;
        switch (original.data) {
            .s_local => status = _.substituteInNamedValue(&expr_val, &sub),
            else => status = _.substituteSingleUseSymbolInExpr(&expr_val, &sub),
        }
        // At the start of a function it would be a directive
        switch (original.data) {
            .s_expr => {
                switch (expr_val.data) {
                    .e_string => |s_ptr| {
                        if (unsafe { s_ptr.*.eqlBytes("use strict") }) expr_val.data = .e_undefined;
                    }
                    else => {}
                }
            }
            else => {}
        }
        unsafe { expr_ptr.* = expr_val; }
        steps.* = sub.steps;
        if (status == .success) {
            if (branch := _.originalBranch(original)) {
                const b = unsafe { branch.* };
                if (b.test.eql(.{ .variable = ref_ })) {
                    unsafe { branch.*.test = Test.of(replacement); }
                }
            }
        }
        return status == .success;
    }

    fn saveOriginalBranch(*_, loc: Loc, written: Expr, visited: Expr, body: Loc) {
        // Only folding a constant takes an operator away. "a ? true : false" => "a" does not.
        let test_kind: Test = .other;
        switch (written.data) {
            .e_unary => test_kind = .operator,
            .e_if => |e| {
                if (_.toBoolean(unsafe { e.*.test.data }) == null) { test_kind = .operator; }
                else { test_kind = Test.of(visited); }
            }
            .e_binary, .e_identifier => test_kind = Test.of(visited),
            else => test_kind = .other,
        }
        const branch = OriginalBranch{ loc: loc, body: body, test: test_kind };
        const n = _.original_branches.len();
        let idx: usize = n;
        if (n > 0 && unsafe { _.original_branches.ptr[n - 1].loc.start } >= loc.start) {
            let lo: usize = 0;
            let hi: usize = n;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                if (unsafe { _.original_branches.ptr[mid].loc.start } < loc.start) { lo = mid + 1; } else { hi = mid; }
            }
            idx = lo;
        }
        _.original_branches.push(branch);
        if (idx < n) {
            let j: usize = n;
            while (j > idx) : (j -= 1) {
                unsafe { _.original_branches.ptr[j] = _.original_branches.ptr[j - 1]; }
            }
            unsafe { _.original_branches.ptr[idx] = branch; }
        }
    }

    fn originalBranch(*_, stmt: Stmt): (*OriginalBranch!)? {
        switch (stmt.data) {
            .s_expr, .s_if, .s_switch => {}
            else => return null,
        }
        let lo: usize = 0;
        let hi: usize = _.original_branches.len();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const mid_start = unsafe { _.original_branches.ptr[mid].loc.start };
            if (mid_start < stmt.loc.start) { lo = mid + 1; }
            else if (mid_start > stmt.loc.start) { hi = mid; }
            else return unsafe { &_.original_branches.ptr[mid] };
        }
        return null;
    }

    /// Where the source has an operator, the inlined "x" of "a = import(x)" is bundled, "x.y" can be a define and "x(y)" a "require".
    /// Builds depend on that, and on a variable hiding its value from the bundler everywhere else.
    fn resolvesInlinedValues(*_, stmt: Stmt, expr: Expr): ResolveInfo {
        if (branch := _.originalBranch(stmt)) {
            const b = unsafe { branch.* };
            return ResolveInfo{ resolves: b.test.eql(.operator), body_start: b.body.start };
        }
        const resolves = isOperator(expr) || (_.options.should_mangle && mergedCallArg(stmt, expr) != null);
        return ResolveInfo{ resolves: resolves, body_start: std.math.maxInt(i32) };
    }

    /// Resolves what was inlined into the start of `expr` while that was not under an operator.
    /// Returns whether anything was: it comes earlier in the source than its parent.
    fn resolveInlinedOperand(*_, expr: *Expr, used_as: UsedAs): bool {
        if (!_.stack_check.isSafeToRecurse()) return false;
        let operand_used_as: UsedAs = .value;
        switch (expr.data) { .e_call => operand_used_as = .call_target, else => {} }
        let operand_ptr: (*Expr!)? = null;
        switch (expr.data) {
            .e_dot => |e| operand_ptr = unsafe { &e.*.target },
            .e_index => |e| operand_ptr = unsafe { &e.*.target },
            .e_call => |e| operand_ptr = unsafe { &e.*.target },
            .e_new => |e| operand_ptr = unsafe { &e.*.target },
            .e_await => |e| operand_ptr = unsafe { &e.*.value },
            .e_spread => |e| operand_ptr = unsafe { &e.*.value },
            .e_unary => |e| {
                const op = unsafe { e.*.op };
                if (unaryAssignTarget(op) == .none && op != .un_other) operand_ptr = unsafe { &e.*.value };
            }
            .e_if => |e| operand_ptr = unsafe { &e.*.test },
            .e_binary => |e| {
                if (binaryAssignTarget(unsafe { e.*.op }) == .none) operand_ptr = unsafe { &e.*.left };
            }
            .e_template => |e| {
                const parts = unsafe { e.*.parts };
                if (parts.len > 0) operand_ptr = unsafe { &parts[0].value };
            }
            .e_array => |e| {
                const items = unsafe { e.*.items };
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    if (!items[i].isPrimitiveLiteral()) { operand_ptr = unsafe { &items[i] }; break; }
                }
            }
            .e_object => |e| {
                const props = unsafe { e.*.properties };
                let i: usize = 0;
                while (i < props.len) : (i += 1) {
                    if (v := props[i].value) {
                        if (!v.isPrimitiveLiteral()) { operand_ptr = unsafe { &props[i].value.? }; break; }
                    }
                }
            }
            else => {}
        }
        const op_ptr = operand_ptr ?? return false;
        let op_val = unsafe { op_ptr.* };
        // An inlined operator was resolved in its own statement
        const is_inlined = op_val.loc.start < expr.loc.start;
        let has_inlined = is_inlined && isOperator(op_val);
        if (!has_inlined) {
            _.stack_check = _.stack_check.next();
            const rec = _.resolveInlinedOperand(&op_val, operand_used_as);
            _.stack_check.depth -= 1;
            unsafe { op_ptr.* = op_val; }
            has_inlined = rec || is_inlined;
        }
        if (has_inlined) {
            if (resolved := _.resolveAfterSubstitution(expr.*, used_as)) expr.* = resolved;
        }
        return has_inlined;
    }

    fn findLocalSymbol(name: []const u8): SymbolInfo? {
        for (scope of _.open_scopes.slice()) {
            if (scope.kind == .entry || scope.kind == .function_args || scope.kind == .class_static_init) break;
            if (ref_ := scope.findMember(name)) {
                const followed = _.followSymbols(ref_);
                const idx: usize = @as(usize, @intCast(followed.inner_index));
                if (idx < _.symbols.len()) return unsafe { _.symbols.ptr[idx] };
            }
        }
        return null;
    }

    fn isUnassignedLocal(expr: Expr): bool {
        let ref_val = Ref{};
        switch (expr.data) { .e_identifier => |id| ref_val = id.ref_, else => return false }
        const name = _.loadNameFromRef(ref_val);
        const local_sym = _.findLocalSymbol(name) ?? return false;
        if (local_sym.has_been_assigned_to) return false;
        // "arguments[0] = a" assigns to a parameter
        const args_sym: SymbolInfo? = if (!_.options.is_strict_mode) _.findLocalSymbol(ARGUMENTS_STR) else null;
        if (_.current_scope_kind == .function_body) {
            if (a := args_sym) return a.use_count_estimate == 0;
            return true;
        }
        return args_sym == null && !_.mayReassign(name);
    }

    /// Only the uses that have been visited count.
    fn startsWithSingleUseLocal(expr: Expr): bool {
        let cur = expr;
        while (next := firstOperand(cur)) { cur = next; }
        let ref_val = Ref{};
        switch (cur.data) { .e_identifier => |id| ref_val = id.ref_, else => return false }
        const idx: usize = @as(usize, @intCast(ref_val.inner_index));
        if (idx >= _.symbols.len()) return false;
        const sym = unsafe { _.symbols.ptr[idx] };
        if (sym.kind != .constant && sym.kind != .other) return false;
        if (sym.use_count_estimate != 1) return false;
        if (!_.open_scopes.isEmpty()) {
            const mod_scope = unsafe { _.open_scopes.ptr[_.open_scopes.len() - 1] };
            if (mod_ref := mod_scope.findMember(sym.original_name)) {
                if (mod_ref.eql(ref_val)) return false;
            }
        }
        return true;
    }

    fn isUseOf(expr: Expr, ref_: Ref): bool {
        switch (expr.data) {
            .e_identifier => |id| {
                if (id.ref_.eql(ref_)) return true;
                const idx: usize = @as(usize, @intCast(id.ref_.inner_index));
                if (idx < _.symbols.len()) {
                    if (lnk := unsafe { _.symbols.ptr[idx].link }) return lnk.eql(ref_);
                }
            }
            else => {}
        }
        return false;
    }

    fn anyInTailPosition(expr: Expr, ref_: Ref): bool {
        if (_.isUseOf(expr, ref_)) return true;
        switch (expr.data) {
            .e_binary => |b| {
                const bn = unsafe { b.* };
                if (bn.op == .bin_comma || bn.op == .bin_logical_and || bn.op == .bin_logical_or || bn.op == .bin_nullish_coalescing) {
                    return _.anyInTailPosition(bn.right, ref_);
                }
            }
            .e_if => |e| {
                const node = unsafe { e.* };
                return _.anyInTailPosition(node.yes, ref_) || _.anyInTailPosition(node.no, ref_);
            }
            else => {}
        }
        return false;
    }

    fn substituteSingleUseSymbolInExpr(*_, expr: *Expr, sub: *Substitution): SubstituteStatus {
        return _.substituteInExprAs(expr, .value, sub);
    }

    fn substituteInExprAs(*_, expr: *Expr, used_as: UsedAs, sub: *Substitution): SubstituteStatus {
        if (expr.loc.start >= sub.body_start) { sub.resolves = false; sub.is_limited = true; }
        sub.steps += 1;
        if (sub.is_limited && sub.steps > MAX_STEPS) return .failure;
        if (expr.isPrimitiveLiteral()) return .continue_walk;

        const status = _.substituteInOperands(expr, sub);
        if (status == .success) {
            if (_.macro_call_count > 0) { if (value := _.memberOfMacroResult(expr.*)) expr.* = value; }
            if (sub.resolves) { if (resolved := _.resolveAfterSubstitution(expr.*, used_as)) expr.* = resolved; }
            if (sub.folds) { if (folded := _.foldAfterSubstitution(expr.*)) expr.* = folded; }
        }
        return status;
    }

    /// Keeps the rest of the result out of the output.
    fn memberOfMacroResult(*_, expr: Expr): Expr? {
        let target = Expr.init(.e_undefined, expr.loc);
        let name: []const u8 = "";
        switch (expr.data) {
            .e_index => |e| {
                const idx_node = unsafe { e.* };
                switch (idx_node.target.data) {
                    .e_array => |arr| {
                        if (unsafe { arr.*.was_originally_macro }) return _.foldIndexOfLiteral(expr.loc, e);
                    }
                    else => {}
                }
                if (expr.isOptionalChain()) return null;
                switch (idx_node.index.data) {
                    .e_string => |s| { target = idx_node.target; name = unsafe { s.*.bytes }; }
                    else => return null,
                }
            }
            .e_dot => |e| {
                if (expr.isOptionalChain()) return null;
                const d = unsafe { e.* };
                target = d.target;
                name = d.name;
            }
            else => return null,
        }
        switch (target.data) {
            .e_object => |obj| { if (!unsafe { obj.*.was_originally_macro }) return null; }
            else => return null,
        }
        return _.objectGet(target, name);
    }

    /// See `keepUnnamed`.
    fn substituteInNamedValue(*_, value: *Expr, sub: *Substitution): SubstituteStatus {
        const before = value.*;
        const status = _.substituteSingleUseSymbolInExpr(value, sub);
        if (status == .success) {
            const is_replaced = _.isUseOf(before, sub.ref_);
            _.keepUnnamed(if (is_replaced) sub.replacement else before, value);
        }
        return status;
    }

    fn resolveAfterSubstitution(*_, expr: Expr, used_as: UsedAs): Expr? {
        const loc = expr.loc;
        let target = Expr.init(.e_undefined, loc);
        let name: []const u8 = "";
        switch (expr.data) {
            .e_call => |c| return _.resolveCallAfterSubstitution(loc, c),
            .e_dot => |d| { const dn = unsafe { d.* }; target = dn.target; name = dn.name; }
            .e_index => |idx| {
                const idx_n = unsafe { idx.* };
                if (!idx_n.index.isString() && !used_as.isCallee() && idx_n.optional_chain == null) {
                    // The function in "{ a: [() => {}][0] }" must not get a name
                    if (folded := _.foldIndexOfLiteral(loc, idx)) {
                        return if (!_.isAnonymousNamed(folded)) folded else null;
                    }
                    return null;
                }
                switch (idx_n.index.data) {
                    .e_string => |s| { target = idx_n.target; name = unsafe { s.*.bytes }; }
                    else => return null,
                }
            }
            .e_import => |imp| {
                const imp_n = unsafe { imp.* };
                let is_str_or_if = false;
                switch (imp_n.expr.data) { .e_string, .e_if => is_str_or_if = true, else => {} }
                if (_.options.bundle && is_str_or_if && imp_n.has_phase_without_record && _.exprCanBeRemovedIfUnused(imp_n.options)) {
                    return _.maybeTransposeIfImport(imp_n.expr, imp_n.options, loc, .catch_chain);
                }
                return null;
            }
            else => return null,
        }
        if (def_expr := _.findDotDefineExpr(expr, name, .value)) return def_expr;

        switch (target.data) {
            .e_require_call_target => {
                if (std.mem.eql(u8, name, "resolve")) return Expr.init(.e_require_resolve_call_target, loc);
            }
            else => {}
        }
        if (expr.isOptionalChain()) return null;
        // "module.require" would turn into a local that is named "require"
        if (std.mem.eql(u8, name, "require") && !_.options.bundle && !_.findSymbol(loc, name).eql(_.require_ref)) return null;
        switch (target.data) {
            .e_import_meta, .e_require_call_target, .e_object => {}
            // The use of "module" stays counted, so that the file stays CommonJS
            .e_identifier => |id| {
                if (id.ref_.eql(_.module_ref) && !std.mem.eql(u8, name, "exports")) {
                    _.recordUsage(id.ref_);
                } else return null;
            }
            else => return null,
        }
        return _.maybeRewritePropertyAccess(loc, target, name, loc, used_as);
    }

    fn resolveCallAfterSubstitution(*_, loc: Loc, call: *ECall!): Expr? {
        const cn = unsafe { call.* };
        // What was inlined comes earlier in the source. Any other macro has been tried already.
        let name_expr = cn.target;
        switch (cn.target.data) { .e_dot => |d| name_expr = unsafe { d.*.target }, else => {} }
        if (name_expr.loc.start < loc.start) {
            if (mref := _.macroRefOf(cn.target)) {
                return _.expandMacroCall(mref, Expr.init(.{ .e_call = call }, loc), cn.target);
            }
        }
        if (_.bundler_feature_flag_ref.inner_index != 0) {
            // Wherever it is, since the import is gone at run time
            const was_in_cond = _.in_branch_condition;
            _.in_branch_condition = true;
            const flag = _.maybeReplaceBundlerFeatureCall(call, loc);
            _.in_branch_condition = was_in_cond;
            if (flag != null) return flag;
        }
        switch (cn.target.data) {
            .e_require_call_target => {
                if (cn.args.len == 1 && isPathExpr(cn.args[0])) return _.maybeTransposeIfRequire(cn.args[0], loc);
                if (_.options.allow_runtime) _.recordUsageOfRuntimeRequire();
                return null;
            }
            .e_require_resolve_call_target => {
                if (cn.args.len == 1 && isPathExpr(cn.args[0])) {
                    // As in a "try", a path that cannot be resolved is left to run time
                    _.try_body_count += 1;
                    const resolved = _.maybeTransposeIfRequireResolve(cn.args[0], cn.target);
                    _.try_body_count -= 1;
                    return resolved;
                }
                return null;
            }
            else => return null,
        }
    }

    fn foldAfterSubstitution(*_, expr: Expr): Expr? {
        const loc = expr.loc;
        switch (expr.data) {
            .e_template => |e| {
                const parts = unsafe { e.*.parts };
                for (part of parts) {
                    if (part.value.unwrapInlined().isPrimitiveLiteral()) return _.foldTemplate(e, loc);
                }
                return null;
            }
            // Anything but a constant could be the target of a call
            .e_dot => |d| {
                const dn = unsafe { d.* };
                if (dn.optional_chain == null) {
                    let is_str_or_obj = false;
                    switch (dn.target.data) { .e_string, .e_object => is_str_or_obj = true, else => {} }
                    if (is_str_or_obj) {
                        if (rewritten := _.maybeRewritePropertyAccess(loc, dn.target, dn.name, dn.name_loc, .value)) {
                            return if (rewritten.isPrimitiveLiteral()) rewritten else null;
                        }
                    }
                }
                return null;
            }
            .e_unary => |u| return _.foldVisitedUnary(loc, u),
            .e_binary => |b| return _.foldVisitedBinary(loc, b),
            .e_if => |e| {
                const simplified_test = _.simplifyBoolean(unsafe { e.*.test });
                unsafe { e.*.test = simplified_test; }
                const known = _.toBoolean(simplified_test.data) ?? return null;
                const taken = if (known.value) unsafe { e.*.yes } else unsafe { e.*.no };
                // "class extends a {}" tests whether "a" is a constructor
                if (effects := _.simplifyUnusedExpr(simplified_test)) {
                    let skip_class = false;
                    switch (effects.data) { .e_class => |c| skip_class = !unsafe { c.*.has_extends }, else => {} }
                    if (!skip_class || !_.canSkipEvaluating(effects)) return _.joinWithComma(effects, taken);
                }
                return taken;
            }
            else => return null,
        }
    }

    fn substituteInOperands(*_, expr: *Expr, sub: *Substitution): SubstituteStatus {
        if (!_.stack_check.isSafeToRecurse()) return .failure;
        _.stack_check = _.stack_check.next();
        defer { _.stack_check.depth -= 1; }

        switch (expr.data) {
            .e_identifier => {
                if (_.isUseOf(expr.*, sub.ref_)) {
                    _.ignoreUsage(sub.ref_);
                    expr.* = sub.replacement;
                    if (sub.resolves && !isOperator(expr.*)) * = _.resolveInlinedOperand(expr, .value);
                    return .success;
                }
                // In a "try" it is not removable because it may throw, but it changes nothing
                if (sub.replacement_can_be_removed && _.may_be_feature_test_flag) {
                    if (uname := _.unboundName(expr.*)) {
                        if (dflags := _.defineFlagsForIdent(uname)) {
                            if (dflags.contains(DefineFlags.CAN_BE_REMOVED_IF_UNUSED)) return .continue_walk;
                        }
                    }
                }
            }
            .e_new => |e| {
                let target = unsafe { e.*.target };
                const st = _.substituteSingleUseSymbolInExpr(&target, sub);
                unsafe { e.*.target = target; }
                if (st != .continue_walk) return st;
                if (sub.replacement_can_be_removed) {
                    let args = unsafe { e.*.args };
                    let i: usize = 0;
                    while (i < args.len) : (i += 1) {
                        let arg = args[i];
                        const ast = _.substituteSingleUseSymbolInExpr(&arg, sub);
                        args[i] = arg;
                        if (ast != .continue_walk) return ast;
                    }
                }
            }
            .e_spread => |e| { let v = unsafe { e.*.value }; const st = _.substituteSingleUseSymbolInExpr(&v, sub); unsafe { e.*.value = v; } if (st != .continue_walk) return st; }
            .e_await => |e| { let v = unsafe { e.*.value }; const st = _.substituteSingleUseSymbolInExpr(&v, sub); unsafe { e.*.value = v; } if (st != .continue_walk) return st; }
            .e_yield => |e| { if (val := unsafe { e.*.value }) { let v = val; const st = _.substituteSingleUseSymbolInExpr(&v, sub); unsafe { e.*.value = v; } if (st != .continue_walk) return st; } }
            .e_import => |e| {
                // This statement can yet be inlined under an operator
                let repl_match = false;
                switch (sub.replacement.unwrapInlined().data) { .e_string, .e_number, .e_if => repl_match = true, else => {} }
                if (!sub.resolves && repl_match && _.options.bundle && unsafe { e.*.has_phase_without_record }) return .failure;
                let imp_expr = unsafe { e.*.expr };
                const st = _.substituteSingleUseSymbolInExpr(&imp_expr, sub);
                unsafe { e.*.expr = imp_expr; }
                if (st != .continue_walk) return st;
                // The "import()" expression has async side effects only.
                if (sub.replacement_can_be_removed && _.exprCanBeRemovedIfUnused(imp_expr) && _.exprCanBeRemovedIfUnused(unsafe { e.*.options })) {
                    return .continue_walk;
                }
            }
            .e_unary => |e| {
                const op = unsafe { e.*.op };
                if (unaryAssignTarget(op) == .none && op != .un_other) {
                    let v = unsafe { e.*.value };
                    const st = _.substituteSingleUseSymbolInExpr(&v, sub);
                    unsafe { e.*.value = v; }
                    if (st == .success) {
                        // "let x = unbound; typeof x" must still throw
                        unsafe { e.*.flags.bits &= ~UnaryFlags.WAS_ORIGINALLY_TYPEOF_IDENTIFIER; }
                    }
                    if (st != .continue_walk) return st;
                }
            }
            .e_dot => |e| { let t = unsafe { e.*.target }; const st = _.substituteSingleUseSymbolInExpr(&t, sub); unsafe { e.*.target = t; } if (st != .continue_walk) return st; }
            .e_binary => |e| {
                const op = unsafe { e.*.op };
                const assign_target = binaryAssignTarget(op);
                let left = unsafe { e.*.left };
                if (assign_target == .none) {
                    const lst = _.substituteSingleUseSymbolInExpr(&left, sub);
                    unsafe { e.*.left = left; }
                    if (lst != .continue_walk) return lst;
                } else if (!_.exprCanBeRemovedIfUnused(left)) {
                    // Do not reorder past a side effect in an assignment target
                    return .failure;
                } else if (assign_target == .update && !sub.replacement_can_be_removed) {
                    // Read-modify-write assignment with side-effecting replacement
                    return .failure;
                }
                const is_short_circuit = op == .bin_logical_and || op == .bin_logical_or || op == .bin_nullish_coalescing;
                if (sub.replacement_can_be_removed || !is_short_circuit) {
                    let right = unsafe { e.*.right };
                    let left_is_ident = false;
                    switch (left.data) { .e_identifier => left_is_ident = true, else => {} }
                    const rst = if (left_is_ident && opNamesAnonymousFn(op)) _.substituteInNamedValue(&right, sub)
                        else _.substituteSingleUseSymbolInExpr(&right, sub);
                    unsafe { e.*.right = right; }
                    if (rst != .continue_walk) return rst;
                }
            }
            .e_if => |e| {
                let test_e = unsafe { e.*.test };
                const tst = _.substituteSingleUseSymbolInExpr(&test_e, sub);
                unsafe { e.*.test = test_e; }
                if (tst != .continue_walk) return tst;
                if (sub.replacement_can_be_removed) {
                    // Side effects in one branch should not prevent substitution into the other branch.
                    let yes_e = unsafe { e.*.yes };
                    const yst = _.substituteSingleUseSymbolInExpr(&yes_e, sub);
                    unsafe { e.*.yes = yes_e; }
                    if (yst != .success) {
                        let no_e = unsafe { e.*.no };
                        const nst = _.substituteSingleUseSymbolInExpr(&no_e, sub);
                        unsafe { e.*.no = no_e; }
                        if (nst != .continue_walk) return nst;
                    }
                    if (yst != .continue_walk) return yst;
                }
            }
            .e_index => |e| {
                let t = unsafe { e.*.target };
                const tst = _.substituteSingleUseSymbolInExpr(&t, sub);
                unsafe { e.*.target = t; }
                if (tst != .continue_walk) return tst;
                if (sub.replacement_can_be_removed || unsafe { e.*.optional_chain == null }) {
                    let idx_e = unsafe { e.*.index };
                    const ist = _.substituteSingleUseSymbolInExpr(&idx_e, sub);
                    unsafe { e.*.index = idx_e; }
                    if (ist != .continue_walk) return ist;
                }
            }
            .e_call => |e| {
                const target_val = unsafe { e.*.target };
                // Don't substitute something into a call target that could change "this"
                if (sub.replacement.hasValueForThisInCall() && _.isUseOf(target_val, sub.ref_)) return .failure;
                // A variable hides its path from the bundler
                switch (target_val.data) { .e_require_call_target => { return .failure; } else => {} }
                // Libraries look for "f(" in `fn.toString()`, which "(0, ns.f)(" lacks.
                if (_.options.bundle && !_.options.should_mangle && _.isUseOf(target_val, sub.ref_)) {
                    switch (sub.replacement.data) {
                        .e_import_identifier, .e_commonjs_export_identifier => { unsafe { e.kind = .as_printed; } }
                        else => {}
                    }
                }
                let t = target_val;
                const tst = _.substituteInExprAs(&t, .call_target, sub);
                unsafe { e.*.target = t; }
                if (tst != .continue_walk) return tst;
                if (sub.replacement_can_be_removed || unsafe { e.*.optional_chain == null }) {
                    let args = unsafe { e.*.args };
                    let i: usize = 0;
                    while (i < args.len) : (i += 1) {
                        let arg = args[i];
                        const ast = _.substituteSingleUseSymbolInExpr(&arg, sub);
                        args[i] = arg;
                        if (ast != .continue_walk) return ast;
                    }
                }
            }
            .e_array => |e| {
                let items = unsafe { e.*.items };
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    let item = items[i]; const ist = _.substituteSingleUseSymbolInExpr(&item, sub);
                    items[i] = item; if (ist != .continue_walk) return ist;
                }
            }
            .e_object => |e| {
                let props = unsafe { e.*.properties };
                let i: usize = 0;
                while (i < props.len) : (i += 1) {
                    if (props[i].flags.contains(PropertyFlags.IS_COMPUTED)) {
                        if (k := props[i].key) {
                            let kv_e = k; const kst = _.substituteSingleUseSymbolInExpr(&kv_e, sub);
                            props[i].key = kv_e; if (kst != .continue_walk) return kst;
                        }
                        return .failure;
                    }
                    if (v := props[i].value) {
                        let vv = v; const vst = _.substituteInNamedValue(&vv, sub);
                        props[i].value = vv; if (vst != .continue_walk) return vst;
                    }
                    // "..." runs getters
                    if (props[i].kind == .spread && !sub.replacement.canBeMoved() && (_.options.should_mangle || !_.isUnassignedLocal(sub.replacement))) return .failure;
                }
            }
            .e_template => |e| {
                let parts = unsafe { e.*.parts };
                sub.steps += parts.len;
                if (tag := unsafe { e.*.tag }) {
                    let te = tag.expr; const tst = _.substituteInExprAs(&te, .template_tag, sub);
                    unsafe { e.*.tag = TemplateTag{ expr: te }; } if (tst != .continue_walk) return tst;
                }
                let i: usize = 0;
                while (i < parts.len) : (i += 1) {
                    let pv = parts[i].value; const pst = _.substituteSingleUseSymbolInExpr(&pv, sub);
                    parts[i].value = pv; if (pst != .continue_walk) return pst;
                }
            }
            else => {}
        }

        // A path stays hidden behind "a == null", unless that was "a === null || a === undefined"
        if (sub.resolves) {
            switch (expr.data) {
                .e_binary => |b| {
                    const bn = unsafe { b.* };
                    if (bn.op == .bin_loose_eq || bn.op == .bin_loose_ne) {
                        let left_ident = false;
                        switch (bn.left.data) { .e_identifier => left_ident = true, else => {} }
                        if (left_ident && bn.left.loc.start >= 0 && bn.right.loc.start >= 0) {
                            const li: usize = @as(usize, @intCast(bn.left.loc.start));
                            const ri: usize = @as(usize, @intCast(bn.right.loc.start));
                            const lo = if (li < ri) li else ri;
                            const hi = if (li < ri) ri else li;
                            if (hi <= _.source_contents.len) {
                                sub.resolves = endsWithStrictEqOp(_.source_contents[lo..hi]);
                            } else {
                                sub.resolves = false;
                            }
                        }
                    }
                }
                else => {}
            }
        }

        if (_.options.should_mangle && sub.replacement.isPrimitiveLiteral()) {
            if ((sub.resolves || !sub.is_limited) && !_.exprCanBeRemovedIfUnused(expr.*)) {
                sub.resolves = false;
                sub.is_limited = true;
            }
            return .continue_walk;
        }
        // If both the replacement and this expression have no observable side effects, reorder past it
        if (sub.replacement_can_be_removed && _.exprCanBeRemovedIfUnused(expr.*)) return .continue_walk;
        return .failure;
    }

    fn followSymbols(ref_in: Ref): Ref {
        let cur = ref_in;
        let guard: usize = 0;
        while (guard < 64) : (guard += 1) {
            const idx: usize = @as(usize, @intCast(cur.inner_index));
            if (idx >= _.symbols.len()) return cur;
            if (next := unsafe { _.symbols.ptr[idx].link }) { if (next.eql(cur)) return cur; cur = next; } else return cur;
        }
        return cur;
    }

    fn exprCanBeRemovedIfUnused(expr: Expr): bool { if (f := _.callbacks.expr_can_be_removed_if_unused) return f(_.callbacks.user_ctx, expr); return expr.isPrimitiveLiteral(); }
    fn canSkipEvaluating(expr: Expr): bool { if (f := _.callbacks.can_skip_evaluating) return f(_.callbacks.user_ctx, expr); return false; }
    fn isAnonymousNamed(expr: Expr): bool { if (f := _.callbacks.is_anonymous_named) return f(_.callbacks.user_ctx, expr); return false; }
    fn ignoreUsage(ref_: Ref) { if (f := _.callbacks.ignore_usage) f(_.callbacks.user_ctx, ref_); }
    fn recordUsage(ref_: Ref) { if (f := _.callbacks.record_usage) f(_.callbacks.user_ctx, ref_); }
    fn loadNameFromRef(ref_: Ref): []const u8 { if (f := _.callbacks.load_name_from_ref) return f(_.callbacks.user_ctx, ref_); return ""; }
    fn unboundName(expr: Expr): ([]const u8)? { if (f := _.callbacks.unbound_name) return f(_.callbacks.user_ctx, expr); return null; }
    fn defineFlagsForIdent(name: []const u8): DefineFlags? { if (f := _.callbacks.define_flags_for_ident) return f(_.callbacks.user_ctx, name); return null; }
    fn keepUnnamed(orig: Expr, out: *Expr) { if (f := _.callbacks.keep_unnamed) f(_.callbacks.user_ctx, orig, out); }
    fn foldIndexOfLiteral(loc: Loc, idx: *EIndex!): Expr? { if (f := _.callbacks.fold_index_of_literal) return f(_.callbacks.user_ctx, loc, unsafe { &idx.* }); return null; }
    fn objectGet(target: Expr, name: []const u8): Expr? { if (f := _.callbacks.object_get) return f(_.callbacks.user_ctx, target, name); return null; }
    fn findDotDefineExpr(expr: Expr, name: []const u8, used_as: UsedAs): Expr? { if (f := _.callbacks.find_dot_define_expr) return f(_.callbacks.user_ctx, expr, name, used_as); return null; }
    fn findSymbol(loc: Loc, name: []const u8): Ref { if (f := _.callbacks.find_symbol) return f(_.callbacks.user_ctx, loc, name); return Ref{}; }
    fn maybeRewritePropertyAccess(loc: Loc, target: Expr, name: []const u8, name_loc: Loc, used_as: UsedAs): Expr? { if (f := _.callbacks.maybe_rewrite_property_access) return f(_.callbacks.user_ctx, loc, target, name, name_loc, used_as); return null; }
    fn maybeTransposeIfImport(expr: Expr, opts: Expr, loc: Loc, consumer: Consumer): Expr? { if (f := _.callbacks.maybe_transpose_if_import) return f(_.callbacks.user_ctx, expr, opts, loc, consumer); return null; }
    fn macroRefOf(target: Expr): Ref? { if (f := _.callbacks.macro_ref_of) return f(_.callbacks.user_ctx, target); return null; }
    fn expandMacroCall(ref_: Ref, call_expr: Expr, target: Expr): Expr? { if (f := _.callbacks.expand_macro_call) return f(_.callbacks.user_ctx, ref_, call_expr, target); return null; }
    fn maybeReplaceBundlerFeatureCall(call: *ECall!, loc: Loc): Expr? { if (f := _.callbacks.maybe_replace_bundler_feature_call) return f(_.callbacks.user_ctx, unsafe { &call.* }, loc); return null; }
    fn maybeTransposeIfRequire(path: Expr, loc: Loc): Expr? { if (f := _.callbacks.maybe_transpose_if_require) return f(_.callbacks.user_ctx, path, loc); return null; }
    fn recordUsageOfRuntimeRequire() { if (f := _.callbacks.record_usage_of_runtime_require) f(_.callbacks.user_ctx); }
    fn maybeTransposeIfRequireResolve(path: Expr, target: Expr): Expr? { if (f := _.callbacks.maybe_transpose_if_require_resolve) return f(_.callbacks.user_ctx, path, target); return null; }
    fn foldVisitedUnary(loc: Loc, u: *EUnary!): Expr? { if (f := _.callbacks.fold_visited_unary) return f(_.callbacks.user_ctx, loc, unsafe { &u.* }); return null; }
    fn foldVisitedBinary(loc: Loc, b: *EBinary!): Expr? { if (f := _.callbacks.fold_visited_binary) return f(_.callbacks.user_ctx, loc, unsafe { &b.* }); return null; }
    fn foldTemplate(t: *ETemplate!, loc: Loc): Expr { if (f := _.callbacks.fold_template) return f(_.callbacks.user_ctx, unsafe { &t.* }, loc); return Expr.init(.{ .e_template = t }, loc); }
    fn toBoolean(data: ExprData): Known? { if (f := _.callbacks.to_boolean) return f(_.callbacks.user_ctx, data); return null; }
    fn simplifyBoolean(expr: Expr): Expr { if (f := _.callbacks.simplify_boolean) return f(_.callbacks.user_ctx, expr); return expr; }
    fn simplifyUnusedExpr(expr: Expr): Expr? { if (f := _.callbacks.simplify_unused_expr) return f(_.callbacks.user_ctx, expr); return null; }
    fn joinWithComma(left: Expr, right: Expr): Expr { if (f := _.callbacks.join_with_comma) return f(_.callbacks.user_ctx, left, right); return right; }
    fn mayReassign(name: []const u8): bool { if (f := _.callbacks.may_reassign) return f(_.callbacks.user_ctx, name); return false; }
}

pub fn isOperator(expr: Expr): bool { switch (expr.data) { .e_binary, .e_unary, .e_if => return true, else => return false } }
/// The argument of "b(a ? c : d)", if that was written as "a ? b(c) : b(d)".
pub fn mergedCallArg(stmt: Stmt, expr: Expr): Expr? {
    switch (expr.data) {
        .e_call => |c| {
            const cn = unsafe { c.* };
            if (cn.args.len > 0 && cn.args[0].loc.start >= stmt.loc.start && cn.args[0].loc.start < cn.target.loc.start) return cn.args[0];
        }
        else => {}
    }
    return null;
}
pub fn firstOperand(expr: Expr): Expr? {
    switch (expr.data) {
        .e_if => |e| return unsafe { e.*.test }, .e_binary => |e| return unsafe { e.*.left },
        .e_unary => |e| return unsafe { e.*.value }, .e_dot => |e| return unsafe { e.*.target },
        .e_index => |e| return unsafe { e.*.target }, else => return null,
    }
}
fn isPathExpr(expr: Expr): bool { switch (expr.data) { .e_string, .e_if => return true, else => return false } }
fn unaryAssignTarget(op: OpCode): AssignTarget { * = op; return .none; }
fn binaryAssignTarget(op: OpCode): AssignTarget {
    if (op == .bin_assign) return .replace;
    if (op == .bin_logical_and_assign || op == .bin_logical_or_assign || op == .bin_nullish_coalescing_assign) return .update;
    return .none;
}
fn opNamesAnonymousFn(op: OpCode): bool { return op == .bin_assign || op == .bin_logical_and_assign || op == .bin_logical_or_assign || op == .bin_nullish_coalescing_assign; }
fn endsWithStrictEqOp(slice: []const u8): bool {
    let end: usize = slice.len;
    while (end > 0 && (slice[end - 1] == ' ' || slice[end - 1] == '\t' || slice[end - 1] == '\n' || slice[end - 1] == '\r')) end -= 1;
    return end >= 3 && (slice[end - 3] == '=' || slice[end - 3] == '!') && slice[end - 2] == '=' && slice[end - 1] == '=';
}
