// Source: bun-v1.5.0 src/aot/lower/data.rs | Eco: decouple

pub import values from "./data/values.cp";
import builtins_id from "../builtins/id.cp";
import ir_ids from "../ir/ids.cp";
import ir_gen from "../ir/generated.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const DataId = ir_ids.DataId;
pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const ValueId = ir_ids.ValueId;
pub const Data = ir_gen.Data;
pub const DataNode = ir_gen.DataNode;
pub const LimitId = ir_gen.LimitId;

pub const EnumId = u32;
pub const ExprId = u32;
pub const Atom = u32;

pub struct DataState {
    records: std.AutoHashMap(ExprId, DataId),
    enums: std.AutoHashMap(EnumId, DataId),

    static fn init(allocator: std.mem.Allocator): DataState {
        return DataState{ records: std.AutoHashMap(ExprId, DataId).init(allocator), enums: std.AutoHashMap(EnumId, DataId).init(allocator) };
    }

    ~init() { _.records.deinit(); _.enums.deinit(); }
}

pub fn lower_decided_data(allocator: std.mem.Allocator, lowering: auto, expression: ExprId): ValueId! {
    if (existing := lowering.file.modules.data.records.get(expression)) return lowering.builder.data(existing);
    let root: DataNode = undefined;
    switch (lowering.file.decisions().decision(expression)) {
        .Data val => root = values.create_node(lowering.file, values.Part{ Value: val }),
        .DeferredData => {
            if (node := lowering.file.create_deferred_node()) { root = node; } else return emit_refusal_of_unbundled_page(allocator, lowering);
        }
        else => {
            std.debug.assert(lowering.file.decisions().is_data_literal(expression));
            root = values.create_node(lowering.file, values.Part{ Expression: expression });
        }
    }
    lowering.convert_int32_members(expression);
    const data_id = add_record(allocator, lowering.file, expression, root)?;
    return lowering.builder.data(data_id);
}

pub fn lower_data_member(
    allocator: std.mem.Allocator,
    lowering: auto,
    access: ExprId,
    known_objects_mod: auto,
): (ValueId?)! {
    const file = lowering.file;
    const members = known_objects_mod.KnownObjects.init(
        file.queries.files(),
        file.inputs.modules,
        file.modules.known_member_values,
    );
    const found = members.find_data_member(file.file, access);
    if (found == null) return null;
    const pair = found.?;
    const left_out = file.inputs.library_functions.left_out_declarations();
    if (!left_out.is_object_never_handed_on(pair.object.file, pair.object.id)) {
        return null;
    }
    let data_id: DataId = undefined;
    if (existing := file.modules.data.records.get(access)) {
        data_id = existing;
    } else {
        const root = values.create_node(file, values.Part{ Value: pair.value });
        data_id = add_record(allocator, file, access, root)?;
    }
    return lowering.builder.data(data_id);
}

pub fn lower_data_of_object(
    allocator: std.mem.Allocator,
    lowering: auto,
    literal: ExprId,
    layout: LayoutId,
    entries: auto,
): ValueId! {
    if (existing := lowering.file.modules.data.records.get(literal)) {
        return lowering.builder.data(existing);
    }
    const root = values.create_object_node(lowering.file, layout, entries);
    const data_id = add_record(allocator, lowering.file, literal, root)?;
    return lowering.builder.data(data_id);
}

pub fn lower_data_of_enum(
    lowering: auto,
    declaration: EnumId,
    names: auto,
    entries: auto,
): ValueId! {
    if (existing := lowering.file.modules.data.enums.get(declaration)) {
        return lowering.builder.data(existing);
    }
    const layout = lowering.file.untyped_layout(names);
    const root = values.create_object_node(lowering.file, layout, entries);
    const data_id = lowering.file.fragment.add_data(Data{ root: root, module: lowering.file.module_id() });
    lowering.file.modules.data.enums.put(declaration, data_id)?;
    return lowering.builder.data(data_id);
}

fn emit_refusal_of_unbundled_page(allocator: std.mem.Allocator, lowering: auto): ValueId! {
    const path = lowering.file.inputs.sources.diagnostic_path(lowering.file.file);
    let msg = std.array_list.Managed(u8).init(allocator);
    defer msg.deinit();
    msg.appendSlice("Cannot load '")?;
    msg.appendSlice(std.fs.path.basename(path))?;
    msg.appendSlice("': the page isn't bundled into this executable, because no import or require() names it")?;
    const message = lowering.emit_text(msg.items);
    const ctor = lowering.emit_builtin_itself(BuiltinId.Error);
    const args: [1]ValueId = [message];
    const err_obj = lowering.emit_construct_values(ctor, args[0..], null);
    lowering.emit_throw(err_obj);
    return lowering.builder.@"undefined"();
}

pub fn declare_module_data(
    allocator: std.mem.Allocator,
    file: auto,
    known_default: Atom,
): (DataId?)! {
    const exports = file.inputs.modules.exports(file.file);
    let found_binding: u32? = null;
    for (exp of exports) {
        if (exp.name == known_default) {
            switch (exp.binding) {
                .Variable sym => {
                    const left_out = file.inputs.library_functions.left_out_declarations();
                    const is_const = !file.inputs.options.runs_tests &&
                        left_out.is_object_never_handed_on(file.file, sym.id);
                    if (sym.file != file.file || is_const) return null;
                    found_binding = sym.id;
                }
                else => return null,
            }
            break;
        }
    }
    if (found_binding == null) return null;
    let expression: ExprId = 0;
    switch (file.bound.binding_initializer(file.hir, found_binding.?)) {
        .Expression expr => expression = expr,
        else => return null,
    }
    let root: DataNode = undefined;
    switch (file.decisions().decision(expression)) {
        .Data val => root = values.create_node(file, values.Part{ Value: val }),
        .DeferredData => {
            if (node := file.create_deferred_node()) {
                root = node;
            } else {
                return null;
            }
        }
        else => return null,
    }
    return add_record(allocator, file, expression, root)?;
}

struct DepthFrame { node: *const DataNode!, depth: u64 }

fn nesting_depth(allocator: std.mem.Allocator, root: *const DataNode!): u64! {
    let deepest: u64 = 0;
    let pending = std.array_list.Managed(DepthFrame).init(allocator);
    defer pending.deinit();
    pending.append(DepthFrame{ node: root, depth: 1 })?;
    while (pending.items.len > 0) {
        const frame = pending.pop().?;
        const node_val = unsafe { frame.node.* };
        switch (node_val) {
            .Array arr => {
                if (frame.depth > deepest) deepest = frame.depth;
                for (elem of arr.elements) {
                    pending.append(DepthFrame{ node: &elem, depth: frame.depth + 1 })?;
                }
            }
            .Object obj => {
                if (frame.depth > deepest) deepest = frame.depth;
                for (member of obj.members) {
                    pending.append(DepthFrame{ node: &member.value, depth: frame.depth + 1 })?;
                }
            }
            else => {}
        }
    }
    return deepest;
}

fn add_record(
    allocator: std.mem.Allocator,
    file: auto,
    expression: ExprId,
    initial_root: DataNode,
): DataId! {
    let root = initial_root;
    const maximum = file.inputs.limits.get(LimitId.MaxDataNestingDepth);
    if (nesting_depth(allocator, &root)? > maximum) {
        const position = file.hir.exprAt(expression).pos;
        file.queries.answer_nothing_from_now_on();
        const span = file.span_at(position);
        let buf: [32]u8 = undefined;
        const depth_str = std.fmt.bufPrint(buf[0..], "{d}", .{ maximum }) catch "0";
        const args: [1][]const u8 = [depth_str];
        file.diagnostics.report(.NestedTooDeeply, span, args[0..]);
        root = DataNode.Undefined;
    }
    const data_id = file.fragment.add_data(Data{ root: root, module: file.module_id() });
    file.modules.data.records.put(expression, data_id)?;
    return data_id;
}
