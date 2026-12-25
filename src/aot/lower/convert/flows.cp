// Source: bun-v1.5.0 src/aot/lower/convert/flows.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import flow_members from "./flows/members.cp";
import flow_parts from "./flows/parts.cp";
import edges_mod from "./edges.cp";

pub const FunctionId = ir_ids.FunctionId;
pub const TypeId = ir_ids.TypeId;
pub const CheckerTypeId = u32;
pub const ExprId = u32;

pub struct FlowTarget {
    ty: CheckerTypeId,
    mapped: TypeId,
    names_layouts: bool,
    names_function_types: bool,
}

pub struct FlowKey {
    source: CheckerTypeId,
    target: CheckerTypeId,

    fn eql(other: FlowKey): bool {
        return _.source == other.source && _.target == other.target;
    }
}

pub struct FlowEntry {
    key: FlowKey,
    levels: u8,
}

pub struct RecordedFlows {
    entries: std.array_list.Managed(FlowEntry),

    static fn init(allocator: std.mem.Allocator): RecordedFlows {
        return RecordedFlows{
            entries: std.array_list.Managed(FlowEntry).init(allocator),
        };
    }

    ~init() {
        _.entries.deinit();
    }

    fn covers(flow: FlowKey, levels: u8): bool {
        for (entry of _.entries.items) {
            if (entry.key.eql(flow)) {
                return entry.levels > levels;
            }
        }
        return false;
    }

    fn note(*_, flow: FlowKey, levels: u8)! {
        const next_level: u8 = levels + 1;
        for (*entry of _.entries.items) {
            if (entry.key.eql(flow)) {
                if (next_level > entry.levels) {
                    entry.levels = next_level;
                }
                return;
            }
        }
        _.entries.append(FlowEntry{ key: flow, levels: next_level })?;
    }
}

pub struct TypeArgumentPair {
    parameter: CheckerTypeId,
    argument: CheckerTypeId,
}

fn contains_checker_type(list: []const CheckerTypeId, needle: CheckerTypeId): bool {
    for (item of list) {
        if (item == needle) return true;
    }
    return false;
}

fn contains_function_id(list: []const FunctionId, needle: FunctionId): bool {
    for (item of list) {
        if (item.raw == needle.raw) return true;
    }
    return false;
}

pub fn may_name_family(ty_ref: auto): bool {
    return !(ty_ref.layouts.len == 0 && ty_ref.functions.len == 0 && ty_ref.classes.len == 0);
}

pub fn find_flow_target(file: auto, ty: CheckerTypeId): FlowTarget? {
    const mapped = file.map_type_at(ty).ty;
    const types = file.fragment.types;
    const named = types.get(mapped);
    const target = FlowTarget{
        ty: ty,
        mapped: mapped,
        names_layouts: named.layouts.len != 0,
        names_function_types: named.functions.len != 0,
    };
    if (target.names_layouts || target.names_function_types) {
        return target;
    }
    for (part of named.classes) {
        for (held of part.contents) {
            if (may_name_family(types.get(held))) {
                return target;
            }
        }
    }
    return null;
}

pub fn collect_function_types(
    allocator: std.mem.Allocator,
    file: auto,
    ty: CheckerTypeId,
): std.array_list.Managed(FunctionId)! {
    let function_types = std.array_list.Managed(FunctionId).init(allocator);
    errdefer function_types.deinit();
    let opened = std.array_list.Managed(CheckerTypeId).init(allocator);
    defer opened.deinit();
    let pending = std.array_list.Managed(CheckerTypeId).init(allocator);
    defer pending.deinit();
    pending.append(ty)?;

    while (pending.items.len > 0) {
        const current = pending.pop().?;
        const shape = file.queries.type_shape(current) catch continue;
        switch (shape.kind) {
            .Union members => {
                if (!contains_checker_type(opened.items, current)) {
                    opened.append(current)?;
                    pending.appendSlice(members)?;
                }
            }
            .TypeVariable tv => {
                if (constraint := tv.constraint) {
                    if (!contains_checker_type(opened.items, current)) {
                        opened.append(current)?;
                        pending.append(constraint)?;
                    }
                }
            }
            .Function signatures => {
                if (fn_ty := file.find_function_type(signatures.declared)) {
                    function_types.append(fn_ty)?;
                }
            }
            .ClassConstructor cls => {
                function_types.append(file.find_class_function_type(cls))?;
            }
            else => {}
        }
    }
    return function_types;
}

fn record_function_type_edges(
    allocator: std.mem.Allocator,
    file: auto,
    source: CheckerTypeId,
    target: CheckerTypeId,
)! {
    let targets = collect_function_types(allocator, file, target)?;
    defer targets.deinit();
    let sources = collect_function_types(allocator, file, source)?;
    defer sources.deinit();
    for (fn_type of sources.items) {
        if (contains_function_id(targets.items, fn_type)) {
            continue;
        }
        for (target_fn of targets.items) {
            file.fragment.add_function_type_edge(fn_type, target_fn);
        }
    }
}

fn record_value_flow(
    allocator: std.mem.Allocator,
    file: auto,
    source: CheckerTypeId,
    target: FlowTarget,
)! {
    if (!target.names_layouts && !target.names_function_types) {
        return;
    }
    if (!target.names_function_types && edges_mod.find_function_shape(file, source) != null) {
        return;
    }
    const mapped = file.map_type_at(source).ty;
    const named = file.fragment.types.get(mapped);
    const brings_layouts = target.names_layouts && named.layouts.len != 0;
    const brings_functions = target.names_function_types && named.functions.len != 0;
    if (target.names_layouts && named.flags.contains_any_object()) {
        file.note_layouts_of_objects(target.mapped);
    }
    if (brings_layouts && !flows_into_container(file, source, target.ty)) {
        flow_members.record_layout_flow(file, source, mapped, target);
    }
    if (brings_functions) {
        record_function_type_edges(allocator, file, source, target.ty)?;
    }
}

fn begins_following_parts(
    file: auto,
    source: CheckerTypeId,
    target: CheckerTypeId,
    levels: u8,
): bool {
    const prev = file.types.conversions.followed_parts_level(source, target);
    const goes_further = prev < levels;
    if (levels > prev) {
        file.types.conversions.set_followed_parts_level(source, target, levels);
    }
    return goes_further;
}

pub fn record_flow_at(
    allocator: std.mem.Allocator,
    file: auto,
    source: CheckerTypeId,
    target: FlowTarget,
    levels: u8,
    flows_self: auto,
)! {
    if (source == target.ty) {
        return;
    }
    const flow = FlowKey{ source: source, target: target.ty };
    if (file.types.conversions.recorded_flows.covers(flow, levels)) {
        return;
    }
    const unstable_answers = file.queries.count_unstable_answers();
    record_value_flow(allocator, file, source, target)?;
    if (levels > 0 && begins_following_parts(file, source, target.ty, levels)) {
        flow_parts.record_flows_of_parts(file, source, target.ty, levels - 1, flows_self);
    }
    if (file.queries.count_unstable_answers() == unstable_answers) {
        file.types.conversions.recorded_flows.note(flow, levels)?;
    }
}

fn is_container(file: auto, ty: CheckerTypeId): bool {
    const shape = file.queries.type_shape(ty) catch return false;
    return switch (shape.kind) {
        .Array, .Builtin => true,
        else => false,
    };
}

pub fn record_type_flow(
    allocator: std.mem.Allocator,
    file: auto,
    source: CheckerTypeId,
    target: CheckerTypeId,
    flows_self: auto,
)! {
    if (flow_target := find_flow_target(file, target)) {
        record_flow_at(
            allocator,
            file,
            source,
            flow_target,
            flow_parts.LEVELS_BELOW_FLOW,
            flows_self,
        )?;
    }
}

pub fn record_flow_into_written_type(
    allocator: std.mem.Allocator,
    file: auto,
    source: ExprId,
    written: CheckerTypeId,
    flows_self: auto,
)! {
    if (find_flow_target(file, written) == null) {
        return;
    }
    if (source_ty := file.queries.expression_type(source) catch null) {
        record_type_flow(allocator, file, source_ty, written, flows_self)?;
    }
}

pub fn record_type_arguments(
    allocator: std.mem.Allocator,
    file: auto,
    pairs: []const TypeArgumentPair,
    flows_self: auto,
)! {
    for (pair of pairs) {
        const bound_opt = flow_parts.find_value_type(allocator, file, pair.parameter)?;
        if (bound := bound_opt) {
            record_type_flow(allocator, file, pair.argument, bound, flows_self)?;
        }
    }
}

pub fn record_heritage_flow(
    allocator: std.mem.Allocator,
    file: auto,
    instance: CheckerTypeId,
    inherited: CheckerTypeId,
    flows_self: auto,
)! {
    record_type_flow(allocator, file, instance, inherited, flows_self)?;
    record_base_class_flow(file, instance, inherited, flows_self);
}

pub fn record_base_class_flow(
    file: auto,
    instance: CheckerTypeId,
    base: CheckerTypeId,
    flows_self: auto,
) {
    if (begins_following_parts(file, instance, base, 1)) {
        flow_parts.record_member_flows(file, instance, base, flows_self);
    }
}

pub fn flows_into_container(
    file: auto,
    source: CheckerTypeId,
    target: CheckerTypeId,
): bool {
    const source_shape = file.queries.type_shape(source) catch return false;
    const target_shape = file.queries.type_shape(target) catch return false;
    const members = switch (target_shape.kind) {
        .Union m => m,
        else => return false,
    };
    if (!source_shape.has_members()) {
        return false;
    }
    for (member of members) {
        if (is_container(file, member)) {
            const assignable = file.queries.is_assignable(source, member) catch false;
            if (assignable) {
                return true;
            }
        }
    }
    return false;
}
