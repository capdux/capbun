// Source: bun-v1.5.0 src/aot/lower/known_function.rs | Eco: decouple

import member_key from "./member/key.cp";

pub const FnId = u32;
pub const PropertyName = member_key.PropertyName;

pub fn emit_fast_path(lowering: auto, source: FnId) {
    const helpers = lowering.file.inputs.known_helpers;
    const known = helpers.function(lowering.file.file, source);
    if (known == null) return;
    const info = known.?;
    lowering.file.known_helpers_lowered.functions += 1;
    switch (info.shape) {
        .CreateBindingReusesDescriptor => {
            if (info.functions.len == 2) {
                emit_live_binding(lowering, source, info.functions[1]);
            }
        }
        .ExportStarBindsNamesTheTargetLacks => {
            lowering.emit_export_star_fast_path(source);
        }
        else => {}
    }
}

fn emit_live_binding(lowering: auto, source: FnId, getter: FnId) {
    const builtins_def = lowering.file.find_create_binding_builtins(
        source,
        .CreateBindingReusesDescriptor,
    );
    if (builtins_def == null) return;
    const pair = builtins_def.?;
    const builtins = pair.builtins;
    const definition = pair.definition;

    let expression: u32 = 0;
    switch (lowering.file.bound.fnAt(getter).owner) {
        .Expr e => expression = e,
        else => { return; },
    }
    let property: u32 = 0;
    switch (lowering.file.bound.parent_of_expr(expression)) {
        .Prop p => property = p,
        else => { return; },
    }
    let prop_atom: u32 = 0;
    switch (lowering.file.hir.runtime_property_key(property)) {
        .Name n => prop_atom = n,
        else => { return; },
    }
    const name = PropertyName{ Constant: lowering.file.name_key(prop_atom) };
    const p0_opt = lowering.file.find_parameter(source, 0);
    const p1_opt = lowering.file.find_parameter(source, 1);
    const p2_opt = lowering.file.find_parameter(source, 2);
    const p3_opt = lowering.file.find_parameter(source, 3);
    if (p0_opt == null || p1_opt == null || p2_opt == null || p3_opt == null) return;
    const p0 = p0_opt.?;
    const p1 = p1_opt.?;
    const p2 = p2_opt.?;
    const p3 = p3_opt.?;
    if (lowering.file.hir.fnAt(source).params.len != 4) return;

    const written_body = lowering.create_block();
    for (named of builtins) {
        lowering.guard_builtin_path(named, written_body);
    }
    lowering.set_position(lowering.file.hir.exprAt(definition).pos);
    const target = lowering.get_symbol_binding(p0.symbol, p0.name);
    const module_val = lowering.get_symbol_binding(p1.symbol, p1.name);
    const source_key = lowering.get_symbol_binding(p2.symbol, p2.name);
    const target_key = lowering.get_symbol_binding(p3.symbol, p3.name);
    const getter_val = lowering.lower_function_expression(getter, name);
    const is_defined = lowering.builder.try_define_live_binding(
        target,
        module_val,
        source_key,
        target_key,
        getter_val,
    );
    lowering.emit_guard(is_defined, written_body);
    lowering.emit_empty_return();
    lowering.continue_in(written_body);
}
