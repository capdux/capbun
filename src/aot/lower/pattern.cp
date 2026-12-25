// Source: bun-v1.5.0 src/aot/lower/pattern.rs | Eco: decouple

pub import array from "./pattern/array.cp";
pub import object from "./pattern/object.cp";
pub import view from "./pattern/view.cp";

import ir_ids from "../ir/ids.cp";
import member_key from "./member/key.cp";
import member_ref from "./member/reference.cp";

pub const ValueId = ir_ids.ValueId;
pub const KeyConversion = member_key.KeyConversion;
pub const Reference = member_ref.Reference;
pub const ExprId = u32;
pub const PatId = u32;

pub const NodeShape = view.NodeShape;
pub const PatternNode = view.PatternNode;
pub const DefaultHolder = view.DefaultHolder;

pub fn bind_pattern(lowering: auto, pattern: PatId, value: ValueId, source: ExprId?) {
    destructure_source(lowering, PatternNode{ Binding: pattern }, value, source);
}

pub fn bind_parameter_pattern(lowering: auto, pattern: PatId, value: ValueId) {
    destructure(lowering, PatternNode{ Binding: pattern }, value, null);
}

pub fn assign_pattern(lowering: auto, target: ExprId, value: ValueId, source: ExprId?) {
    destructure_source(lowering, PatternNode{ Assignment: target }, value, source);
}

fn destructure_source(lowering: auto, node: PatternNode, value: ValueId, source: ExprId?) {
    const position = if (src := source) lowering.file.destructured_position(src) else null;
    const outer = lowering.destructured_position;
    lowering.destructured_position = position;
    destructure(lowering, node, value, source);
    lowering.destructured_position = outer;
}

pub fn report_destructuring_after(lowering: auto, expression: ExprId) {
    const position = lowering.file.destructured_position(expression);
    if (position != null) {
        lowering.destructured_position = position;
    }
}

pub fn destructure(lowering: auto, node: PatternNode, value: ValueId, source: ExprId?) {
    switch (view.node_shape(lowering.file, node)) {
        .Hole => {}
        .Leaf => {
            const position = view.node_position(lowering.file, node);
            lowering.set_position(position);
            switch (node) {
                .Binding pattern => {
                    const bound_val = lowering.state_int32_of_binding(pattern, value);
                    lowering.initialize_pattern_name(pattern, bound_val, source);
                }
                .Assignment target => {
                    const reference = lowering.lower_reference(target, KeyConversion.AtAccess);
                    lowering.set_position(position);
                    lowering.put_reference(reference, value, source);
                }
            }
        }
        .Object => {
            let module_opt = if (src := source) lowering.file.find_destructured_module(src) else null;
            if (module_opt == null) {
                switch (node) {
                    .Binding pattern => {
                        module_opt = lowering.file.inputs.modules.module_of_pattern(
                            lowering.file.file,
                            pattern,
                        );
                    }
                    .Assignment => {}
                }
            }
            if (module_id := module_opt) {
                if (enter_pattern(lowering, node)) {
                    lowering.destructure_exports(node, module_id);
                    lowering.leave_nesting();
                }
            } else if (enter_pattern(lowering, node)) {
                lowering.destructure_object(node, value);
                lowering.leave_nesting();
            }
        }
        .Array => {
            if (enter_pattern(lowering, node)) {
                array.destructure_array(lowering, node, value);
                lowering.leave_nesting();
            }
        }
    }
}

fn enter_pattern(lowering: auto, node: PatternNode): bool {
    const position = view.node_position(lowering.file, node);
    lowering.set_position(position);
    return lowering.enter_nesting(position);
}

pub fn prepare_target(lowering: auto, target: PatternNode): Reference? {
    let expression: ExprId = 0;
    switch (target) {
        .Assignment expr => expression = expr,
        .Binding => return null,
    }
    return switch (lowering.file.classify_assignment_target(expression)) {
        .Expression => lowering.lower_reference(expression, KeyConversion.AtAccess),
        else => null,
    };
}

pub fn finish_target(
    lowering: auto,
    target: PatternNode,
    prepared: Reference?,
    value: ValueId,
) {
    if (reference := prepared) {
        const position = view.node_position(lowering.file, target);
        lowering.set_position(position);
        lowering.put_reference(reference, value, null);
    } else {
        destructure(lowering, target, value, null);
    }
}

pub fn apply_default(
    lowering: auto,
    value: ValueId,
    default: ExprId,
    target: PatternNode,
    holder: DefaultHolder,
): ValueId {
    return apply_default_with(lowering, value, default, target, holder, default_binding_convert);
}

fn default_binding_convert(lowering: auto, value: ValueId, target: PatternNode, default: ExprId): ValueId {
    let pattern: PatId = 0;
    switch (target) {
        .Binding pat => pattern = pat,
        .Assignment => return value,
    }
    if (!view.has_annotated_root(lowering.file, target)) return value;
    const position = lowering.file.create_binding_default_position(pattern);
    return lowering.convert_initializer(value, position, default);
}

pub fn apply_default_with(
    lowering: auto,
    value: ValueId,
    default: ExprId,
    target: PatternNode,
    holder: DefaultHolder,
    convert_fn: auto,
): ValueId {
    if (default == view.EXPR_NONE) return value;
    const result = lowering.builder.create_variable(null);
    const use_default = lowering.create_block();
    const join = lowering.create_block();
    const present = lowering.branch_if_undefined(value, use_default);
    lowering.builder.write_variable(result, present);
    lowering.jump(join);
    lowering.continue_in(use_default);

    let name_opt: view.DefaultFnName? = null;
    if (view.node_shape(lowering.file, target) == .Leaf) {
        name_opt = view.default_function_name(lowering.file, target, default, holder);
    }
    let default_value: ValueId = undefined;
    if (name_info := name_opt) {
        const name = lowering.file.name_given_by_binding(name_info.binding, name_info.name);
        default_value = lowering.lower_named_evaluation(default, name);
    } else {
        default_value = lowering.lower_expression(default);
    }
    report_destructuring_after(lowering, default);
    default_value = convert_fn(lowering, default_value, target, default);
    lowering.builder.write_variable(result, default_value);
    lowering.jump(join);
    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

pub fn offset_of_text(source: []const u8, needle: []const u8): u32? {
    if (needle.len == 0) return 0;
    if (needle.len > source.len) return null;
    let i: usize = 0;
    const limit = source.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (std.mem.eql(u8, source[i .. i + needle.len], needle)) {
            return @as(u32, @intCast(i));
        }
    }
    return null;
}

pub fn collect_prop_set_positions(
    allocator: std.mem.Allocator,
    fragment: auto,
    prop_set_opcode: auto,
): std.array_list.Managed(u32)! {
    let reported = std.array_list.Managed(u32).init(allocator);
    errdefer reported.deinit();
    for (entry of fragment.functions.iter()) {
        for (block of entry.function.body.blocks()) {
            for (val of block.values()) {
                if (val.opcode == prop_set_opcode) {
                    if (pos := val.position) {
                        reported.append(pos)?;
                    }
                }
            }
        }
    }
    return reported;
}
