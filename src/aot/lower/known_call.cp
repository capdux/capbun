// Source: bun-v1.5.0 src/aot/lower/known_call.rs | Eco: decouple

import call_mod from "./call.cp";
import captures_mod from "./captures.cp";
import expression_mod from "./expression.cp";
import function_mod from "./function.cp";
import member_mod from "./member.cp";
import module_mod from "./module.cp";
import object_mod from "./object.cp";
import scope_mod from "./scope.cp";

import builtins_id from "../builtins/id.cp";
import builtins_resolve from "../builtins/resolve.cp";
import ir_declared from "../ir/declared.cp";
import ir_generated from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import ir_ssa from "../ir/ssa.cp";
import ir_types from "../ir/types.cp";
import kh_private from "../known_helpers/private_state.cp";
import kh_resolve from "../known_helpers/resolve.cp";
import kh_table from "../known_helpers/table.cp";
import load_sources from "../load/sources.cp";
import modules_mod from "../modules/mod.cp";

pub const Arguments = call_mod.Arguments;
pub const Callee = call_mod.Callee;
pub const Capture = captures_mod.Capture;
pub const Stepped = expression_mod.Stepped;
pub const Tail = expression_mod.Tail;
pub const UpdateStep = expression_mod.UpdateStep;
pub const UpdateValue = expression_mod.UpdateValue;
pub const EntryArguments = function_mod.EntryArguments;
pub const PropertyName = member_mod.PropertyName;
pub const BindingForm = scope_mod.BindingForm;
pub const BindingRef = scope_mod.BindingRef;
pub const Storage = scope_mod.Storage;

pub const BuiltinId = builtins_id.BuiltinId;
pub const Resolved = builtins_resolve.Resolved;
pub const ECMAMode = ir_generated.ECMAMode;
pub const IllTypedCause = ir_generated.IllTypedCause;
pub const OperandKind = ir_generated.OperandKind;
pub const BlockId = ir_ids.BlockId;
pub const DeclaredType = ir_declared.DeclaredType;
pub const Edge = ir_ssa.Edge;
pub const FunctionId = ir_ids.FunctionId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const LocalVariable = ir_ids.LocalVariable;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const TypeTable = ir_types.TypeTable;
pub const ValueId = ir_ids.ValueId;

pub const HeldFunction = kh_resolve.HeldFunction;
pub const Helper = kh_table.Helper;
pub const KnownCallee = kh_resolve.KnownCallee;
pub const PrivateFieldAccess = kh_resolve.PrivateFieldAccess;
pub const PrivateMemberKind = kh_resolve.PrivateMemberKind;
pub const PrivateStateKind = kh_private.PrivateStateKind;
pub const PrivateStateRole = kh_private.PrivateStateRole;
pub const PrivateStateSite = kh_private.PrivateStateSite;
pub const PrivateTarget = kh_resolve.PrivateTarget;
pub const PublicFieldAnswer = kh_resolve.PublicFieldAnswer;
pub const ResolveInput = kh_resolve.ResolveInput;
pub const ResolvedReference = kh_resolve.ResolvedReference;
pub const Shape = kh_table.Shape;

pub const Atom = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const PropId = u32;
pub const ScopeId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;

/// Coordinates for accessing a lowered private field or brand state collection.
pub struct PrivateStateAccess {
    state: SymbolId,
    collection: ValueId,
    object: ValueId,
}

/// Pre-lowered operands and slow-path block for a guarded helper call.
pub struct LoweredCall {
    call: ExprId,
    callee: Callee,
    /// The declaration that is called by its name, whose closure nothing reads.
    declaration: FnId?,
    arguments: std.array_list.Managed(ValueId),
    slow_path: BlockId,

    ~init() {
        _.arguments.deinit();
    }
}

/// Where the slow path of a call meets the fast one again.
pub struct JoinOfSlowPath {
    result: LocalVariable,
    done: BlockId,
}

/// Pair of a pure builtin expression and its expected `BuiltinId`.
pub struct BuiltinPathExpr {
    path: ExprId,
    builtin: BuiltinId,
}

/// Parameter symbol and atom pair returned by `find_parameter`.
pub struct ParameterBinding {
    symbol: SymbolId,
    name: Atom,
}

/// Result of `find_has_own_property`.
struct HasOwnPropertyFound {
    has_own_property: BuiltinPathExpr,
    call_name: Atom,
}

/// Result of `find_create_binding_builtins`.
pub struct CreateBindingBuiltins {
    builtins: std.array_list.Managed(BuiltinPathExpr),
    define: ExprId,

    ~init() {
        _.builtins.deinit();
    }
}

/// Precomputed plan for lowering a TypeScript/Babel `__exportStar` helper call.
struct ExportStarPlan {
    create_binding: ResolvedReference,
    getter: FnId,
    reuses_descriptors: bool,
    key_is_first_capture: bool,
    has_own_property: BuiltinPathExpr,
    call_name: Atom,
    create_binding_builtins: std.array_list.Managed(BuiltinPathExpr),

    ~init() {
        _.create_binding_builtins.deinit();
    }
}

/// Analyzed object literal descriptor passed to `_createClass`.
struct WrittenDescriptor {
    properties_start: u32,
    properties_len: u32,
    key: PropId,
    names_value: bool,
    names_getter: bool,
    names_setter: bool,
    names_enumerable: bool,
}

/// Controls whether `_createClass` lowering may emit runtime guards.
enum ClassHelper: u8 {
    MayBeGuarded,
    MustBeCertain,
}

/// `Object.defineProperty(Constructor, "prototype", { writable: false })`
struct LockOfPrototype {
    callee: ExprId,
    name: ExprId,
    descriptor: ExprId,
}

/// Precomputed plan for lowering a Babel `_createClass` helper call.
struct CreateClassPlan {
    defines_both_sides: bool,
    define_properties: ResolvedReference,
    define_property: ExprId,
    lock_prototype: LockOfPrototype?,
    converts_keys: bool,
    builtins_are_locked: bool,
    prototype_name: PropertyKeyId,
    enumerable_name: PropertyKeyId,
    configurable_name: PropertyKeyId,
    writable_name: PropertyKeyId,
    value_name: PropertyKeyId,
    key_name: PropertyKeyId,
}

/// Pair of `(name, descriptor)` produced when locking a class prototype.
struct PrototypeLockValues {
    name: ValueId,
    descriptor: ValueId,
}

/// Optional fallback path for a guarded helper call.
struct SlowPathCallee {
    callee: Callee,
    slow_path: BlockId,
}

/// Descriptor list side for `_createClass` (prototype side or static side).
struct DescriptorList {
    items: std.array_list.Managed(ExprId),

    static fn init(allocator: std.mem.Allocator): DescriptorList {
        return DescriptorList{
            items: std.array_list.Managed(ExprId).init(allocator),
        };
    }

    ~init() {
        _.items.deinit();
    }
}

/// `_createClass(..)`, `_callSuper(..)` where the helper is a declaration inside a function
/// that nothing reads as a value.
pub fn try_lower_certain_helper(lowering: auto, call_expr: ExprId): ValueId? {
    const inputs = lowering.file.inputs;
    if (!inputs.known_helpers.has_bindings() || inputs.options.counts_executions) return null;
    const site_id = switch (lowering.file.hir.exprAt(call_expr).kind) {
        .Call id => id,
        else => return null,
    };
    const site = lowering.file.hir.callAt(site_id);
    if (!is_plain_call(lowering.file, site)) return null;
    const input = resolve_input(lowering.file);
    const callee_opt = kh_resolve.resolve_callee(
        lowering.allocator,
        &input,
        lowering.file.file,
        site.callee,
    ) catch null;
    if (callee_opt == null) return null;
    let callee = callee_opt.?;
    const is_in_this_file = callee.file == lowering.file.file;
    const helper_opt = callee.helper(inputs.known_helpers);
    if (helper_opt == null) return null;
    const helper = helper_opt.?;
    if (helper == .CreateClass && is_in_this_file) return lower_create_class(lowering, call_expr, site, &callee, .MustBeCertain);
    if (!is_in_this_file || callee.needs_guard()) return null;
    return switch (helper) {
        .CallSuper => lowering.lower_call_super(call_expr, site, &callee),
        .PossibleConstructorReturn => {
            return lower_possible_constructor_return(lowering, call_expr, site, &callee);
        },
        .AssertThisInitialized => {
            return lower_assert_this_initialized(lowering, call_expr, site, &callee);
        },
        .ClassCallCheck => {
            lowering.note_check_of_class(call_expr);
            return null;
        },
        else => null,
    };
}

/// Emits a direct declaration call when known, or a generic call to `site.callee`.
pub fn emit_call_of_helper(
    lowering: auto,
    call_expr: ExprId,
    site: auto,
    arguments: []const ValueId,
): ValueId {
    if (declaration := lowering.file.scopes.function_called_by_name(call_expr)) {
        const args = Arguments.from_slice(lowering.allocator, arguments);
        return lowering.emit_call_of_declaration(call_expr, declaration, move args);
    }
    const function = expression_mod.lower_expression(lowering, site.callee);
    return call_mod.emit_call(lowering, function, null, arguments);
}

fn find_private_state_site(lowering: auto, call_expr: ExprId): PrivateStateSite? {
    const files = lowering.file.queries.files();
    const modules = lowering.file.inputs.modules;
    const helpers = lowering.file.inputs.known_helpers;
    const states_opt = helpers.private_states(files, modules, lowering.file.file);
    if (states_opt == null) return null;
    return states_opt.?.site(call_expr);
}

fn lower_private_state_site(
    lowering: auto,
    call_expr: ExprId,
    site: auto,
    state: PrivateStateSite,
): ValueId? {
    if (lowering.file.counts_executions()) return null;
    return switch (state.role) {
        .Definition => lower_private_state_definition(lowering, call_expr, site, state),
        .Test => lower_private_state_test(lowering, call_expr, site, state),
        .HelperArgument => lower_private_field_access(lowering, call_expr, site, state),
        .Update => null,
    };
}

/// Lowers `__privateWrapper(object, state)._++` into a fast-path guarded update.
pub fn try_lower_update_of_private_state(
    lowering: auto,
    stepped: ExprId,
    step: UpdateStep,
    yielded: UpdateValue,
): ValueId? {
    const hir = lowering.file.hir;
    const mk_opt = hir.member_key(expression_mod.skip_type_syntax(lowering.file, stepped));
    if (mk_opt == null) return null;
    const mk = mk_opt.?;
    const call_expr = mk[0];
    const name_atom = switch (mk[1]) {
        .Name atom => atom,
        else => return null,
    };
    const site_id = switch (hir.exprAt(call_expr).kind) {
        .Call id => id,
        else => return null,
    };
    const state_opt = find_private_state_site(lowering, call_expr);
    if (state_opt == null) return null;
    const state = state_opt.?;
    if (state.role != .Update || lowering.file.counts_executions()) return null;
    const input = resolve_input(lowering.file);
    const helper_call_opt = kh_resolve.resolve_private_field_call(
        lowering.allocator,
        &input,
        lowering.file.file,
        call_expr,
    ) catch null;
    if (helper_call_opt == null) return null;
    let helper_call = helper_call_opt.?;
    const callee = &helper_call.callee;
    if (!is_lowered(lowering.file, callee.file)) return null;
    let lowered = lower_call_operands(lowering, call_expr, hir.callAt(site_id));
    guard_callee(lowering, &lowered, callee, callee.functions.items[0]);
    const access = PrivateStateAccess{
        state: state.state,
        collection: lowered.arguments.items[helper_call.state],
        object: lowered.arguments.items[helper_call.receiver],
    };
    const has_entry = lowering.emit_state_test(access);
    emit_guard(lowering, has_entry, lowered.slow_path);
    const result = lowering.builder.create_variable(null);
    const done = lowering.create_block();
    const read = lowering.emit_state_get(access);
    const stepped_fast = emit_step(lowering, read, step, yielded);
    lowering.emit_state_set(access, stepped_fast.updated);
    const fast_answer = yielded.pick(stepped_fast.old, stepped_fast.updated);
    lowering.builder.write_variable(result, fast_answer);
    lowering.jump(done);
    lowering.file.known_helpers_lowered.calls += 1;

    lowering.continue_in(lowered.slow_path);
    const wrapper = emit_slow_call(
        lowering,
        lowered.call,
        lowered.callee,
        lowered.declaration,
        move lowered.arguments,
        Tail{ No: {} },
    );
    const prop_name = PropertyName{ Constant: lowering.file.name_key(name_atom) };
    const slow_read = lowering.emit_get(wrapper, prop_name);
    const stepped_slow = emit_step(lowering, slow_read, step, yielded);
    lowering.emit_set(wrapper, prop_name, stepped_slow.updated);
    const slow_answer = yielded.pick(stepped_slow.old, stepped_slow.updated);
    lowering.builder.write_variable(result, slow_answer);
    lowering.jump(done);

    lowering.continue_in(done);
    return lowering.builder.read_variable(result);
}

/// Emits numeric coercion and increment/decrement for `++` / `--`.
pub fn emit_step(
    lowering: auto,
    read: ValueId,
    step: UpdateStep,
    yielded: UpdateValue,
): Stepped {
    const old = switch (yielded) {
        .Old => lowering.builder.to_numeric(read),
        .New => read,
    };
    const updated = switch (step) {
        .Increment => lowering.builder.increment(old),
        .Decrement => lowering.builder.decrement(old),
    };
    return Stepped{ old: old, updated: updated };
}

fn emit_slow_call(
    lowering: auto,
    call_expr: ExprId,
    callee: Callee,
    declaration: FnId?,
    move arguments: std.array_list.Managed(ValueId),
    tail: Tail,
): ValueId {
    if (decl := declaration) {
        return lowering.emit_call_of_declaration(call_expr, decl, Arguments{ Values: move arguments });
    } else {
        return lowering.emit_call_expression(call_expr, callee, Arguments{ Values: move arguments }, tail);
    }
}

/// Lowers a private state helper call when the helper is a declaration inside a function.
pub fn try_lower_private_state_call(lowering: auto, call_expr: ExprId): ValueId? {
    const state_opt = find_private_state_site(lowering, call_expr);
    if (state_opt == null) return null;
    const site_id = switch (lowering.file.hir.exprAt(call_expr).kind) {
        .Call id => id,
        else => return null,
    };
    return lower_private_state_site(lowering, call_expr, lowering.file.hir.callAt(site_id), state_opt.?);
}

/// Main dispatch for lowering calls to recognized bundler/transpiler helper functions.
pub fn try_lower_known_call(lowering: auto, call_expr: ExprId): ValueId? {
    const helpers = lowering.file.inputs.known_helpers;
    if (!helpers.has_bindings()) return null;
    const hir = lowering.file.hir;
    const site_id = switch (hir.exprAt(call_expr).kind) {
        .Call id => id,
        else => return null,
    };
    const site = hir.callAt(site_id);
    const modules = lowering.file.inputs.modules;
    if (state := find_private_state_site(lowering, call_expr)) return lower_private_state_site(lowering, call_expr, site, state);
    if (required := modules.commonjs().find_require_of_star(lowering.file.file, call_expr)) {
        expression_mod.lower_expression_for_effect(lowering, required);
        return lowering.builder.@"undefined"();
    }
    if (!is_plain_call(lowering.file, site)) return null;
    if (lowered := lowering.lower_call_of_created_super(call_expr, site)) return lowered;
    const input = resolve_input(lowering.file);
    const callee_opt = kh_resolve.resolve_callee(
        lowering.allocator,
        &input,
        lowering.file.file,
        site.callee,
    ) catch null;
    if (callee_opt == null) return null;
    let callee = callee_opt.?;
    if (!is_lowered(lowering.file, callee.file) || may_be_never_made(lowering, &callee)) return null;
    const helper_opt = callee.helper(helpers);
    if (helper_opt == null) return null;
    const helper = helper_opt.?;
    // A coverage report counts the functions and the lines of a helper.
    // The exports of a star are linked by the build.
    const inputs = lowering.file.inputs;
    if (inputs.options.counts_executions
        && inputs.sources.is_in_coverage_report(callee.file)
        && helper != .ExportStar)
    {
        return null;
    }
    return switch (helper) {
        .ExportStar => lower_export_star(lowering, call_expr, site, &callee),
        .CreateClass => lower_create_class(lowering, call_expr, site, &callee, .MayBeGuarded),
        .Typeof => blk: {
            const operand_opt = find_operand_of_typeof_helper(lowering.file, call_expr);
            if (operand_opt == null) break :blk null;
            const value = expression_mod.lower_expression(lowering, operand_opt.?);
            lowering.set_position(hir.exprAt(call_expr).pos);
            break :blk lowering.builder.type_of(value);
        },
        .Assign => lower_call_of_replaced_assign(lowering, call_expr, site, &callee),
        .ImportDefault => lower_import_default(lowering, call_expr, site, &callee),
        .PublicField => lower_public_field(lowering, call_expr, site),
        .PossibleConstructorReturn => {
            return lower_possible_constructor_return(lowering, call_expr, site, &callee);
        },
        .AssertThisInitialized => {
            return lower_assert_this_initialized(lowering, call_expr, site, &callee);
        },
        .CallSuper => lowering.lower_call_super(call_expr, site, &callee),
        .ClassCallCheck => {
            lowering.note_check_of_class(call_expr);
            return null;
        },
        .ClassPrivateFieldGet => lower_static_member_access(lowering, call_expr, site),
        .ClassPrivateFieldIn => lower_static_member_access(lowering, call_expr, site),
        else => null,
    };
}

fn lower_call_of_replaced_assign(
    lowering: auto,
    call_expr: ExprId,
    site: auto,
    callee: *const KnownCallee,
): ValueId? {
    if (callee.functions.items.len != 1) return null;
    const held = callee.functions.items[0];
    const helpers = lowering.file.inputs.known_helpers;
    const known_opt = helpers.function(callee.file, held.definition);
    if (known_opt == null) return null;
    const known_fn = known_opt.?;
    const is_assign = callee.file == lowering.file.file
        && !callee.needs_guard()
        && known_fn.relies_on_facts
        && known_fn.is_named_only_to_be_called;
    if (!is_assign) return null;
    return lowering.lower_assignment_to_new_object(call_expr, site, Tail{ No: {} });
}

/// Emits an inline fast path at the entry of a `__exportStar` helper function body.
pub fn emit_export_star_fast_path(lowering: auto, export_star: FnId) {
    const plan_opt = plan_export_star(lowering.file, export_star);
    if (plan_opt == null) return;
    let plan = plan_opt.?;
    if (plan.create_binding.needs_guard && !is_readable(lowering, plan.create_binding.symbol)) return;
    const source_opt = find_parameter(lowering.file, export_star, 0);
    const target_opt = find_parameter(lowering.file, export_star, 1);
    if (source_opt == null || target_opt == null) return;
    const source_param = source_opt.?;
    const target_param = target_opt.?;
    const slow_path = lowering.create_block();
    const source = lowering.get_binding_symbol(source_param.symbol, source_param.name);
    const target = lowering.get_binding_symbol(target_param.symbol, target_param.name);
    emit_export_star(lowering, &plan, target, source, slow_path);
    lowering.emit_empty_return();
    lowering.continue_in(slow_path);
}

/// Lowers the callee and all non-spread arguments of a known helper call.
pub fn lower_call_operands(lowering: auto, call_expr: ExprId, site: auto): LoweredCall {
    let lowered = lower_called_function(lowering, call_expr, site);
    let args = lowering.lower_arguments(site.args);
    switch (args) {
        .Values vals => {
            lowered.arguments.deinit();
            lowered.arguments = move vals;
        },
        .List => unreachable,
    }
    lowering.set_position(lowering.file.hir.exprAt(call_expr).pos);
    return lowered;
}

/// Lowers only the callee; the caller populates `lowered.arguments`.
pub fn lower_called_function(lowering: auto, call_expr: ExprId, site: auto): LoweredCall {
    const declaration = lowering.file.scopes.function_called_by_name(call_expr);
    const callee = if (declaration != null)
        Callee.without_key(lowering.builder.@"undefined"(), null, null)
    else
        lowering.lower_callee(site.callee, null, null);
    return LoweredCall{
        call: call_expr,
        callee: callee,
        declaration: declaration,
        arguments: std.array_list.Managed(ValueId).init(lowering.allocator),
        slow_path: lowering.create_block(),
    };
}

/// Joins the fast-path result with the lowered fallback call on `lowered.slow_path`.
pub fn finish_with_slow_path(
    lowering: auto,
    move lowered: LoweredCall,
    fast_result: ValueId,
): ValueId {
    const joined = begin_slow_path(lowering, &lowered, fast_result);
    return finish_slow_path(lowering, move lowered, joined, Tail{ No: {} });
}

/// Commits the fast-path result and switches the builder to `lowered.slow_path`.
pub fn begin_slow_path(
    lowering: auto,
    lowered: *const LoweredCall,
    fast_result: ValueId,
): JoinOfSlowPath {
    lowering.file.known_helpers_lowered.calls += 1;
    const result = lowering.builder.create_variable(null);
    const done = lowering.create_block();
    lowering.builder.write_variable(result, fast_result);
    lowering.jump(done);

    lowering.continue_in(lowered.slow_path);
    return JoinOfSlowPath{ result: result, done: done };
}

/// Emits the slow-path call, jumps to `joined.done`, and reads the merged result.
pub fn finish_slow_path(
    lowering: auto,
    move lowered: LoweredCall,
    joined: JoinOfSlowPath,
    tail: Tail,
): ValueId {
    const returned = emit_slow_call(
        lowering,
        lowered.call,
        lowered.callee,
        lowered.declaration,
        move lowered.arguments,
        tail,
    );
    lowering.builder.write_variable(joined.result, returned);
    lowering.jump(joined.done);

    lowering.continue_in(joined.done);
    return lowering.builder.read_variable(joined.result);
}

/// Branches to a fresh `passed` block on `condition`, or bails to `slow_path`.
pub fn emit_guard(lowering: auto, condition: ValueId, slow_path: BlockId) {
    const passed = lowering.create_block();
    lowering.builder.branch(condition, Edge.to(passed), Edge.to(slow_path));
    lowering.continue_in(passed);
}

/// Guards that `value` is a closure of `(home, function)`.
pub fn guard_closure(
    lowering: auto,
    value: ValueId,
    home: FileId,
    function: FnId,
    slow_path: BlockId,
) {
    // No value is a closure of a function that is never made, and nothing defines it to be named.
    const is_closure = if (is_left_out(lowering.file, home, function))
        lowering.builder.boolean(false)
    else blk: {
        const fn_id = reference_function(lowering.file, home, function);
        break :blk lowering.builder.is_closure_of(fn_id, value);
    };
    emit_guard(lowering, is_closure, slow_path);
}

/// Guards that `value` is strictly equal to the intrinsic `builtin`.
pub fn guard_builtin(lowering: auto, value: ValueId, builtin: BuiltinId, slow_path: BlockId) {
    const builtin_val = lowering.emit_builtin_itself(builtin);
    const is_unchanged = lowering.builder.strict_eq(value, builtin_val);
    emit_guard(lowering, is_unchanged, slow_path);
}

/// Lowers `path_expr.path` and guards that it still holds `path_expr.builtin`.
pub fn guard_builtin_path(
    lowering: auto,
    path_expr: BuiltinPathExpr,
    slow_path: BlockId,
): ValueId {
    const value = expression_mod.lower_expression(lowering, path_expr.path);
    guard_builtin(lowering, value, path_expr.builtin, slow_path);
    return value;
}

/// What holds from the start may be left out where every call of it is lowered in place.
fn may_be_never_made(lowering: auto, callee: *const KnownCallee): bool {
    const is_certain = !callee.needs_guard() && callee.holds_from_the_start;
    if (is_certain) return false;
    for (held of callee.functions.items) {
        if (is_left_out(lowering.file, callee.file, held.closure)) return true;
    }
    return false;
}

fn guard_callee(
    lowering: auto,
    lowered: *const LoweredCall,
    callee: *const KnownCallee,
    held: HeldFunction,
) {
    if (callee.needs_guard() && lowered.declaration == null) {
        guard_closure(lowering, lowered.callee.function, callee.file, held.closure, lowered.slow_path);
    }
}

fn is_enclosing_scope(lowering: auto, scope_id: ScopeId): bool {
    const bound = lowering.file.bound;
    const innermost = lowering.innermost_scope();
    let current = innermost;
    while (!bound.is_scope_none(current)
        && bound.code_unit(current) == bound.code_unit(innermost))
    {
        if (current == scope_id) return true;
        current = bound.scope_parent(current);
    }
    return false;
}

fn is_readable(lowering: auto, symbol: SymbolId): bool {
    const file = lowering.file;
    const binding = BindingRef{ Symbol: symbol };
    if (file.scopes.form(symbol) != .Stored
        || file.bound.initial_state(symbol) == .Uninitialized)
    {
        return false;
    }
    if (lowering.find_captured_value(Capture{ Value: binding }) != null) {
        return true;
    }
    const placement_opt = file.scopes.placement(binding);
    if (placement_opt == null) return false;
    return switch (placement_opt.?.storage) {
        .Variable => true,
        .Instance => lowering.reaches_stored(file.instance_slot()),
        .Field field => blk: {
            const captured = lowering.find_captured_value(Capture{ Environment: field.scope });
            break :blk captured != null || is_enclosing_scope(lowering, field.scope);
        },
        .Local => blk: {
            const decl_opt = file.bound.symbol_scope_opt(symbol);
            const declaring = decl_opt ?? module_mod.file_scope(file);
            break :blk lowering.scopes.find_local(binding) != null
                && is_enclosing_scope(lowering, declaring);
        },
    };
}

fn emit_export_star(
    lowering: auto,
    plan: *const ExportStarPlan,
    target: ValueId,
    source: ValueId,
    slow_path: BlockId,
) {
    const position = lowering.position();
    const file_id = lowering.file.file;
    if (plan.create_binding.needs_guard) {
        const held = lowering.get_stored(BindingRef{ Symbol: plan.create_binding.symbol });
        guard_closure(lowering, held, file_id, plan.create_binding.function.closure, slow_path);
    }
    const has_own_property = guard_builtin_path(lowering, plan.has_own_property, slow_path);
    const key = lowering.file.name_key(plan.call_name);
    const call_val = lowering.emit_get(has_own_property, PropertyName{ Constant: key });
    guard_builtin(lowering, call_val, .FunctionPrototypeCall, slow_path);
    for (expected of plan.create_binding_builtins.items) {
        * = guard_builtin_path(lowering, expected, slow_path);
    }
    lowering.set_position(position);
    const getter = reference_function(lowering.file, file_id, plan.getter);
    const is_done = lowering.builder.try_re_export_fields(
        target,
        source,
        getter,
        plan.reuses_descriptors,
        plan.key_is_first_capture,
    );
    emit_guard(lowering, is_done, slow_path);
}

fn lower_export_star(
    lowering: auto,
    call_expr: ExprId,
    site: auto,
    callee: *const KnownCallee,
): ValueId? {
    if (callee.file != lowering.file.file || site.args.len != 2) return null;
    let matched_held: HeldFunction? = null;
    let matched_plan: ExportStarPlan? = null;
    for (held of callee.functions.items) {
        if (plan := plan_export_star(lowering.file, held.definition)) {
            matched_held = held;
            matched_plan = move plan;
            break;
        }
    }
    if (matched_plan == null) return null;
    const held = matched_held.?;
    let plan = move matched_plan.?;
    if (plan.create_binding.needs_guard && !is_readable(lowering, plan.create_binding.symbol)) return null;
    let lowered = lower_call_operands(lowering, call_expr, site);
    guard_callee(lowering, &lowered, callee, held);
    const source = lowered.arguments.items[0];
    const target = lowered.arguments.items[1];
    emit_export_star(lowering, &plan, target, source, lowered.slow_path);
    const undefined_val = lowering.builder.@"undefined"();
    return finish_with_slow_path(lowering, move lowered, undefined_val);
}

fn lower_create_class(
    lowering: auto,
    call_expr: ExprId,
    site: auto,
    callee: *const KnownCallee,
    class_helper: ClassHelper,
): ValueId? {
    if (site.args.len < 1 || site.args.len > 3) return null;
    const home = callee.file;
    const is_in_this_file = home == lowering.file.file;
    const hir = lowering.file.hir;
    const constructor = expression_mod.skip_type_syntax(lowering.file, hir.id_at(site.args, 0));
    const ctor_kind = hir.exprAt(constructor).kind;
    const is_made_here = ctor_kind == .Fn;
    if (!is_made_here && ctor_kind != .Ident) return null;
    let side0 = DescriptorList.init(lowering.allocator);
    let side1 = DescriptorList.init(lowering.allocator);
    if (site.args.len > 1) {
        const d0 = find_written_descriptors(lowering.file, hir.id_at(site.args, 1));
        if (d0 == null) return null;
        side0.~init();
        side0 = move d0.?;
    }
    if (site.args.len > 2) {
        const d1 = find_written_descriptors(lowering.file, hir.id_at(site.args, 2));
        if (d1 == null) return null;
        side1.~init();
        side1 = move d1.?;
    }
    let matched_held: HeldFunction? = null;
    let matched_plan: CreateClassPlan? = null;
    for (held of callee.functions.items) {
        if (plan := plan_create_class(lowering.file, home, held.definition)) {
            matched_held = held;
            matched_plan = plan;
            break;
        }
    }
    if (matched_plan == null) return null;
    const held = matched_held.?;
    const plan = matched_plan.?;
    if (!plan.defines_both_sides && site.args.len > 2) return null;
    if (!is_in_this_file && (plan.define_properties.needs_guard || !plan.builtins_are_locked)) return null;
    if (plan.define_properties.needs_guard && !is_readable(lowering, plan.define_properties.symbol)) return null;
    if (plan.converts_keys) {
        for (literal of side0.items.items) {
            if (is_keyed_by_function(lowering.file, literal)) return null;
        }
        for (literal of side1.items.items) {
            if (is_keyed_by_function(lowering.file, literal)) return null;
        }
    }
    const is_certain = !callee.needs_guard()
        && callee.holds_from_the_start
        && !plan.define_properties.needs_guard
        && plan.builtins_are_locked;
    if (!is_certain && class_helper == .MustBeCertain) return null;
    let other_way: SlowPathCallee? = null;
    let made: ValueId? = null;
    let define: ValueId = undefined;
    if (is_certain && is_in_this_file) {
        define = expression_mod.lower_expression(lowering, plan.define_property);
    } else if (is_certain) {
        define = lowering.emit_builtin_itself(.ObjectDefineProperty);
    } else {
        const lowered_callee = lowering.lower_callee(site.callee, null, null);
        if (is_made_here) made = expression_mod.lower_expression(lowering, constructor);
        lowering.set_position(hir.exprAt(call_expr).pos);
        const slow_path = lowering.create_block();
        if (is_in_this_file) {
            if (callee.needs_guard()) {
                guard_closure(lowering, lowered_callee.function, home, held.closure, slow_path);
            }
            if (plan.define_properties.needs_guard) {
                const stored = lowering.get_stored(BindingRef{ Symbol: plan.define_properties.symbol });
                guard_closure(
                    lowering,
                    stored,
                    home,
                    plan.define_properties.function.closure,
                    slow_path,
                );
            }
            other_way = SlowPathCallee{ callee: lowered_callee, slow_path: slow_path };
            define = guard_builtin_path(
                lowering,
                BuiltinPathExpr{ path: plan.define_property, builtin: .ObjectDefineProperty },
                slow_path,
            );
            if (lock := plan.lock_prototype) {
                * = guard_builtin_path(
                    lowering,
                    BuiltinPathExpr{ path: lock.callee, builtin: .ObjectDefineProperty },
                    slow_path,
                );
            }
        } else {
            const other_callee = Callee{
                function: lowering.builder.add_edge_result(slow_path),
                receiver: lowered_callee.receiver,
                key: null,
                name: lowered_callee.name,
            };
            const helper_fn = reference_function(lowering.file, home, held.closure);
            const is_helper = lowering.builder.is_closure_of(helper_fn, lowered_callee.function);
            const passed = lowering.create_block();
            const proofs: [1]u32 = [0];
            const differs = Edge.with_proofs(slow_path, &proofs);
            lowering.builder.branch(is_helper, Edge.to(passed), differs);
            lowering.continue_in(passed);
            other_way = SlowPathCallee{ callee: other_callee, slow_path: slow_path };
            define = lowering.emit_builtin_itself(.ObjectDefineProperty);
        }
    }

    const object = if (made != null) made.? else expression_mod.lower_expression(lowering, constructor);
    const is_empty_list_of_prototype = site.args.len > 1
        && hir.exprAt(expression_mod.skip_type_syntax(lowering.file, hir.id_at(site.args, 1))).kind == .Array;
    if (side0.items.items.len != 0 || is_empty_list_of_prototype) {
        const target = lowering.emit_get(object, PropertyName{ Constant: plan.prototype_name });
        for (literal of side0.items.items) {
            emit_written_descriptor(lowering, &plan, define, target, literal);
        }
    }
    if (side1.items.items.len != 0) {
        for (literal of side1.items.items) {
            emit_written_descriptor(lowering, &plan, define, object, literal);
        }
    }
    if (lock := plan.lock_prototype) {
        const lock_vals = if (is_in_this_file)
            PrototypeLockValues{
                name: expression_mod.lower_expression(lowering, lock.name),
                descriptor: expression_mod.lower_expression(lowering, lock.descriptor),
            }
        else
            emit_lock_of_prototype(lowering, &plan);
        const holder = lowering.emit_builtin_itself(.Object);
        const lock_args: [3]ValueId = [ object, lock_vals.name, lock_vals.descriptor ];
        * = call_mod.emit_call(lowering, define, holder, &lock_args);
    }
    lowering.file.known_helpers_lowered.calls += 1;

    if (other_way == null) return object;
    const fallback = other_way.?;
    const result = lowering.builder.create_variable(null);
    const done = lowering.create_block();
    lowering.builder.write_variable(result, object);
    lowering.jump(done);
    lowering.continue_in(fallback.slow_path);

    let written = std.array_list.Managed(ExprId).init(lowering.allocator);
    defer written.deinit();
    const skip_count: u32 = if (made != null) 1 else 0;
    let arg_i: u32 = skip_count;
    while (arg_i < site.args.len) : (arg_i += 1) {
        written.append(hir.id_at(site.args, @as(usize, arg_i))) catch unreachable;
    }
    let lowered_args = lowering.lower_argument_slice(written.items);
    let arguments = switch (lowered_args) {
        .Values vals => move vals,
        .List => unreachable,
    };
    if (m := made) {
        arguments.insert(0, m) catch unreachable;
    }
    const returned = lowering.emit_call_expression(
        call_expr,
        fallback.callee,
        Arguments{ Values: move arguments },
        Tail{ No: {} },
    );
    lowering.builder.write_variable(result, returned);
    lowering.jump(done);
    lowering.continue_in(done);
    return lowering.builder.read_variable(result);
}

fn emit_lock_of_prototype(lowering: auto, plan: *const CreateClassPlan): PrototypeLockValues {
    const text = lowering.file.intern_bytes("prototype");
    const name = lowering.builder.string(text);
    const layout = lowering.file.untyped_field_layout_one(plan.writable_name);
    let descriptor = lowering.begin_object(layout);
    const no = lowering.builder.boolean(false);
    const writable = PropertyName{ Constant: plan.writable_name };
    lowering.add_property(&descriptor, writable, no, null);
    return PrototypeLockValues{
        name: name,
        descriptor: object_mod.finish_object(lowering, move descriptor),
    };
}

fn emit_written_descriptor(
    lowering: auto,
    plan: *const CreateClassPlan,
    define: ValueId,
    target: ValueId,
    literal: ExprId,
) {
    if (written := find_what_descriptor_writes(lowering.file, literal)) {
        let member_keys = std.array_list.Managed(PropertyKeyId).init(lowering.allocator);
        defer member_keys.deinit();
        if (written.names_value) {
            member_keys.append(lowering.file.text_key(lowering.file.intern_bytes("value"))) catch unreachable;
        }
        if (written.names_getter) {
            member_keys.append(lowering.file.text_key(lowering.file.intern_bytes("get"))) catch unreachable;
        }
        if (written.names_setter) {
            member_keys.append(lowering.file.text_key(lowering.file.intern_bytes("set"))) catch unreachable;
        }
        member_keys.append(plan.enumerable_name) catch unreachable;
        member_keys.append(plan.configurable_name) catch unreachable;
        if (written.names_value) member_keys.append(plan.writable_name) catch unreachable;
        const layout = lowering.file.untyped_field_layout(member_keys.items);
        let descriptor = lowering.begin_object(layout);
        let prop_i: u32 = 0;
        while (prop_i < written.properties_len) : (prop_i += 1) {
            const prop_id = written.properties_start + prop_i;
            if (prop_id != written.key) lowering.lower_property_of_written_literal(&descriptor, prop_id);
        }
        if (!written.names_enumerable) {
            const no = lowering.builder.boolean(false);
            lowering.add_property(
                &descriptor,
                PropertyName{ Constant: plan.enumerable_name },
                no,
                null,
            );
        }
        const yes_cfg = lowering.builder.boolean(true);
        lowering.add_property(
            &descriptor,
            PropertyName{ Constant: plan.configurable_name },
            yes_cfg,
            null,
        );
        if (written.names_value) {
            const yes_wr = lowering.builder.boolean(true);
            lowering.add_property(
                &descriptor,
                PropertyName{ Constant: plan.writable_name },
                yes_wr,
                null,
            );
        }
        const finished = object_mod.finish_object(lowering, move descriptor);
        const key_val = expression_mod.lower_expression(lowering, lowering.file.hir.propAt(written.key).value);
        const obj_builtin = lowering.emit_builtin_itself(.Object);
        const define_args: [3]ValueId = [ target, key_val, finished ];
        * = call_mod.emit_call(lowering, define, obj_builtin, &define_args);
        return;
    }

    const descriptor = expression_mod.lower_expression(lowering, literal);
    const enumerable_name = PropertyName{ Constant: plan.enumerable_name };
    const enumerable = lowering.emit_get(descriptor, enumerable_name);
    const is_set = lowering.builder.to_boolean(enumerable);
    const value_var = lowering.builder.create_variable(null);
    const set_blk = lowering.create_block();
    const unset_blk = lowering.create_block();
    const joined = lowering.create_block();
    lowering.builder.branch(is_set, Edge.to(set_blk), Edge.to(unset_blk));
    lowering.continue_in(set_blk);
    lowering.builder.write_variable(value_var, enumerable);
    lowering.jump(joined);
    lowering.continue_in(unset_blk);
    const no = lowering.builder.boolean(false);
    lowering.builder.write_variable(value_var, no);
    lowering.jump(joined);
    lowering.continue_in(joined);
    const resolved_enum = lowering.builder.read_variable(value_var);
    lowering.emit_set(descriptor, enumerable_name, resolved_enum);

    const configurable_name = PropertyName{ Constant: plan.configurable_name };
    const yes_cfg = lowering.builder.boolean(true);
    lowering.emit_set(descriptor, configurable_name, yes_cfg);

    const value_name = PropertyName{ Constant: plan.value_name };
    const has_val_raw = lowering.emit_has(descriptor, value_name);
    const has_value = lowering.builder.to_boolean(has_val_raw);
    const writes_blk = lowering.create_block();
    const behind_blk = lowering.create_block();
    lowering.builder.branch(has_value, Edge.to(writes_blk), Edge.to(behind_blk));
    lowering.continue_in(writes_blk);
    const writable_name = PropertyName{ Constant: plan.writable_name };
    const yes_wr = lowering.builder.boolean(true);
    lowering.emit_set(descriptor, writable_name, yes_wr);
    lowering.jump(behind_blk);
    lowering.continue_in(behind_blk);

    const key_name = PropertyName{ Constant: plan.key_name };
    const key_val = lowering.emit_get(descriptor, key_name);
    const obj_builtin = lowering.emit_builtin_itself(.Object);
    const define_args: [3]ValueId = [ target, key_val, descriptor ];
    * = call_mod.emit_call(lowering, define, obj_builtin, &define_args);
}

fn lower_public_field(lowering: auto, call_expr: ExprId, site: auto): ValueId? {
    const hir = lowering.file.hir;
    const input = resolve_input(lowering.file);
    const callee_opt = kh_resolve.resolve_public_field(
        lowering.allocator,
        &input,
        lowering.file.file,
        site.callee,
    ) catch null;
    if (callee_opt == null) return null;
    const callee = callee_opt.?;
    const has_value = site.args.len == 3;
    if (!has_value && site.args.len != 2) return null;
    const written = hir.skip_type_assertions(hir.id_at(site.args, 1));
    const name = switch (hir.exprAt(written).kind) {
        .String atom => atom,
        else => return null,
    };
    const source = switch (lowering.key) {
        .Source src => src,
        else => return null,
    };
    const handed = hir.skip_type_assertions(hir.id_at(site.args, 0));
    const handed_kind = hir.exprAt(handed).kind;
    const is_this = handed_kind == .This;
    if (name == lowering.file.known_atoms().__proto__) return null;
    let may_be_primitive = false;
    switch (hir.fnAt(source.function).kind) {
        .Constructor => {
            if (!is_this) return null;
            may_be_primitive = false;
        },
        .Decl => {
            if (!(is_this || handed_kind == .Ident || handed_kind == .Call)) return null;
            if (lowering.file.queries.constructor_function_shape(source) == null) return null;
            may_be_primitive = true;
        },
        .Expr => {
            if (!(is_this || handed_kind == .Ident || handed_kind == .Call)) return null;
            if (lowering.file.queries.constructor_function_shape(source) == null) return null;
            may_be_primitive = true;
        },
        else => return null,
    }
    const known_atoms = lowering.file.known_atoms();
    if (lowering.file.is_name_on_object_prototype(known_atoms.get)
        || lowering.file.is_name_on_object_prototype(known_atoms.set))
    {
        return null;
    }
    const bound = lowering.file.queries.files().bound(callee.file);
    const fn_scope = bound.fn_scope(callee.defines.definition);
    const mode: ECMAMode = if (bound.is_strict_scope(fn_scope)) .Strict else .Sloppy;
    let object = expression_mod.lower_expression(lowering, hir.id_at(site.args, 0));
    const value = if (has_value)
        expression_mod.lower_expression(lowering, hir.id_at(site.args, 2))
    else
        lowering.builder.@"undefined"();
    lowering.set_position(hir.exprAt(call_expr).pos);
    const key = PropertyName{ Constant: lowering.file.name_key(name) };
    const is_there = lowering.create_block();
    const is_not = lowering.create_block();
    const done = lowering.create_block();
    const result = lowering.builder.create_variable(null);
    if (may_be_primitive) {
        const on_object = lowering.split_on_type(object, TypeTable.OBJECT);
        lowering.continue_in(on_object.not_taken);
        const function = expression_mod.lower_expression(lowering, site.callee);
        const written_val = expression_mod.lower_expression(lowering, written);
        const no_object = claim_primitive(lowering, on_object.not_taken_value);
        const unread = lowering.builder.@"undefined"();
        // `key in object` throws.
        let thrown: ValueId = undefined;
        if (has_value) {
            const args3: [3]ValueId = [ no_object, written_val, unread ];
            thrown = call_mod.emit_call(lowering, function, null, &args3);
        } else {
            const args2: [2]ValueId = [ no_object, written_val ];
            thrown = call_mod.emit_call(lowering, function, null, &args2);
        }
        lowering.builder.throw(thrown);
        lowering.continue_in(on_object.taken);
        object = lowering.claim_operand_kind(on_object.taken_value, .Object);
    } else {
        const this_opt = lowering.builder.this_value();
        if (this_opt == null || this_opt.?.raw != object.raw) {
            // `this` of a derived class is read out of a variable that is empty until `super()` answers.
            object = lowering.claim_operand_kind(object, .Object);
        }
    }
    const has = lowering.emit_has(object, key);
    lowering.builder.branch(has, Edge.to(is_there), Edge.to(is_not));
    lowering.continue_in(is_there);
    lowering.emit_define(object, key, value);
    const defined_result = switch (callee.answer) {
        .Value => value,
        .DefinedObjectOrStoredValue => object,
        .Object => object,
    };
    lowering.builder.write_variable(result, defined_result);
    lowering.jump(done);

    lowering.continue_in(is_not);
    lowering.emit_set_in_mode(object, key, value, mode);
    const set_result = switch (callee.answer) {
        .Value => value,
        .DefinedObjectOrStoredValue => value,
        .Object => object,
    };
    lowering.builder.write_variable(result, set_result);
    lowering.jump(done);

    lowering.continue_in(done);
    lowering.file.known_helpers_lowered.calls += 1;
    return lowering.builder.read_variable(result);
}

/// The value behind a test that it is no object.
fn claim_primitive(lowering: auto, value: ValueId): ValueId {
    const primitives: [6]ir_ids.TypeId = [
        TypeTable.NULLISH,
        TypeTable.BOOLEAN,
        TypeTable.NUMBER,
        TypeTable.STRING,
        TypeTable.SYMBOL,
        TypeTable.BIGINT,
    ];
    const primitive = lowering.file.fragment.types.union_all(&primitives);
    return lowering.builder.convert(value, DeclaredType.claimed(primitive), .None);
}

/// Returns the helper `Shape` when `callee` is a single certain published helper.
pub fn shape_of_one_published_helper(lowering: auto, callee: *const KnownCallee): Shape? {
    if (callee.functions.items.len != 1) return null;
    const held = callee.functions.items[0];
    const known_helpers = lowering.file.inputs.known_helpers;
    const known_opt = known_helpers.function(callee.file, held.definition);
    if (known_opt == null) return null;
    const known_fn = known_opt.?;
    const input = resolve_input(lowering.file);
    const only_pub = kh_resolve.calls_only_published_helpers(
        lowering.allocator,
        &input,
        callee.file,
        held.definition,
    ) catch false;
    const is_certain = !callee.needs_guard()
        && callee.holds_from_the_start
        && known_fn.names_locked_globals
        && only_pub;
    if (is_certain) return known_fn.shape;
    return null;
}

/// Lowers `_possibleConstructorReturn(this, superCall)` into fast type splits.
fn lower_possible_constructor_return(
    lowering: auto,
    call_expr: ExprId,
    site: auto,
    callee: *const KnownCallee,
): ValueId? {
    const hir = lowering.file.hir;
    if (site.args.len != 2) return null;
    const shape_opt = shape_of_one_published_helper(lowering, callee);
    if (shape_opt == null) return null;
    const shape = shape_opt.?;
    const this_val = expression_mod.lower_expression(lowering, hir.id_at(site.args, 0));
    const answered_in = expression_mod.lower_expression(lowering, hir.id_at(site.args, 1));
    lowering.set_position(hir.exprAt(call_expr).pos);
    const join = lowering.create_block();
    const result = lowering.builder.add_parameter(join, null);

    const on_object = lowering.split_on_type(answered_in, TypeTable.OBJECT);
    lowering.continue_in(on_object.taken);
    const object = lowering.builder.to_object(on_object.taken_value, null);
    const obj_arg: [1]ValueId = [object];
    lowering.jump_with(join, &obj_arg);

    lowering.continue_in(on_object.not_taken);
    let answered = claim_primitive(lowering, on_object.not_taken_value);
    if (shape == .PossibleConstructorReturnChecked) {
        const on_undefined = lowering.split_on_type(answered, TypeTable.UNDEFINED);
        lowering.continue_in(on_undefined.not_taken);
        const undefined_val = lowering.builder.@"undefined"();
        const throw_args: [2]ValueId = [ undefined_val, on_undefined.not_taken_value ];
        const thrown = emit_call_of_helper(lowering, call_expr, site, &throw_args);
        lowering.builder.throw(thrown);
        lowering.continue_in(on_undefined.taken);
        answered = on_undefined.taken_value;
    }
    const on_this = lowering.split_on_type(this_val, TypeTable.OBJECT);
    lowering.continue_in(on_this.taken);
    const taken_this: [1]ValueId = [on_this.taken_value];
    lowering.jump_with(join, &taken_this);

    lowering.continue_in(on_this.not_taken);
    const no_object = claim_primitive(lowering, on_this.not_taken_value);
    const slow_args: [2]ValueId = [ no_object, answered ];
    * = emit_call_of_helper(lowering, call_expr, site, &slow_args);
    const no_obj_arg: [1]ValueId = [no_object];
    lowering.jump_with(join, &no_obj_arg);

    lowering.continue_in(join);
    return result;
}

/// Lowers `_assertThisInitialized(this)` into a fast object type check.
fn lower_assert_this_initialized(
    lowering: auto,
    call_expr: ExprId,
    site: auto,
    callee: *const KnownCallee,
): ValueId? {
    const hir = lowering.file.hir;
    if (site.args.len != 1) return null;
    if (shape_of_one_published_helper(lowering, callee) == null) return null;
    const this_val = expression_mod.lower_expression(lowering, hir.id_at(site.args, 0));
    lowering.set_position(hir.exprAt(call_expr).pos);
    const join = lowering.create_block();
    const result = lowering.builder.add_parameter(join, null);

    const on_this = lowering.split_on_type(this_val, TypeTable.OBJECT);
    lowering.continue_in(on_this.taken);
    const taken_arg: [1]ValueId = [on_this.taken_value];
    lowering.jump_with(join, &taken_arg);

    lowering.continue_in(on_this.not_taken);
    const no_object = claim_primitive(lowering, on_this.not_taken_value);
    const slow_args: [1]ValueId = [no_object];
    * = emit_call_of_helper(lowering, call_expr, site, &slow_args);
    lowering.jump_with(join, &slow_args);

    lowering.continue_in(join);
    return result;
}

/// Lowers `__importDefault(mod)` into an inline `__esModule` check + `{ default: mod }` wrapper.
fn lower_import_default(
    lowering: auto,
    call_expr: ExprId,
    site: auto,
    callee: *const KnownCallee,
): ValueId? {
    const hir = lowering.file.hir;
    if (callee.functions.items.len != 1 || site.args.len != 1) return null;
    const held = callee.functions.items[0];
    const is_certain = !callee.needs_guard() && callee.holds_from_the_start;
    let lowered_callee_opt: Callee? = null;
    if (!is_certain) lowered_callee_opt = lowering.lower_callee(site.callee, null, null);
    let lowered_args = lowering.lower_arguments(site.args);
    let arguments = switch (lowered_args) {
        .Values vals => move vals,
        .List => unreachable,
    };
    const value = arguments.items[0];
    lowering.set_position(hir.exprAt(call_expr).pos);

    let other_way: SlowPathCallee? = null;
    if (lowered_callee := lowered_callee_opt) {
        const slow_path = lowering.create_block();
        const other_callee = Callee{
            function: lowering.builder.add_edge_result(slow_path),
            receiver: lowered_callee.receiver,
            key: null,
            name: lowered_callee.name,
        };
        const helper_fn = reference_function(lowering.file, callee.file, held.closure);
        const is_helper = lowering.builder.is_closure_of(helper_fn, lowered_callee.function);
        const passed = lowering.create_block();
        const proofs: [1]u32 = [0];
        const differs = Edge.with_proofs(slow_path, &proofs);
        lowering.builder.branch(is_helper, Edge.to(passed), differs);
        lowering.continue_in(passed);
        other_way = SlowPathCallee{ callee: other_callee, slow_path: slow_path };
    }

    const result = lowering.builder.create_variable(null);
    const asked = lowering.create_block();
    const marked = lowering.create_block();
    const wrapped = lowering.create_block();
    const done = lowering.create_block();

    const is_something = lowering.builder.to_boolean(value);
    lowering.builder.branch(is_something, Edge.to(asked), Edge.to(wrapped));
    lowering.continue_in(asked);
    const es_text = lowering.file.intern_bytes("__esModule");
    const marker_key = lowering.file.text_key(es_text);
    const marker = lowering.emit_get(value, PropertyName{ Constant: marker_key });
    const is_marked = lowering.builder.to_boolean(marker);
    lowering.builder.branch(is_marked, Edge.to(marked), Edge.to(wrapped));

    lowering.continue_in(marked);
    lowering.builder.write_variable(result, value);
    lowering.jump(done);

    lowering.continue_in(wrapped);
    const default_name = lowering.file.name_key(lowering.file.known_atoms().default);
    const layout = lowering.file.layout_of_one_field_made_at(call_expr, default_name);
    let wrapper = lowering.begin_object(layout);
    lowering.add_property(&wrapper, PropertyName{ Constant: default_name }, value, null);
    const finished = object_mod.finish_object(lowering, move wrapper);
    lowering.builder.write_variable(result, finished);
    lowering.jump(done);

    lowering.file.known_helpers_lowered.calls += 1;
    if (fallback := other_way) {
        lowering.continue_in(fallback.slow_path);
        const returned = lowering.emit_call_expression(
            call_expr,
            fallback.callee,
            Arguments{ Values: move arguments },
            Tail{ No: {} },
        );
        lowering.builder.write_variable(result, returned);
        lowering.jump(done);
    } else {
        arguments.deinit();
    }
    lowering.continue_in(done);
    return lowering.builder.read_variable(result);
}

fn lower_private_state_definition(
    lowering: auto,
    call_expr: ExprId,
    site: auto,
    state: PrivateStateSite,
): ValueId? {
    const method: BuiltinId = switch (state.kind) {
        .Field => .WeakMapPrototypeSet,
        .Brand => .WeakSetPrototypeAdd,
    };
    const argument_count: u32 = switch (state.kind) {
        .Field => 2,
        .Brand => 1,
    };
    const callee = expression_mod.skip_type_syntax(lowering.file, site.callee);
    if (!is_plain_call(lowering.file, site)
        || site.args.len != argument_count
        || lowering.file.hir.member_key(callee) == null)
    {
        return null;
    }
    let lowered = lower_call_operands(lowering, call_expr, site);
    const collection = lowered.callee.receiver.?;
    const object = lowered.arguments.items[0];
    const is_object = lowering.builder.type_test(object, TypeTable.OBJECT);
    emit_guard(lowering, is_object, lowered.slow_path);
    const access = PrivateStateAccess{
        state: state.state,
        collection: collection,
        object: object,
    };
    const value: ValueId? = if (lowered.arguments.items.len > 1) lowered.arguments.items[1] else null;
    const has_entry = lowering.emit_state_test(access);
    const update = lowering.create_block();
    const insert = lowering.create_block();
    const merge = lowering.create_block();
    lowering.builder.branch(has_entry, Edge.to(update), Edge.to(insert));

    lowering.continue_in(update);
    if (v := value) {
        lowering.emit_state_set(access, v);
    }
    lowering.jump(merge);

    lowering.continue_in(insert);
    guard_builtin(lowering, lowered.callee.function, method, lowered.slow_path);
    lowering.emit_state_definition(access, value);
    lowering.jump(merge);

    lowering.continue_in(merge);
    return finish_with_slow_path(lowering, move lowered, collection);
}

fn lower_private_state_test(
    lowering: auto,
    call_expr: ExprId,
    site: auto,
    state: PrivateStateSite,
): ValueId? {
    let lowered = lower_call_operands(lowering, call_expr, site);
    const collection = lowered.callee.receiver.?;
    const has_entry = lowering.emit_state_test(PrivateStateAccess{
        state: state.state,
        collection: collection,
        object: lowered.arguments.items[0],
    });
    emit_guard(lowering, has_entry, lowered.slow_path);
    const yes = lowering.builder.boolean(true);
    return finish_with_slow_path(lowering, move lowered, yes);
}

fn emit_call_of_private_accessor(
    lowering: auto,
    access: PrivateStateAccess,
    accessor: ValueId,
    value: ValueId?,
    receiver_is_argument: bool,
    slow_path: BlockId,
): ValueId {
    const receiver = access.object;
    const is_not_called = lowering.create_block();
    const is_function = lowering.builder.type_test(accessor, TypeTable.FUNCTION);
    emit_guard(lowering, is_function, is_not_called);

    let arguments = std.array_list.Managed(ValueId).init(lowering.allocator);
    defer arguments.deinit();
    let this_arg: ValueId? = null;
    if (receiver_is_argument) {
        arguments.append(receiver) catch unreachable;
    } else {
        const call_key = lowering.file.name_key(lowering.file.known_atoms().call);
        const call_fn = lowering.emit_get(accessor, PropertyName{ Constant: call_key });
        guard_builtin(lowering, call_fn, .FunctionPrototypeCall, is_not_called);
        this_arg = receiver;
    }
    if (v := value) {
        arguments.append(v) catch unreachable;
    }
    const result = call_mod.emit_call(lowering, accessor, this_arg, arguments.items);
    const done = lowering.create_block();
    lowering.jump(done);

    // The helper finds the entry in the collection.
    lowering.continue_in(is_not_called);
    lowering.emit_entry_of_collection(access, null);
    lowering.jump(slow_path);

    lowering.continue_in(done);
    return result;
}

fn lower_private_field_access(
    lowering: auto,
    call_expr: ExprId,
    site: auto,
    state: PrivateStateSite,
): ValueId? {
    const input = resolve_input(lowering.file);
    const helper_call_opt = kh_resolve.resolve_private_field_call(
        lowering.allocator,
        &input,
        lowering.file.file,
        call_expr,
    ) catch null;
    let helper_call = helper_call_opt.?;
    std.debug.assert(helper_call.supports_private_state(state.kind));
    const kind = helper_call.access(state.kind).?;
    const callee = &helper_call.callee;
    if (!is_lowered(lowering.file, callee.file) || may_be_never_made(lowering, callee)) return null;
    let lowered = lower_call_operands(lowering, call_expr, site);
    guard_callee(lowering, &lowered, callee, callee.functions.items[0]);
    const access = PrivateStateAccess{
        state: state.state,
        collection: lowered.arguments.items[helper_call.state],
        object: lowered.arguments.items[helper_call.receiver],
    };
    let result: ValueId = undefined;
    switch (kind) {
        .Add add_info => {
            const val: ValueId? = switch (state.kind) {
                .Brand => null,
                .Field => if (add_info.value != null)
                    lowered.arguments.items[add_info.value.?]
                else
                    lowering.builder.@"undefined"(),
            };
            lowering.emit_state_addition(access, val, lowered.slow_path);
            result = if (add_info.answers_collection)
                access.collection
            else
                lowering.builder.@"undefined"();
        },
        else => {
            const has_entry = lowering.emit_state_test(access);
            emit_guard(lowering, has_entry, lowered.slow_path);
            result = switch (kind) {
                .Get => lowering.emit_state_get(access),
                .Set set_info => blk: {
                    const val = lowered.arguments.items[set_info.value];
                    lowering.emit_state_set(access, val);
                    break :blk val;
                },
                .GetMethod gm => lowered.arguments.items[gm.member],
                .GetReceiver => access.object,
                .ApplyDescriptor desc => blk: {
                    const fn_id = reference_function(lowering.file, callee.file, desc.function);
                    let params = std.array_list.Managed(ValueId).init(lowering.allocator);
                    defer params.deinit();
                    params.append(access.object) catch unreachable;
                    params.append(lowering.emit_state_get(access)) catch unreachable;
                    let ret_val: ValueId? = null;
                    if (v_idx := desc.value) {
                        const v = lowered.arguments.items[v_idx];
                        params.append(v) catch unreachable;
                        ret_val = v;
                    }
                    const answer = lowering.emit_direct_call(
                        fn_id,
                        EntryArguments{
                            this_value: null,
                            new_target: null,
                            parameters: params.items,
                        },
                    );
                    break :blk ret_val ?? answer;
                },
                .Has => lowering.builder.boolean(true),
                .CallGetter cg => emit_call_of_private_accessor(
                    lowering,
                    access,
                    lowered.arguments.items[cg.getter],
                    null,
                    cg.receiver_is_argument,
                    lowered.slow_path,
                ),
                .CallSetter cs => blk: {
                    const setter = lowered.arguments.items[cs.setter];
                    const val = lowered.arguments.items[cs.value];
                    * = emit_call_of_private_accessor(
                        lowering,
                        access,
                        setter,
                        val,
                        cs.receiver_is_argument,
                        lowered.slow_path,
                    );
                    break :blk val;
                },
                .Add => unreachable,
                .Update => unreachable,
            };
        },
    }
    return finish_with_slow_path(lowering, move lowered, result);
}

fn lower_static_member_access(lowering: auto, call_expr: ExprId, site: auto): ValueId? {
    const input = resolve_input(lowering.file);
    const helper_call_opt = kh_resolve.resolve_private_field_call(
        lowering.allocator,
        &input,
        lowering.file.file,
        call_expr,
    ) catch null;
    if (helper_call_opt == null) return null;
    let helper_call = helper_call_opt.?;
    if (!helper_call.compares_classes()) return null;
    let member_idx: usize? = null;
    if (helper_call.helper == .ClassPrivateFieldGet) {
        switch (helper_call.target) {
            .Member m => {
                if (m.kind == .Method && m.argument != null) {
                    member_idx = m.argument;
                } else {
                    return null;
                }
            },
            else => return null,
        }
    } else if (helper_call.helper != .ClassPrivateFieldIn) {
        return null;
    }
    const state = lowering.file.hir.id_at(site.args, helper_call.state);
    if (!may_hold_class(lowering.file, state)) return null;
    let lowered = lower_call_operands(lowering, call_expr, site);
    const callee = &helper_call.callee;
    guard_callee(lowering, &lowered, callee, callee.functions.items[0]);
    const slow_path = lowered.slow_path;
    const object = lowered.arguments.items[helper_call.receiver];
    const cls_val = lowered.arguments.items[helper_call.state];
    const is_class = lowering.builder.type_test(cls_val, TypeTable.FUNCTION);
    emit_guard(lowering, is_class, slow_path);
    let result: ValueId = undefined;
    if (m_idx := member_idx) {
        const is_receiver = lowering.builder.strict_eq(object, cls_val);
        emit_guard(lowering, is_receiver, slow_path);
        const member_val = lowered.arguments.items[m_idx];
        const is_declared = lowering.builder.to_boolean(member_val);
        emit_guard(lowering, is_declared, slow_path);
        result = member_val;
    } else {
        const is_object = lowering.builder.type_test(object, TypeTable.OBJECT);
        emit_guard(lowering, is_object, slow_path);
        result = lowering.builder.strict_eq(object, cls_val);
    }
    return finish_with_slow_path(lowering, move lowered, result);
}

/// Builds a `ResolveInput` borrowing the file's query files, modules, and known helpers.
pub fn resolve_input(file: auto): ResolveInput {
    return ResolveInput{
        files: file.queries.files(),
        modules: file.inputs.modules,
        helpers: file.inputs.known_helpers,
    };
}

fn resolves_to_builtin(file: auto, path_expr: BuiltinPathExpr): bool {
    const resolved_opt = file.builtins.of_pure_expr(path_expr.path);
    if (resolved_opt == null) return false;
    return switch (resolved_opt.?) {
        .Builtin b => b.id == path_expr.builtin,
        .DynamicGlobal => false,
        .Intrinsic => false,
    };
}

/// Returns the `(SymbolId, Atom)` binding of parameter `index` of `function` when it is a plain identifier.
pub fn find_parameter(file: auto, function: FnId, index: usize): ParameterBinding? {
    const hir = file.hir;
    const bound = file.bound;
    const params = hir.fnAt(function).params;
    if (index >= @as(usize, params.len)) return null;
    const param_id = hir.id_at(params, index);
    const pat_id = hir.paramAt(param_id).pat;
    const name = switch (hir.patAt(pat_id).kind) {
        .Ident atom => atom,
        else => return null,
    };
    const sym_opt = bound.declared_symbol_param(pat_id);
    if (sym_opt == null) return null;
    return ParameterBinding{ symbol: sym_opt.?, name: name };
}

fn find_has_own_property(file: auto, export_star: FnId): HasOwnPropertyFound? {
    const hir = file.hir;
    let stmts = find_statements(file.allocator, hir, export_star);
    defer stmts.deinit();
    if (stmts.items.len != 1) return null;
    const for_in = stmts.items[0];
    const body = switch (hir.stmtAt(for_in).kind) {
        .ForIn fi => fi.body,
        else => return null,
    };
    const test_expr = switch (hir.stmtAt(body).kind) {
        .If if_stmt => if_stmt.test_expr,
        else => return null,
    };
    const right = switch (hir.exprAt(expression_mod.skip_type_syntax(file, test_expr)).kind) {
        .Binary bin => if (bin.op == .And) bin.right else return null,
        else => return null,
    };
    const operand = switch (hir.exprAt(expression_mod.skip_type_syntax(file, right)).kind) {
        .Unary un => if (un.op == .Not) un.operand else return null,
        else => return null,
    };
    const callee_opt = find_callee(hir, operand);
    if (callee_opt == null) return null;
    const callee = callee_opt.?;
    const mk_opt = hir.member_key(callee);
    if (mk_opt == null) return null;
    const mk = mk_opt.?;
    const call_name = switch (mk[1]) {
        .Name atom => atom,
        else => return null,
    };
    const call_path = BuiltinPathExpr{ path: callee, builtin: .FunctionPrototypeCall };
    const function = expression_mod.skip_type_syntax(file, mk[0]);
    const has_own_property = BuiltinPathExpr{
        path: function,
        builtin: .ObjectPrototypeHasOwnProperty,
    };
    if (resolves_to_builtin(file, call_path) && resolves_to_builtin(file, has_own_property)) {
        return HasOwnPropertyFound{
            has_own_property: has_own_property,
            call_name: call_name,
        };
    }
    return null;
}

/// Extracts builtin call paths inside a `__createBinding` helper body.
pub fn find_create_binding_builtins(
    file: auto,
    create_binding: FnId,
    shape: Shape,
): CreateBindingBuiltins? {
    let builtins = std.array_list.Managed(BuiltinPathExpr).init(file.allocator);
    let stmts = find_statements(file.allocator, file.hir, create_binding);
    defer stmts.deinit();
    let define_stmt: StmtId = 0;
    if (shape == .CreateBindingReusesDescriptor && stmts.items.len == 4) {
        const describe_init = find_first_initializer(file, stmts.items[1]);
        if (describe_init == null) {
            builtins.deinit();
            return null;
        }
        const describe_callee = find_callee(file.hir, describe_init.?);
        if (describe_callee == null) {
            builtins.deinit();
            return null;
        }
        builtins.append(BuiltinPathExpr{
            path: describe_callee.?,
            builtin: .ObjectGetOwnPropertyDescriptor,
        }) catch unreachable;
        define_stmt = stmts.items[3];
    } else if (shape == .CreateBindingDefinesGetter && stmts.items.len == 2) {
        define_stmt = stmts.items[1];
    } else {
        builtins.deinit();
        return null;
    }
    const define_expr = switch (file.hir.stmtAt(define_stmt).kind) {
        .Expr e => e,
        else => {
            builtins.deinit();
            return null;
        },
    };
    const path_opt = find_callee(file.hir, define_expr);
    if (path_opt == null) {
        builtins.deinit();
        return null;
    }
    builtins.append(BuiltinPathExpr{
        path: path_opt.?,
        builtin: .ObjectDefineProperty,
    }) catch unreachable;
    for (expected of builtins.items) {
        if (!resolves_to_builtin(file, expected)) {
            builtins.deinit();
            return null;
        }
    }
    return CreateBindingBuiltins{
        builtins: move builtins,
        define: define_expr,
    };
}

fn find_written_descriptors(file: auto, raw_list: ExprId): DescriptorList? {
    const hir = file.hir;
    const list = expression_mod.skip_type_syntax(file, raw_list);
    let descriptors = DescriptorList.init(file.allocator);
    const elements = switch (hir.exprAt(list).kind) {
        .Null => return descriptors,
        .Array elems => elems,
        else => {
            descriptors.~init();
            return null;
        },
    };
    let elem_i: u32 = 0;
    while (elem_i < elements.len) : (elem_i += 1) {
        const element = expression_mod.skip_type_syntax(file, hir.id_at(elements, @as(usize, elem_i)));
        const properties = switch (hir.exprAt(element).kind) {
            .Object props => props,
            else => {
                descriptors.~init();
                return null;
            },
        };
        let prop_i: u32 = 0;
        while (prop_i < properties.len) : (prop_i += 1) {
            const prop_id = hir.id_at(properties, @as(usize, prop_i));
            const property = hir.propAt(prop_id);
            const ok_key = property.key == .Name;
            const ok_kind = property.kind == .Init || property.kind == .Method;
            const val_kind = hir.exprAt(expression_mod.skip_type_syntax(file, property.value)).kind;
            const ok_val = val_kind == .Fn
                || val_kind == .String
                || val_kind == .Number
                || val_kind == .True
                || val_kind == .False;
            if (!ok_key || !ok_kind || !ok_val) {
                descriptors.~init();
                return null;
            }
        }
        descriptors.items.append(element) catch unreachable;
    }
    return descriptors;
}

fn find_what_descriptor_writes(file: auto, descriptor: ExprId): WrittenDescriptor? {
    const hir = file.hir;
    const properties = switch (hir.exprAt(expression_mod.skip_type_syntax(file, descriptor)).kind) {
        .Object props => props,
        else => return null,
    };
    const ka = file.known_atoms();
    if (file.is_name_on_object_prototype(ka.value)
        || file.is_name_on_object_prototype(ka.get)
        || file.is_name_on_object_prototype(ka.set)
        || file.is_name_on_object_prototype(ka.enumerable)
        || file.is_name_on_object_prototype(ka.configurable)
        || file.is_name_on_object_prototype(ka.writable))
    {
        return null;
    }
    const atoms = file.queries.files().atoms;
    const key_atom = atoms.lookup("key");
    const value_atom = atoms.lookup("value");
    const get_atom = atoms.lookup("get");
    const set_atom = atoms.lookup("set");
    const enum_atom = atoms.lookup("enumerable");

    let key: PropId? = null;
    let is_named: [4]bool = [ false, false, false, false ];
    let prop_i: u32 = 0;
    while (prop_i < properties.len) : (prop_i += 1) {
        const prop_id = hir.id_at(properties, @as(usize, prop_i));
        const property = hir.propAt(prop_id);
        if (property.kind != .Init) return null;
        const name = switch (property.key) {
            .Name n => n,
            else => return null,
        };
        const held = hir.exprAt(expression_mod.skip_type_syntax(file, property.value)).kind;
        if (key_atom != null && name == key_atom.?) {
            if (key != null || held != .String) return null;
            key = prop_id;
            continue;
        }
        let place: usize = 4;
        if (value_atom != null && name == value_atom.?) {
            place = 0;
        } else if (get_atom != null && name == get_atom.?) {
            place = 1;
        } else if (set_atom != null && name == set_atom.?) {
            place = 2;
        } else if (enum_atom != null && name == enum_atom.?) {
            place = 3;
        } else {
            return null;
        }
        if (is_named[place] || (place == 3 && held != .True && held != .False)) return null;
        is_named[place] = true;
    }
    if (key == null) return null;
    return WrittenDescriptor{
        properties_start: properties.start,
        properties_len: properties.len,
        key: key.?,
        names_value: is_named[0],
        names_getter: is_named[1],
        names_setter: is_named[2],
        names_enumerable: is_named[3],
    };
}

fn is_keyed_by_function(file: auto, descriptor: ExprId): bool {
    const hir = file.hir;
    const properties = switch (hir.exprAt(descriptor).kind) {
        .Object props => props,
        else => return true,
    };
    const key_atom = file.queries.files().atoms.lookup("key");
    if (key_atom == null) return false;
    let prop_i: u32 = 0;
    while (prop_i < properties.len) : (prop_i += 1) {
        const prop_id = hir.id_at(properties, @as(usize, prop_i));
        const property = hir.propAt(prop_id);
        switch (property.key) {
            .Name name => {
                if (name == key_atom.?
                    && hir.exprAt(expression_mod.skip_type_syntax(file, property.value)).kind == .Fn)
                {
                    return true;
                }
            },
            else => {},
        }
    }
    return false;
}

fn is_define_properties_shape(shape: Shape): bool {
    return shape == .DefinePropertiesOfDescriptors
        || shape == .DefinePropertiesOfDescriptorsUnderConvertedKeys;
}

fn is_create_binding_shape(shape: Shape): bool {
    return shape == .CreateBindingDefinesGetter
        || shape == .CreateBindingReusesDescriptor;
}

fn find_define_property_locked(builtins: auto, path: ExprId): bool? {
    const resolved_opt = builtins.of_pure_expr(path);
    if (resolved_opt == null) return null;
    return switch (resolved_opt.?) {
        .Builtin b => if (b.id == .ObjectDefineProperty) b.locked_builtin() != null else null,
        else => null,
    };
}

fn plan_create_class(file: auto, home: FileId, create_class: FnId): CreateClassPlan? {
    const helpers = file.inputs.known_helpers;
    const files = file.queries.files();
    const hir = files.hir(home);
    const known_opt = helpers.function(home, create_class);
    if (known_opt == null) return null;
    const known_fn = known_opt.?;
    let defines_both_sides = false;
    let locks_prototype = false;
    switch (known_fn.shape) {
        .CreateClassDefinesBothSides => {
            defines_both_sides = true;
            locks_prototype = false;
        },
        .CreateClassDefinesBothSidesAndLocksPrototype => {
            defines_both_sides = true;
            locks_prototype = true;
        },
        .CreateClassDefinesPrototype => {
            defines_both_sides = false;
            locks_prototype = false;
        },
        .CreateClassDefinesAndLocksPrototype => {
            defines_both_sides = false;
            locks_prototype = true;
        },
        else => return null,
    }
    if (known_fn.references.items.len != 1) return null;
    const input = resolve_input(file);
    const define_properties_opt = kh_resolve.resolve_reference(
        &input,
        home,
        known_fn.references.items[0],
        is_define_properties_shape,
    );
    if (define_properties_opt == null) return null;
    const define_properties = define_properties_opt.?;
    const definition = define_properties.function.definition;
    const defines_opt = helpers.function(home, definition);
    if (defines_opt == null) return null;
    const converts_keys = defines_opt.?.shape == .DefinePropertiesOfDescriptorsUnderConvertedKeys;
    if (converts_keys) {
        const only_pub = kh_resolve.calls_only_published_helpers(
            file.allocator,
            &input,
            home,
            definition,
        ) catch false;
        if (!only_pub) return null;
    }
    const builtins = if (home == file.file)
        file.builtins
    else blk: {
        const parsed = load_sources.parsed_source(files, home);
        if (parsed == null) return null;
        break :blk &parsed.?.builtins;
    };
    let stmts = find_statements(file.allocator, hir, definition);
    defer stmts.deinit();
    if (stmts.items.len != 1) return null;
    const loop_body = switch (hir.stmtAt(stmts.items[0]).kind) {
        .For f => f.body,
        else => return null,
    };
    const body_stmts = switch (hir.stmtAt(loop_body).kind) {
        .Block b => b,
        else => return null,
    };
    if (body_stmts.len == 0) return null;
    const last = hir.id_at(body_stmts, @as(usize, body_stmts.len - 1));
    const define_expr = switch (hir.stmtAt(last).kind) {
        .Expr e => e,
        else => return null,
    };
    const last_seq = find_last_of_sequence(hir, define_expr, 0);
    if (last_seq == null) return null;
    const define_property_opt = find_callee(hir, last_seq.?);
    if (define_property_opt == null) return null;
    const define_property = define_property_opt.?;
    const locked_opt = find_define_property_locked(builtins, define_property);
    if (locked_opt == null) return null;
    let builtins_are_locked = locked_opt.?;
    let lock_prototype: LockOfPrototype? = null;
    if (locks_prototype) {
        let cc_stmts = find_statements(file.allocator, hir, create_class);
        defer cc_stmts.deinit();
        let lock_expr: ExprId = 0;
        if (cc_stmts.items.len == 1) {
            switch (hir.stmtAt(cc_stmts.items[0]).kind) {
                .Return val => {
                    if (hir.is_expr_none(val)) return null;
                    const found = find_last_of_sequence(hir, val, 1);
                    if (found == null) return null;
                    lock_expr = found.?;
                },
                else => return null,
            }
        } else {
            const idx: usize = 1 + @as(usize, if (defines_both_sides) 1 else 0);
            if (idx >= cc_stmts.items.len) return null;
            switch (hir.stmtAt(cc_stmts.items[idx]).kind) {
                .Expr e => lock_expr = e,
                else => return null,
            }
        }
        const path_opt = find_callee(hir, lock_expr);
        if (path_opt == null) return null;
        const lock_locked = find_define_property_locked(builtins, path_opt.?);
        if (lock_locked == null) return null;
        builtins_are_locked = builtins_are_locked && lock_locked.?;
        const site_id = switch (hir.exprAt(hir.skip_type_assertions(lock_expr)).kind) {
            .Call id => id,
            else => return null,
        };
        const lock_site = hir.callAt(site_id);
        lock_prototype = LockOfPrototype{
            callee: path_opt.?,
            name: hir.id_at(lock_site.args, 1),
            descriptor: hir.id_at(lock_site.args, 2),
        };
    }
    return CreateClassPlan{
        defines_both_sides: defines_both_sides,
        define_properties: define_properties,
        define_property: define_property,
        lock_prototype: lock_prototype,
        converts_keys: converts_keys,
        builtins_are_locked: builtins_are_locked,
        prototype_name: file.text_key(file.intern_bytes("prototype")),
        enumerable_name: file.text_key(file.intern_bytes("enumerable")),
        configurable_name: file.text_key(file.intern_bytes("configurable")),
        writable_name: file.text_key(file.intern_bytes("writable")),
        value_name: file.text_key(file.intern_bytes("value")),
        key_name: file.text_key(file.intern_bytes("key")),
    };
}

/// Returns the operand of a Babel `_typeof(x)` helper call when it can be lowered directly to `typeof`.
pub fn find_operand_of_typeof_helper(file: auto, call_expr: ExprId): ExprId? {
    const hir = file.hir;
    const helpers = file.inputs.known_helpers;
    if (!helpers.has_bindings()) return null;
    const site_id = switch (hir.exprAt(call_expr).kind) {
        .Call id => id,
        else => return null,
    };
    const site = hir.callAt(site_id);
    if (!is_plain_call(file, site) || site.args.len != 1) return null;
    const input = resolve_input(file);
    const callee_opt = kh_resolve.resolve_callee(
        file.allocator,
        &input,
        file.file,
        site.callee,
    ) catch null;
    if (callee_opt == null) return null;
    let callee = callee_opt.?;
    if (callee.functions.items.len != 1) return null;
    const held = callee.functions.items[0];
    const known_opt = helpers.function(callee.file, held.definition);
    if (known_opt == null) return null;
    const known_fn = known_opt.?;
    const is_helper = callee.file == file.file
        && !callee.needs_guard()
        && known_fn.shape == .TypeofAnswersSymbolForSymbols
        && known_fn.relies_on_facts
        && known_fn.is_named_only_to_be_called;
    const operand = hir.id_at(site.args, 0);
    const target = expression_mod.skip_type_syntax(file, operand);
    const is_declared = file.bound.binding(target) != .Free
        && file.bound.dynamic_lookup_scope_expr(target) == null;
    const is_read_alike = hir.exprAt(target).kind != .Ident
        || is_declared
        || file.is_always_resolvable(target);
    if (is_helper && is_read_alike) return operand;
    return null;
}

fn plan_export_star(file: auto, export_star: FnId): ExportStarPlan? {
    const helpers = file.inputs.known_helpers;
    const known_opt = helpers.function(file.file, export_star);
    if (known_opt == null) return null;
    const known_fn = known_opt.?;
    if (known_fn.shape != .ExportStarBindsNamesTheTargetLacks
        || known_fn.references.items.len != 1)
    {
        return null;
    }
    const input = resolve_input(file);
    const create_binding_opt = kh_resolve.resolve_reference(
        &input,
        file.file,
        known_fn.references.items[0],
        is_create_binding_shape,
    );
    if (create_binding_opt == null) return null;
    const create_binding = create_binding_opt.?;
    const known_binding_opt = helpers.function(file.file, create_binding.function.definition);
    if (known_binding_opt == null) return null;
    const known_binding = known_binding_opt.?;
    const shape = known_binding.shape;
    if (known_binding.functions.items.len != 2) return null;
    const definition = known_binding.functions.items[0];
    const getter = known_binding.functions.items[1];
    if (is_left_out(file, file.file, getter)) return null;
    const hop_opt = find_has_own_property(file, export_star);
    if (hop_opt == null) return null;
    const hop = hop_opt.?;
    const key_first_opt = is_key_first_capture(file, definition, getter);
    if (key_first_opt == null) return null;
    const cb_builtins_opt = find_create_binding_builtins(file, definition, shape);
    if (cb_builtins_opt == null) return null;
    let cb_builtins = move cb_builtins_opt.?;
    return ExportStarPlan{
        create_binding: create_binding,
        getter: getter,
        reuses_descriptors: shape == .CreateBindingReusesDescriptor,
        key_is_first_capture: key_first_opt.?,
        has_own_property: hop.has_own_property,
        call_name: hop.call_name,
        create_binding_builtins: move cb_builtins.builtins,
    };
}

fn is_new_expression(file: auto, value: ExprId): bool {
    return file.hir.exprAt(expression_mod.skip_type_syntax(file, value)).kind == .New;
}

fn may_hold_class(file: auto, raw_state: ExprId): bool {
    const hir = file.hir;
    const bound = file.bound;
    const state = expression_mod.skip_type_syntax(file, raw_state);
    if (hir.exprAt(state).kind != .Ident) return true;
    const symbol = switch (bound.binding(state)) {
        .Symbol s => s,
        else => return true,
    };
    switch (bound.binding_initializer(hir, symbol)) {
        .Expression val => {
            if (is_new_expression(file, val)) return false;
        },
        else => {},
    }
    for (store of bound.stores_to(symbol)) {
        if (store.kind != .Assign) continue;
        switch (bound.parent_of_expr(store.target)) {
            .Expr assignment => {
                switch (hir.exprAt(assignment).kind) {
                    .Assign asgn => {
                        if (is_new_expression(file, asgn.value)) return false;
                    },
                    else => {},
                }
            },
            else => {},
        }
    }
    return true;
}

fn is_lowered(file: auto, home: FileId): bool {
    return file.inputs.is_file_lowered(home);
}

/// Reports whether `(home, function)` is never created because its file, enclosing function,
/// or declaration is omitted from the executable.
pub fn is_left_out(file: auto, home: FileId, function: FnId): bool {
    if (!is_lowered(file, home)) return true;
    const functions = file.inputs.library_functions;
    const declarations = functions.left_out_declarations();
    const bound = file.queries.files().bound(home);
    const hir = file.queries.files().hir(home);

    let from_opt: FnId? = function;
    while (cur_fn := from_opt) {
        let node_opt = bound.make_parent_fn_body(cur_fn);
        while (node := node_opt) {
            if (is_parent_node_left_out(functions, declarations, bound, home, node)) return true;
            node_opt = step_parent_outward(declarations, bound, hir, home, node);
        }
        from_opt = bound.fn_enclosing_opt(cur_fn);
    }
    return false;
}

fn is_member_in_left_out_class(declarations: auto, bound: auto, home: FileId, member: MemberId): bool {
    if (cls_id := bound.member_class(member)) return declarations.is_class_left_out(home, cls_id);
    return false;
}

fn is_parent_node_left_out(
    functions: auto,
    declarations: auto,
    bound: auto,
    home: FileId,
    node: auto,
): bool {
    return switch (node) {
        .FnBody fn_id => blk: {
            switch (bound.fn_owner(fn_id)) {
                .Member member => {
                    if (is_member_in_left_out_class(declarations, bound, home, member)) break :blk true;
                },
                else => {},
            }
            break :blk functions.is_left_out_ref(home, fn_id);
        },
        .MemberInit member => is_member_in_left_out_class(declarations, bound, home, member),
        .ClassExtends cls_id => declarations.is_class_left_out(home, cls_id)
            && !declarations.is_heritage_check_kept(home, cls_id),
        .MemberKey member => is_member_in_left_out_class(declarations, bound, home, member)
            && !declarations.is_key_conversion_kept(home, member),
        .Stmt statement => declarations.is_statement_left_out(home, statement),
        .VarInit declarator => declarations.is_declarator_left_out(home, declarator),
        else => false,
    };
}

fn step_parent_outward(
    declarations: auto,
    bound: auto,
    hir: auto,
    home: FileId,
    node: auto,
): (@TypeOf(bound.parent_of_expr(0)))? {
    return switch (node) {
        .Expr expr => bound.parent_of_expr(expr),
        .Prop prop => blk: {
            const literal = bound.prop_owner_opt(prop);
            if (literal == null) break :blk null;
            break :blk bound.parent_of_expr(literal.?);
        },
        .PropKey prop => blk: {
            const literal = bound.prop_owner_opt(prop);
            if (literal == null) break :blk null;
            break :blk bound.parent_of_expr(literal.?);
        },
        .MethodKey prop => blk: {
            const literal = bound.prop_owner_opt(prop);
            if (literal == null) break :blk null;
            break :blk bound.parent_of_expr(literal.?);
        },
        .PatPropDefault prop => modules_mod.parent_of_pattern(bound, hir.patPropAt(prop).value),
        .PatKey prop => modules_mod.parent_of_pattern(bound, hir.patPropAt(prop).value),
        .PatElemDefault elem => modules_mod.parent_of_pattern(bound, hir.patElemAt(elem).pat),
        .ClassExtends cls_id => blk: {
            if (!declarations.is_heritage_check_kept(home, cls_id)) break :blk bound.class_owner_parent(cls_id);
            break :blk null;
        },
        .MemberKey member => blk: {
            if (!declarations.is_key_conversion_kept(home, member)) {
                if (cls_id := bound.member_class(member)) break :blk bound.class_owner_parent(cls_id);
            }
            break :blk null;
        },
        .Stmt statement => bound.parent_of_stmt(statement),
        .VarInit declarator => bound.make_parent_stmt(bound.var_stmt_at(declarator)),
        .Case case_id => bound.make_parent_stmt(bound.case_stmt_at(case_id)),
        .FnBody fn_id => switch (bound.fn_owner(fn_id)) {
            .Expr written => bound.parent_of_expr(written),
            .Stmt statement => bound.parent_of_stmt(statement),
            else => null,
        },
        else => null,
    };
}

fn is_plain_call(file: auto, site: auto): bool {
    if (site.chain != .No) return false;
    const hir = file.hir;
    let arg_i: u32 = 0;
    while (arg_i < site.args.len) : (arg_i += 1) {
        const arg = hir.id_at(site.args, @as(usize, arg_i));
        if (hir.exprAt(arg).kind == .Spread) return false;
    }
    return true;
}

fn reference_function(file: auto, home: FileId, function: FnId): FunctionId {
    return file.reference_source_function(home, function);
}

fn find_statements(
    allocator: std.mem.Allocator,
    hir: auto,
    function: FnId,
): std.array_list.Managed(StmtId) {
    let list = std.array_list.Managed(StmtId).init(allocator);
    switch (hir.fnAt(function).body) {
        .Block statements => {
            let idx: u32 = 0;
            while (idx < statements.len) : (idx += 1) {
                list.append(hir.id_at(statements, @as(usize, idx))) catch unreachable;
            }
        },
        .Expr => {},
        .None => {},
    }
    return list;
}

fn find_first_initializer(file: auto, statement: StmtId): ExprId? {
    const declarations = switch (file.hir.stmtAt(statement).kind) {
        .Var decls => decls,
        else => return null,
    };
    if (declarations.len == 0) return null;
    const decl_id = file.hir.id_at(declarations, 0);
    const init_expr = file.hir.varDeclAt(decl_id).init;
    if (file.hir.is_expr_none(init_expr)) return null;
    return init_expr;
}

fn find_last_of_sequence(hir: auto, start_seq: ExprId, skipped: usize): ExprId? {
    let sequence = hir.skip_type_assertions(start_seq);
    let idx: usize = 0;
    while (idx < skipped) : (idx += 1) {
        switch (hir.exprAt(sequence).kind) {
            .Binary bin => {
                if (bin.op != .Comma) return null;
                sequence = hir.skip_type_assertions(bin.left);
            },
            else => return null,
        }
    }
    return switch (hir.exprAt(sequence).kind) {
        .Binary bin => if (bin.op == .Comma) hir.skip_type_assertions(bin.right) else sequence,
        else => sequence,
    };
}

fn find_callee(hir: auto, call_expr: ExprId): ExprId? {
    const site_id = switch (hir.exprAt(hir.skip_type_assertions(call_expr)).kind) {
        .Call id => id,
        else => return null,
    };
    return hir.skip_type_assertions(hir.callAt(site_id).callee);
}

fn is_key_first_capture(file: auto, create_binding: FnId, getter: FnId): bool? {
    const source_opt = find_parameter(file, create_binding, 1);
    const key_opt = find_parameter(file, create_binding, 2);
    if (source_opt == null || key_opt == null) return null;
    const source_cap = Capture{ Value: BindingRef{ Symbol: source_opt.?.symbol } };
    const key_cap = Capture{ Value: BindingRef{ Symbol: key_opt.?.symbol } };
    const caps = file.scopes.captures_of_source(file.file, getter);
    if (caps.len != 2) return null;
    if (captures_equal(caps[0], source_cap) && captures_equal(caps[1], key_cap)) return false;
    if (captures_equal(caps[0], key_cap) && captures_equal(caps[1], source_cap)) return true;
    return null;
}

fn captures_equal(lhs: Capture, rhs: Capture): bool {
    return std.meta.eql(lhs, rhs);
}
