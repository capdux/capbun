// Source: bun-v1.5.0 src/aot/lower/scope/dynamic.rs | Eco: decouple

import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";
import lexical_owners from "./lexical_owners.cp";

pub const ECMAMode = ir_gen.ECMAMode;
pub const RuntimeErrorKind = ir_gen.RuntimeErrorKind;
pub const BlockId = ir_ids.BlockId;
pub const ValueId = ir_ids.ValueId;
pub const PropertyKeyId = ir_keys.PropertyKeyId;
pub const TypeTable = ir_types.TypeTable;
pub const ScopeId = u32;
pub const ExprId = u32;
pub const PatId = u32;
pub const Atom = u32;
pub const Binding = u64;
pub const BindingRef = u64;
pub const LocalVariable = u32;

pub const SCOPE_NONE: ScopeId = std.math.maxInt(ScopeId);

pub enum BindingRead {
    Value,
    TypeOf,
}

pub struct DynamicBinding {
    holder: ValueId,
    with_base: ValueId,
}

pub union(enum) DynamicIdentifier {
    Name: DynamicBinding,
    MemberOf: ValueId,
}

struct DynamicUse {
    on_binding: BlockId,
    join: BlockId,
    result: LocalVariable,
}

struct DynamicStart {
    object: ValueId,
    dynamic: DynamicUse,
}

pub fn resolve_dynamic_identifier(
    allocator: std.mem.Allocator,
    func: auto,
    identifier: ExprId,
): (DynamicIdentifier?)! {
    const bound = func.file.bound;
    if (bound.dynamic_lookup_scope_expr(identifier) == null) return null;
    const container_opt = func.file.find_member_container(identifier);
    if (container_opt == null) {
        const name = func.file.identifier_name(identifier);
        const binding = bound.binding(identifier);
        const found = resolve_dynamic_name(allocator, func, identifier, binding, name, false)?;
        if (f := found) return DynamicIdentifier{ Name: f };
        return null;
    }
    const symbol = lexical_owners.find_container_binding(bound, func.scopes.innermost_scope(), container_opt.?);
    const binding = func.file.symbol_binding(symbol);
    const name = bound.symbol(symbol).name;
    const found = resolve_dynamic_name(allocator, func, identifier, binding, name, true)?;
    if (found == null) return null;
    const object = get_dynamic_target(func, binding, name, found.?.holder);
    return DynamicIdentifier{ MemberOf: object };
}

fn resolve_dynamic_name(
    allocator: std.mem.Allocator,
    func: auto,
    written: ExprId,
    binding: auto,
    name: Atom,
    asks_with_objects_alone: bool,
): (DynamicBinding?)! {
    const bound = func.file.bound;
    const start_opt = bound.dynamic_lookup_scope_expr(written);
    if (start_opt == null) return null;
    if (func.file.name_asked_of_scope_objects(func.file.queries.atom_bytes(name)) == null) {
        return null;
    }
    const declaring_scope = find_declaring_scope(func, binding);
    const search = lexical_owners.ScopeObjectSearch{
        start: start_opt.?,
        until: bound.dynamic_lookup_end(written, declaring_scope),
        declaring_scope: declaring_scope,
        pos: func.file.hir.exprAt(written).pos,
        asks_with_objects_alone: asks_with_objects_alone,
    };
    return search_scope_objects(allocator, func, search, name)?;
}

pub fn resolve_dynamic_pattern_name(
    allocator: std.mem.Allocator,
    func: auto,
    start: ScopeId,
    pattern: PatId,
    binding: auto,
    name: Atom,
): DynamicBinding! {
    const declaring_scope = find_declaring_scope(func, binding);
    const search = lexical_owners.ScopeObjectSearch{
        start: start,
        until: declaring_scope,
        declaring_scope: declaring_scope,
        pos: func.file.hir.patAt(pattern).pos,
        asks_with_objects_alone: false,
    };
    return search_scope_objects(allocator, func, search, name);
}

fn find_declaring_scope(func: auto, binding: auto): ScopeId {
    const bound = func.file.bound;
    return switch (func.file.normalize_binding(binding)) {
        .Symbol symbol => bound.symbol_scope(symbol),
        .Arguments unit => bound.top_scope(func.file.hir, unit),
        .Free, .CommonJs => SCOPE_NONE,
    };
}

fn scope_object_key(func: auto, name: Atom): PropertyKeyId {
    const written = func.file.queries.atom_bytes(name);
    if (asked := func.file.name_asked_of_scope_objects(written)) {
        if (asked.len != written.len) {
            const interned = func.file.intern_bytes(asked);
            return func.file.text_key(interned);
        }
    }
    return func.file.name_key(name);
}

fn search_scope_objects(
    allocator: std.mem.Allocator,
    func: auto,
    search: lexical_owners.ScopeObjectSearch,
    name: Atom,
): DynamicBinding! {
    const key = scope_object_key(func, name);
    const holder = func.builder.create_variable(null);
    const with_base = func.builder.create_variable(null);
    const found = func.create_block();
    let objects = std.array_list.Managed(BindingRef).init(allocator);
    defer objects.deinit();
    func.file.collect_scope_objects(search, *objects)?;

    const missing = func.builder.emit_undefined();
    for (stored of objects.items) {
        const is_with = func.file.is_with_object_ref(stored);
        const next = func.create_block();
        if (!is_with) {
            const mark = func.file.ensure_evaluation_mark(func.file.file);
            const has_evaluated = func.builder.get_module_variable(mark);
            const search_blk = func.create_block();
            func.builder.branch_blocks(has_evaluated, search_blk, next);
            func.continue_in(search_blk);
        }
        const object = func.get_stored(stored);
        const has_binding = func.builder.scope_has_binding(object, key);
        const hit = func.create_block();
        func.builder.branch_blocks(has_binding, hit, next);
        func.continue_in(hit);
        func.builder.write_variable(holder, object);
        const base = if (is_with) object else func.builder.emit_undefined();
        func.builder.write_variable(with_base, base);
        func.jump(found);
        func.continue_in(next);
    }
    func.builder.write_variable(holder, missing);
    func.builder.write_variable(with_base, missing);
    func.jump(found);
    func.continue_in(found);
    return DynamicBinding{
        holder: func.builder.read_variable(holder),
        with_base: func.builder.read_variable(with_base),
    };
}

pub fn get_dynamic_value(func: auto, identifier: ExprId, holder: ValueId, read: BindingRead): ValueId {
    const name = func.file.identifier_name(identifier);
    const dynamic = emit_object_path_get(func, name, holder, read);
    let value = func.read_binding(func.file.bound.binding(identifier), name, read);
    if (resolved := func.file.builtins.of_expr(identifier)) {
        switch (resolved) {
            .DynamicGlobal path => {
                if (path.is_constant_unless_written_or_stronger()) {
                    value = func.expect_builtin(value, path.id);
                }
            }
            .Builtin, .Intrinsic => {}
        }
    }
    return finish_binding_path(func, dynamic, value);
}

pub fn get_dynamic_target(func: auto, binding: auto, name: Atom, holder: ValueId): ValueId {
    const dynamic = emit_object_path_get(func, name, holder, BindingRead.Value);
    const value = func.read_binding(binding, name, BindingRead.Value);
    return finish_binding_path(func, dynamic, value);
}

pub fn store_dynamic_binding(func: auto, binding: auto, name: Atom, holder: ValueId, value: ValueId) {
    const started = begin_dynamic_use(func, holder);
    const key = scope_object_key(func, name);
    const still_has_name = func.builder.prop_has(started.object, key);
    if (func.mode() == ECMAMode.Strict) {
        throw_where_name_is_lost(func, still_has_name, name);
    }
    func.emit_set(started.object, func.file.constant_property_name(key), value);
    finish_object_path(func, started.dynamic, value);
    func.store_binding(binding, name, value, null, true);
    * = finish_binding_path(func, started.dynamic, value);
}

pub fn delete_identifier(allocator: std.mem.Allocator, func: auto, identifier: ExprId): ValueId! {
    const name = func.file.identifier_name(identifier);
    const binding = func.file.bound.binding(identifier);
    const resolved_opt = resolve_dynamic_identifier(allocator, func, identifier)?;
    if (resolved_opt == null) {
        return func.delete_binding(binding, name);
    }
    const found = switch (resolved_opt.?) {
        .Name dyn_binding => dyn_binding,
        .MemberOf object => {
            const key = func.file.name_key(name);
            return func.emit_delete(object, func.file.constant_property_name(key));
        }
    };
    const started = begin_dynamic_use(func, found.holder);
    const key = scope_object_key(func, name);
    const deleted_obj = func.builder.prop_delete(started.object, key, ECMAMode.Sloppy, false);
    finish_object_path(func, started.dynamic, deleted_obj);
    const deleted_bind = func.delete_binding(binding, name);
    return finish_binding_path(func, started.dynamic, deleted_bind);
}

fn begin_dynamic_use(func: auto, holder: ValueId): DynamicStart {
    const result = func.builder.create_variable(null);
    const join = func.create_block();
    const split = func.split_on_type(holder, TypeTable.OBJECT);
    func.builder.switch_to(split.taken);
    return DynamicStart{
        object: split.taken_value,
        dynamic: DynamicUse{
            on_binding: split.not_taken,
            join: join,
            result: result,
        },
    };
}

fn throw_where_name_is_lost(func: auto, still_has_name: ValueId, name: Atom) {
    const kept = func.create_block();
    const lost = func.create_block();
    func.builder.branch_blocks(still_has_name, kept, lost);
    func.continue_in(lost);
    func.emit_free_binding_error(RuntimeErrorKind.UnresolvableReference, name);
    func.continue_in(kept);
}

fn emit_object_path_get(func: auto, name: Atom, holder: ValueId, read: BindingRead): DynamicUse {
    const started = begin_dynamic_use(func, holder);
    const key = scope_object_key(func, name);
    if (func.mode() == ECMAMode.Strict && read == BindingRead.Value) {
        const still_has_name = func.builder.prop_has(started.object, key);
        throw_where_name_is_lost(func, still_has_name, name);
    }
    const found = func.emit_get(started.object, func.file.constant_property_name(key));
    finish_object_path(func, started.dynamic, found);
    return started.dynamic;
}

fn finish_object_path(func: auto, dynamic: DynamicUse, value: ValueId) {
    func.builder.write_variable(dynamic.result, value);
    func.jump(dynamic.join);
    func.builder.switch_to(dynamic.on_binding);
}

fn finish_binding_path(func: auto, dynamic: DynamicUse, value: ValueId): ValueId {
    func.builder.write_variable(dynamic.result, value);
    func.jump(dynamic.join);
    func.continue_in(dynamic.join);
    return func.builder.read_variable(dynamic.result);
}
