// Source: bun-v1.5.0 src/aot/lower/call/assignment_of_literals.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_types from "../../ir/types.cp";

pub const BuiltinId = builtin_id.BuiltinId;
pub const ECMAMode = ir_gen.ECMAMode;
pub const TypeTable = ir_types.TypeTable;
pub const ValueId = ir_ids.ValueId;
pub const ExprId = u32;
pub const PropId = u32;
pub const PropertyName = u64;

const MOST_VALUES_THAT_WAIT_IN_REGISTERS: usize = 8;

pub struct LiteralProperty { name: PropertyName, value: ValueId, source: ExprId }

pub union(enum) AssignSource {
    Literal: struct { expr: ExprId, properties: std.array_list.Managed(LiteralProperty) },
    MadeLiteral: struct { value: ValueId, names: std.array_list.Managed(PropertyName) },
    Value: ValueId,
    ~init() {
        switch (_) {
            .Literal *lit => lit.properties.deinit(),
            .MadeLiteral *made => made.names.deinit(),
            .Value => {}
        }
    }
}

pub struct AssignSourceList {
    items: std.array_list.Managed(AssignSource),
    ~init() {
        for (*item of _.items.items) item.~init();
        _.items.deinit();
    }
}

pub fn lower_assignment_of_literals(allocator: std.mem.Allocator, func: auto, call: ExprId, site: auto, is_tail: bool): (ValueId?)! {
    const hir = func.file.hir;
    let arguments = std.array_list.Managed(ExprId).init(allocator);
    defer arguments.deinit();
    for (arg of hir.ids(site.args)) {
        arguments.append(arg)?;
    }
    if (arguments.items.len == 0) return null;
    const target = arguments.items[0];
    const sources_exprs = arguments.items[1..];
    const target_is_literal = switch (hir.exprAt(hir.skip_type_assertions(target)).kind) {
        .Object => true,
        else => false,
    };
    if (target_is_literal) return null;
    for (arg of arguments.items) {
        switch (hir.exprAt(arg).kind) {
            .Spread => return null,
            else => {}
        }
    }
    let has_plain_source = false;
    for (source of sources_exprs) {
        if (is_literal_of_plain_names(func, source, std.math.maxInt(usize))) {
            has_plain_source = true;
            break;
        }
    }
    if (!has_plain_source) return null;

    func.emit_locked_builtin(BuiltinId.ObjectAssign);
    const is_object = makes_object(func, target) || is_variable_of_literal(func, target);
    const target_val = func.lower_expression(target);
    const sources = lower_sources_of_assignment(allocator, func, sources_exprs, std.math.maxInt(usize))?;
    const outer = func.builder.set_tail_position(false);
    func.set_position(func.file.call_position(site));
    const result = if (is_object) blk: {
        store_sources(func, target_val, sources.items.items, is_tail);
        break :blk target_val;
    } else store_sources_into_object(allocator, func, target_val, sources.items.items, is_tail)?;
    func.builder.set_tail_position(outer);
    func.set_position(hir.exprAt(call).pos);
    return func.claim_call_result(call, result);
}

pub fn lower_sources_of_assignment(allocator: std.mem.Allocator, func: auto, sources: []const ExprId, most_names: usize): AssignSourceList! {
    let out = std.array_list.Managed(AssignSource).init(allocator);
    errdefer {
        for (*item of out.items) item.~init();
        out.deinit();
    }
    for (source of sources) {
        if (props := find_properties_of_plain_names(func, source, most_names)) {
            const lowered = lower_source_literal(allocator, func, source, props)?;
            out.append(move lowered)?;
        } else {
            out.append(AssignSource{ Value: func.lower_expression(source) })?;
        }
    }
    return AssignSourceList{ items: move out };
}

pub fn make_sources(allocator: std.mem.Allocator, func: auto, sources: []const AssignSource): std.array_list.Managed(ValueId)! {
    let out = std.array_list.Managed(ValueId).init(allocator);
    errdefer out.deinit();
    for (source of sources) {
        const val = switch (source) {
            .Literal lit => blk: {
                const made = begin_literal_of(func, lit.expr, lit.properties.items);
                break :blk func.finish_object(made);
            },
            .MadeLiteral made => made.value,
            .Value v => v,
        };
        out.append(val)?;
    }
    return out;
}

fn makes_object(func: auto, expression: ExprId): bool {
    return switch (func.file.hir.exprAt(func.file.skip_type_syntax(expression)).kind) {
        .Object, .New => true,
        .Call number => {
            const site = func.file.hir.callAt(number);
            const no_chain = switch (site.chain) {
                .No => true,
                else => false,
            };
            return no_chain && func.file.find_locked_builtin(site.callee) == BuiltinId.ObjectCreate;
        }
        else => false,
    };
}

fn is_variable_of_literal(func: auto, target: ExprId): bool {
    const hir = func.file.hir;
    const bound = func.file.bound;
    const sym_opt = func.find_tested_local(target);
    if (sym_opt == null) return false;
    const symbol = sym_opt.?;
    const is_lexical = switch (bound.binding_kind(symbol)) {
        .Const, .Let => true,
        else => false,
    };
    if (!is_lexical || !bound.is_stable_binding(symbol) || bound.is_visible_to_eval(symbol)) {
        return false;
    }
    const init_val = switch (bound.binding_initializer(hir, symbol)) {
        .Expression expr => expr,
        else => return false,
    };
    const decl = switch (bound.parent_of_expr(init_val)) {
        .VarInit d => d,
        else => return false,
    };
    const is_plain_name = switch (hir.patAt(hir.varDeclAt(decl).pat).kind) {
        .Ident => true,
        else => false,
    };
    return is_plain_name && makes_object(func, init_val);
}

pub fn store_sources(func: auto, object: ValueId, sources: []const AssignSource, is_tail: bool) {
    const outer = func.builder.set_tail_position(is_tail);
    const assign_fn: BuiltinId? = BuiltinId.ObjectAssign;
    for (source of sources) {
        switch (source) {
            .Literal lit => {
                for (prop of lit.properties.items) {
                    func.emit_set_inside(object, prop.name, prop.value, ECMAMode.Strict, assign_fn);
                }
            }
            .MadeLiteral made => {
                for (name of made.names.items) {
                    const value = func.emit_get(made.value, name);
                    func.emit_set_inside(object, name, value, ECMAMode.Strict, assign_fn);
                }
            }
            .Value value => {
                const pair: [2]ValueId = [object, value];
                func.emit_builtin_call(BuiltinId.ObjectAssign, pair[0..2]);
            }
        }
    }
    func.builder.set_tail_position(outer);
}

pub fn store_sources_into_object(allocator: std.mem.Allocator, func: auto, target: ValueId, sources: []const AssignSource, is_tail: bool): ValueId! {
    const result = func.builder.create_variable(null);
    const done = func.create_block();
    const split = func.split_on_type(target, TypeTable.OBJECT);
    func.builder.switch_to(split.taken);
    store_sources(func, split.taken_value, sources, is_tail);
    func.builder.write_variable(result, split.taken_value);
    func.jump(done);

    func.builder.switch_to(split.not_taken);
    let written = std.array_list.Managed(ValueId).init(allocator);
    defer written.deinit();
    written.append(split.not_taken_value)?;
    let made_sources = make_sources(allocator, func, sources)?;
    defer made_sources.deinit();
    written.appendSlice(made_sources.items)?;
    const outer = func.builder.set_tail_position(is_tail);
    const made = func.emit_builtin_call(BuiltinId.ObjectAssign, written.items);
    func.builder.set_tail_position(outer);
    func.builder.write_variable(result, made);
    func.jump(done);

    func.continue_in(done);
    return func.builder.read_variable(result);
}

pub fn is_literal_of_plain_names(func: auto, source: ExprId, most_names: usize): bool {
    return find_properties_of_plain_names(func, source, most_names) != null;
}

pub struct PropSpan {
    start: PropId,
    len: u32,
}

fn find_properties_of_plain_names(func: auto, source: ExprId, most_names: usize): PropSpan? {
    const hir = func.file.hir;
    const properties = switch (hir.exprAt(hir.skip_type_assertions(source)).kind) {
        .Object props => props,
        else => return null,
    };
    if (properties.len > most_names) return null;
    let seen: [32]u32 = undefined;
    let seen_len: usize = 0;
    for (id of properties.iter()) {
        const property = hir.propAt(id);
        const name = switch (hir.runtime_property_key(id)) {
            .Name n => n,
            else => return null,
        };
        const is_init = switch (property.kind) {
            .Init, .Shorthand => true,
            else => false,
        };
        const key = func.file.name_key(name);
        if (!is_init || func.file.is_proto_atom(name) || func.file.find_element_index(key) != null) {
            return null;
        }
        let idx: usize = 0;
        while (idx < seen_len) : (idx += 1) {
            if (seen[idx] == name) return null;
        }
        if (seen_len < seen.len) {
            seen[seen_len] = name;
            seen_len += 1;
        }
    }
    return PropSpan{ start: properties.start, len: properties.len };
}

pub const ObjectBuilder = u64;

fn begin_literal_of(func: auto, literal: ExprId, properties: []const LiteralProperty): ObjectBuilder {
    const clean = func.file.hir.skip_type_assertions(literal);
    const layout = func.file.literal_layout(clean);
    let made = func.begin_object(layout);
    for (prop of properties) {
        func.add_property(*made, prop.name, prop.value, prop.source);
    }
    return made;
}

fn lower_source_literal(allocator: std.mem.Allocator, func: auto, literal: ExprId, properties: PropSpan): AssignSource! {
    const hir = func.file.hir;
    let values = std.array_list.Managed(LiteralProperty).init(allocator);
    errdefer values.deinit();
    let waiting: usize = 0;
    let made_opt: ObjectBuilder? = null;
    let offset: u32 = 0;
    while (offset < properties.len) : (offset += 1) {
        const id = properties.start + offset;
        const property = hir.propAt(id);
        const key = hir.runtime_property_key(id);
        func.set_position(property.pos);
        const name = func.lower_property_name(key);
        const given = func.name_under_property(property, key, name);
        const value = func.lower_named_evaluation(property.value, given);
        values.append(LiteralProperty{ name: name, value: value, source: property.value })?;
        if (made_opt != null) {
            func.add_property(*made_opt.?, name, value, property.value);
            continue;
        }
        if (!func.costs_no_word_while_it_waits(value)) {
            waiting += 1;
        }
        if (waiting > MOST_VALUES_THAT_WAIT_IN_REGISTERS) {
            made_opt = begin_literal_of(func, literal, values.items);
        }
    }
    if (made := made_opt) {
        let names = std.array_list.Managed(PropertyName).init(allocator);
        errdefer names.deinit();
        for (prop of values.items) {
            names.append(prop.name)?;
        }
        values.deinit();
        return AssignSource{ MadeLiteral: .{ value: func.finish_object(made), names: move names } };
    }
    return AssignSource{ Literal: .{ expr: literal, properties: move values } };
}
