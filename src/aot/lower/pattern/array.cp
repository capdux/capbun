// Source: bun-v1.5.0 src/aot/lower/pattern/array.rs | Eco: decouple

import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_builder from "../../ir/builder.cp";
import ir_types from "../../ir/types.cp";

pub const IteratorKind = ir_gen.IteratorKind;
pub const ValueId = ir_ids.ValueId;
pub const Edge = ir_builder.Edge;
pub const HandlerRole = ir_builder.HandlerRole;
pub const TypeTable = ir_types.TypeTable;

pub struct PatternShape { element_count: u32, has_rest: bool }
pub struct IteratorStep { done: ValueId, value: ValueId }

pub fn destructure_array(lowering: auto, node: auto, value: ValueId, apply_default: auto) {
    const elements = lowering.file.pattern_elements(node);
    const has_rest = elements.len > 0 && elements[elements.len - 1].is_rest;
    const rest_adjust: usize = if (has_rest) 1 else 0;
    const shape = PatternShape{
        element_count: @as(u32, @intCast(elements.len - rest_adjust)),
        has_rest: has_rest,
    };
    switch (node) {
        .Binding pattern => lowering.quote_pattern_if_next_fails(pattern),
        .Assignment pattern => lowering.quote_assigned_pattern_if_next_fails(pattern),
    }
    const iterator = lowering.emit_iterator_open(value, .Sync, shape);
    const position = lowering.position();
    lowering.destructured_position = null;
    lowering.begin_cleanup(HandlerRole{ IterationCleanup: iterator });
    let index: usize = 0;
    while (index < elements.len) : (index += 1) {
        const element = elements[index];
        const prepared = lowering.prepare_target(element.target);
        let read: ValueId = undefined;
        if (element.is_rest) {
            read = collect_rest(lowering, iterator, position, @as(u32, @intCast(index)));
        } else {
            const step = emit_pattern_step(lowering, iterator, position, @as(u32, @intCast(index)));
            if (lowering.file.node_shape(element.target) == .Hole) {
                continue;
            }
            read = step.value;
        }
        const defaulted = apply_default(lowering, read, element.default, element.target, .ArrayPattern);
        lowering.finish_target(element.target, prepared, defaulted);
    }
    lowering.end_cleanup_keeping_exception_iter(iterator, position, .Sync);
}

fn emit_pattern_step(lowering: auto, iterator: ValueId, position: u32, index: u32): IteratorStep {
    lowering.set_position(position);
    return lowering.emit_iterator_step(iterator, .Sync, index);
}

fn collect_rest(lowering: auto, iterator: ValueId, position: u32, index: u32): ValueId {
    lowering.set_position(position);
    const empty_vals: [0]ValueId = [];
    const array = lowering.builder.new_array(TypeTable.ANYTHING, empty_vals[0..0], empty_vals[0..0]);
    const header = lowering.create_block();
    const append = lowering.create_block();
    const exit = lowering.create_block();
    lowering.builder.declare_loop_header(header, empty_vals[0..0]);
    lowering.jump(header);
    lowering.builder.switch_to(header);
    lowering.builder.loop_hint();
    const step = emit_pattern_step(lowering, iterator, position, index);
    lowering.builder.branch(step.done, Edge.to(exit), Edge.to(append));
    lowering.continue_in(append);
    lowering.builder.append_element(array, step.value);
    lowering.jump(header);
    lowering.builder.seal(header);
    lowering.continue_in(exit);
    return array;
}
