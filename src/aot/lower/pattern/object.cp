// Source: bun-v1.5.0 src/aot/lower/pattern/object.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const RuntimeErrorKind = ir_gen.RuntimeErrorKind;
pub const LayoutId = ir_ids.LayoutId;
pub const ValueId = ir_ids.ValueId;
pub const ExprId = u32;
pub const PatId = u32;

fn check_destructured_value(
    lowering: auto,
    properties: auto,
    value: ValueId,
): ValueId {
    const error_name_atom = lowering.file.nullish_error_name(properties);
    const error_name = if (n := error_name_atom) lowering.file.intern_atom(n) else null;
    const nullish = lowering.create_block();
    const object = lowering.branch_if_nullish(value, nullish);
    const resume_block = lowering.builder.current_block();
    lowering.continue_in(nullish);
    const position = lowering.position();
    const destr_pos = lowering.destructured_position ?? position;
    lowering.set_position(destr_pos);
    lowering.emit_throw_runtime_error(RuntimeErrorKind.NotDestructurable, error_name);
    lowering.set_position(position);
    lowering.builder.switch_to(resume_block);
    return object;
}

/// `source` stands for a module, and the pattern reads names from it. A variable that holds the module may hold nothing yet.
pub fn lower_destructured_module(
    lowering: auto,
    pattern: PatId,
    source: ExprId,
): ValueId {
    const root = lowering.file.skip_type_syntax(source);
    if (lowering.file.hir.exprAt(root).kind != .Ident) {
        return lowering.lower_expression(source);
    }
    const holder_opt = lowering.lower_root(root);
    if (holder_opt == null) {
        return lowering.builder.@"undefined"();
    }
    const holder = holder_opt.?;
    const properties = lowering.file.pattern_properties(.{ Binding: pattern });
    const position = lowering.file.destructured_position(source);
    const outer = lowering.destructured_position;
    lowering.destructured_position = position;
    lowering.set_position(lowering.file.hir.patAt(pattern).pos);
    const value = check_destructured_value(lowering, properties, holder.value);
    lowering.destructured_position = outer;
    return value;
}

pub fn destructure_object(
    allocator: std.mem.Allocator,
    lowering: auto,
    node: auto,
    value: ValueId,
)! {
    const properties = lowering.file.pattern_properties(node);
    const object = check_destructured_value(lowering, properties, value);
    let has_rest = false;
    for (property of properties) {
        if (property.is_rest) {
            has_rest = true;
            break;
        }
    }
    let read_names = std.array_list.Managed(@TypeOf(lowering.make_constant_property_name(0))).init(allocator);
    defer read_names.deinit();

    for (property of properties) {
        lowering.set_position(property.position);
        if (property.is_rest) {
            const prepared = lowering.prepare_target(property.target);
            const position = lowering.file.node_position(node);
            lowering.set_position(position);
            const layout = find_rest_layout(lowering, property.target);
            const copy = lowering.emit_object_rest(object, read_names.items, layout);
            lowering.finish_target(property.target, prepared, copy);
            continue;
        }
        const name = switch (property.key) {
            .Computed key => blk: {
                const computed = lowering.lower_computed_name_read_by_pattern(key);
                lowering.report_destructuring_after(key);
                break :blk computed;
            },
            .None, .Name, .Private => blk: {
                const prop_name = lowering.file.property_name(property) ?? continue;
                break :blk lowering.make_constant_property_name(lowering.file.name_key(prop_name));
            },
        };
        const prepared = lowering.prepare_target(property.target);
        lowering.set_position(property.position);
        const read_val = if (builtin := find_locked_builtin_bound_by(lowering, property.target))
            lowering.emit_locked_builtin(builtin)
        else
            lowering.emit_get(object, name);
        const applied = lowering.apply_pattern_default(read_val, property.default, property.target, .ObjectPattern);
        lowering.finish_target(property.target, prepared, applied);
        if (has_rest) {
            read_names.append(name)?;
        }
    }
}

fn find_locked_builtin_bound_by(lowering: auto, target: auto): BuiltinId? {
    const name = switch (target) {
        .Binding pat => pat,
        else => return null,
    };
    if (lowering.file.hir.patAt(name).kind != .Ident) {
        return null;
    }
    const symbol = switch (lowering.file.bound.initialized_binding(name)) {
        .Symbol s => s,
        else => return null,
    };
    const resolved = lowering.file.builtins.of_name_in_pattern(symbol) ?? return null;
    return resolved.locked_builtin();
}

pub fn destructure_exports(lowering: auto, node: auto, module: auto) {
    const properties = lowering.file.pattern_properties(node);
    for (property of properties) {
        std.debug.assert(!property.is_rest);
        lowering.set_position(property.position);
        const name_opt = lowering.file.property_name(property);
        if (name_opt == null) {
            std.debug.assert(false);
            continue;
        }
        const name = name_opt.?;
        const prepared = lowering.prepare_target(property.target);
        lowering.set_position(property.position);
        const read_val = lowering.read_named_export(module, name) ?? lowering.builder.@"undefined"();
        const applied = lowering.apply_pattern_default(read_val, property.default, property.target, .ObjectPattern);
        lowering.finish_target(property.target, prepared, applied);
    }
}

fn find_rest_layout(lowering: auto, target: auto): LayoutId? {
    const ty = switch (target) {
        .Binding pattern => lowering.file.queries.binding_type(pattern) catch return null,
        .Assignment assign_target => blk: {
            const assigned = lowering.file.queries.expression_type(assign_target) catch return null;
            break :blk lowering.file.queries.without_nullish(assigned) catch return null;
        },
    };
    return lowering.file.object_type_layout(ty);
}
