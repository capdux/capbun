// Source: bun-v1.5.0 src/aot/lower/call/copied_factory.rs | Eco: decouple

import builtins_names from "../../builtins/names.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_ssa from "../../ir/ssa.cp";

pub const Atom = builtins_names.Atom;
pub const Edge = ir_ssa.Edge;
pub const FunctionKey = ir_keys.FunctionKey;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;
pub const ExprId = u32;
pub const FnId = u32;

fn find_given_name(file: auto, factory: FnId): Atom? {
    const hir = file.hir;
    const bound = file.bound;
    const expression = switch (bound.fns[factory].owner) {
        .Expr e => e,
        else => return null,
    };
    const outer = bound.outermost_type_assertion(hir, expression);
    return switch (bound.parent_of_expr(outer)) {
        .VarInit declaration => switch (hir.patAt(hir.varDeclAt(declaration).pat).kind) {
            .Ident name => name,
            else => null,
        },
        .Prop property => switch (hir.runtime_property_key(property)) {
            .Name name => name,
            else => null,
        },
        .Expr parent_opt => {
            const parent = parent_opt.some() ?? return null;
            return switch (hir.exprAt(parent).kind) {
                .Assign assign => switch (hir.exprAt(assign.target).kind) {
                    .Ident name => name,
                    else => null,
                },
                else => null,
            };
        }
        else => null,
    };
}

/// Such a closure passes the test for the factory, but has captured other variables than the copy would.
fn may_hold_closure_of_earlier_run(file: auto, callee: ExprId): bool {
    const variable = file.symbol_named_by(file.hir.skip_type_assertions(callee));
    if (!file.inputs.modules.may_be_reevaluated(file.file)) {
        return false;
    }
    if (sym := variable) {
        return !file.bound.is_stable_binding(sym);
    }
    return true;
}

fn key_of_factory(file: auto, factory: FnId): FunctionKey {
    return FunctionKey{
        Source: .{ file: file.file, function: factory },
    };
}

pub fn define_missing_factories(file: auto) {
    const hir = file.hir;
    for (copied of hir.copied_factories) {
        const key = key_of_factory(file, copied.factory);
        if (file.fragment.is_function_named(key) && !file.fragment.is_function_defined(key)) {
            const name = find_factory_name(file, copied.factory);
            const header = file.create_header_of_missing_function(copied.factory, name);
            const function = file.add_header_of_missing_function(key, header);
            file.lower_left_out_function(function);
        }
    }
}

fn find_factory_name(file: auto, factory: FnId): StringId? {
    if (file.shows_own_name(factory)) {
        return file.intern_own_name(factory);
    }
    const name = find_given_name(file, factory) ?? return null;
    return file.intern_atom(name);
}

fn emit_closure_of_copy(lowering: auto, copied: auto, copy: FnId): ValueId {
    const name = find_factory_name(lowering.file, copied.factory);
    const function = lowering.file.declare_source_function(copy, name);
    return lowering.emit_closure(function, null);
}

pub fn lower_call_of_copied_factory(lowering: auto, copied: auto): ValueId {
    const hir = lowering.file.hir;
    const call = switch (hir.exprAt(copied.sequence).kind) {
        .Binary bin => bin.right,
        else => unreachable,
    };
    const copy = switch (hir.exprAt(copied.function).kind) {
        .Fn f => f,
        else => unreachable,
    };
    const site = hir.callAt(copied.call);
    const called_by_name = lowering.file.scopes.function_called_by_name(call);
    if (fn_id := called_by_name) {
        if (fn_id != copied.factory) {
            return lowering.lower_expression(call);
        }
        const arguments = lowering.lower_arguments(site.args);
        lowering.set_position(hir.exprAt(call).pos);
        const callee = lowering.make_callee_without_key(
            emit_closure_of_copy(lowering, copied, copy),
            null,
            lowering.file.find_callee_name(site.callee),
        );
        return lowering.emit_call_expression(call, callee, arguments, .No);
    }
    if (may_hold_closure_of_earlier_run(lowering.file, site.callee)) {
        return lowering.lower_expression(call);
    }
    const callee = lowering.lower_callee(site.callee, null, null);
    const arguments = lowering.lower_arguments(site.args);
    lowering.set_position(hir.exprAt(call).pos);
    const ordinary = lowering.create_block();
    let other_callee = callee;
    other_callee.function = lowering.builder.add_edge_result(ordinary);
    other_callee.key = null;

    const key = key_of_factory(lowering.file, copied.factory);
    const factory = lowering.file.reference_function(key);
    const is_factory = lowering.builder.is_closure_of(factory, callee.function);
    const enters_copy = lowering.create_block();
    const proof_zero: [1]u32 = [0];
    const differs = Edge.with_proofs(ordinary, proof_zero[0..1]);
    lowering.builder.branch(is_factory, Edge.to(enters_copy), differs);
    const result = lowering.builder.create_variable(null);
    const done = lowering.create_block();

    lowering.continue_in(enters_copy);
    const closure = emit_closure_of_copy(lowering, copied, copy);
    const copy_callee = lowering.make_callee_without_key(closure, callee.this_val, callee.name);
    const created_copy = lowering.emit_call_expression(call, copy_callee, arguments.clone(), .No);
    lowering.builder.write_variable(result, created_copy);
    lowering.jump(done);

    lowering.continue_in(ordinary);
    const created_ordinary = lowering.emit_call_expression(call, other_callee, arguments, .No);
    lowering.builder.write_variable(result, created_ordinary);
    lowering.jump(done);

    lowering.continue_in(done);
    return lowering.builder.read_variable(result);
}
