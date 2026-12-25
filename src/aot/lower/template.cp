// Source: bun-v1.5.0 src/aot/lower/template.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import ir_gen from "../ir/generated.cp";

pub const ValueId = ir_ids.ValueId;
pub const TemplateString = ir_gen.TemplateString;
pub const CallId = u32;
pub const ExprId = u32;
pub const Atom = u32;

pub fn lower_template_literal(
    allocator: std.mem.Allocator,
    lowering: auto,
    template: ExprId,
    known_empty: Atom,
): ValueId! {
    const hir = lowering.file.hir;
    let exprs_span = hir.empty_expr_span();
    switch (hir.exprAt(template).kind) {
        .Template tmpl => exprs_span = tmpl.exprs,
        else => unreachable,
    }
    const parts = hir.template_parts(template);
    let part_idx: usize = 0;
    let strings = std.array_list.Managed(ValueId).init(allocator);
    defer strings.deinit();
    for (substitution of hir.ids(exprs_span)) {
        if (part_idx < parts.len) {
            if (cooked := emit_cooked_string(lowering, parts[part_idx], known_empty)) {
                strings.append(cooked)?;
            }
            part_idx += 1;
        }
        const value = lowering.lower_expression(substitution);
        strings.append(lowering.builder.to_string(value))?;
    }
    if (part_idx < parts.len) {
        if (cooked := emit_cooked_string(lowering, parts[part_idx], known_empty)) {
            strings.append(cooked)?;
        }
    }
    if (strings.items.len == 1) {
        return strings.items[0];
    }
    lowering.set_position(hir.exprAt(template).pos);
    return lowering.builder.strcat(strings.items);
}

pub fn lower_tagged_template(
    allocator: std.mem.Allocator,
    lowering: auto,
    expression: ExprId,
    tagged: CallId,
    tail: auto,
    module_mod: auto,
    scope_slot_mod: auto,
): ValueId! {
    const hir = lowering.file.hir;
    const site = hir.callAt(tagged);
    const callee = lowering.lower_callee(site.callee, null, null);
    let arguments = std.array_list.Managed(ValueId).init(allocator);
    defer arguments.deinit();
    lowering.set_position(hir.exprAt(hir.template_of(tagged)).pos);
    const modules = lowering.file.inputs.modules;
    const object = if (modules.has_template_objects_of_each_run(lowering.file.file))
        get_template_object_of_run(allocator, lowering, expression, module_mod, scope_slot_mod)?
    else
        emit_template_object(allocator, lowering, expression)?;
    arguments.append(object)?;
    for (substitution of hir.ids(site.args)) {
        arguments.append(lowering.lower_expression(substitution))?;
    }
    return lowering.emit_call_expression_values(expression, callee, arguments.items, tail);
}

fn get_template_object_of_run(
    allocator: std.mem.Allocator,
    lowering: auto,
    expression: ExprId,
    module_mod: auto,
    scope_slot_mod: auto,
): ValueId! {
    const scope = module_mod.file_scope(lowering.file);
    const slot = scope_slot_mod.ScopeSlot{ TemplateObject: expression };
    const held = lowering.get_slot(scope, slot);
    const result = lowering.builder.create_variable(null);
    const first_use = lowering.create_block();
    const join = lowering.create_block();
    const present = lowering.branch_if_undefined(held, first_use);
    lowering.builder.write_variable(result, present);
    lowering.jump(join);
    lowering.continue_in(first_use);
    const made = emit_template_object(allocator, lowering, expression)?;
    lowering.set_slot(scope, slot, made);
    lowering.builder.write_variable(result, made);
    lowering.jump(join);
    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

fn emit_template_object(
    allocator: std.mem.Allocator,
    lowering: auto,
    expression: ExprId,
): ValueId! {
    const hir = lowering.file.hir;
    let tagged: CallId = 0;
    switch (hir.exprAt(expression).kind) {
        .TaggedTemplate t => tagged = t,
        else => unreachable,
    }
    const template = hir.template_of(tagged);
    const pos = hir.exprAt(template).pos;
    lowering.set_position(pos);
    const parts = hir.template_parts(template);
    std.debug.assert(parts.len > 0);
    let strings = std.array_list.Managed(TemplateString).init(allocator);
    defer strings.deinit();
    for (part of parts) {
        const cooked = if (c := part.cooked) lowering.file.intern_atom(c) else null;
        const raw = lowering.file.intern_atom(part.raw);
        strings.append(TemplateString{ cooked: cooked, raw: raw })?;
    }
    return lowering.builder.new_template_object_at_site(pos, strings.items);
}

fn emit_cooked_string(lowering: auto, part: auto, known_empty: Atom): ValueId? {
    const cooked = part.cooked;
    if (cooked == null) return null;
    const atom = cooked.?;
    if (atom == known_empty) return null;
    return lowering.builder.string(lowering.file.intern_atom(atom));
}
