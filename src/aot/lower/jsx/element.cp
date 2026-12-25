// Source: bun-v1.5.0 src/aot/lower/jsx/element.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";

pub const ValueId = ir_ids.ValueId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const Atom = u32;
pub const ExprId = u32;
pub const JsxId = u32;
pub const PropId = u32;

pub enum JsxRoot {
    Factory,
    Fragment,

    fn rank(): u8 {
        return switch (_) {
            .Factory => 0,
            .Fragment => 1,
        };
    }
}

pub enum JsxBuild {
    Production,
    Development,
}

pub struct JsxElementInfo {
    expression: ExprId,
    jsx: JsxId,
    position: u32,
    key: PropId?,
}

pub struct JsxCalleeResult {
    function: ValueId,
    receiver: ValueId?,
    key: PropertyKeyId?,
    name: StringId?,
}

pub fn find_jsx_reference(
    references: auto,
    expression: ExprId,
    root: JsxRoot,
): @TypeOf(references[0]) {
    let lo: usize = 0;
    let hi: usize = references.len;
    const target_rank = root.rank();
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const ref_item = references[mid];
        let cmp: i32 = 0;
        let is_meta = false;
        let rec_rank: u8 = 0;
        switch (ref_item.kind) {
            .JsxFactory, .DefinedPath => rec_rank = 0,
            .JsxFragment => rec_rank = 1,
            .DecoratorMetadata => is_meta = true,
        }
        if (is_meta) {
            cmp = 1;
        } else {
            const elem_expr = ref_item.node.as_expr();
            if (elem_expr < expression) {
                cmp = -1;
            } else if (elem_expr > expression) {
                cmp = 1;
            } else if (rec_rank < target_rank) {
                cmp = -1;
            } else if (rec_rank > target_rank) {
                cmp = 1;
            } else {
                cmp = 0;
            }
        }
        if (cmp < 0) {
            lo = mid + 1;
        } else if (cmp > 0) {
            hi = mid;
        } else {
            return ref_item;
        }
    }
    unreachable;
}

pub fn find_intrinsic_tag_name(file: auto, tag: ExprId): Atom? {
    const expr = file.hir.exprAt(tag);
    switch (expr.kind) {
        .String name => return name,
        .This => return file.known_this(),
        .Ident name => {
            if (file.hir.is_intrinsic_jsx_name(file.queries.atom_bytes(name))) {
                return name;
            }
            return null;
        }
        else => return null,
    }
}

pub fn lower_element_parts_for_effect(
    allocator: std.mem.Allocator,
    lowering: auto,
    expression: ExprId,
    jsx_mod: auto,
)! {
    const hir = lowering.file.hir;
    const jsx = switch (hir.exprAt(expression).kind) {
        .Jsx j => j,
        else => unreachable,
    };
    const callee = hir.jsx_callee(lowering.file.compiled.jsx_mode, jsx);
    const key_argument = jsx_mod.find_key_argument(hir, callee, jsx);

    let parts = std.array_list.Managed(ExprId).init(allocator);
    defer parts.deinit();

    if (tag := hir.jsxAt(jsx).tag.some()) {
        if (find_intrinsic_tag_name(lowering.file, tag) == null) {
            parts.append(tag)?;
        }
    }
    for (attr_id of hir.jsxAt(jsx).attrs.iter()) {
        const prop = hir.propAt(attr_id);
        if (key_argument != null && hir.is_named_key(prop)) {
            continue;
        }
        if (val_id := prop.value.some()) {
            parts.append(val_id)?;
        }
    }
    for (child_id of hir.ids(hir.jsxAt(jsx).children)) {
        parts.append(child_id)?;
    }
    if (key_prop := key_argument) {
        if (val_id := hir.propAt(key_prop).value.some()) {
            parts.append(val_id)?;
        }
    }
    for (part of parts.items) {
        lowering.lower_expression_for_effect(part);
    }
}

pub fn lower_jsx(
    allocator: std.mem.Allocator,
    lowering: auto,
    expression: ExprId,
    tail: auto,
    call_mod: auto,
    module_mod: auto,
): ValueId! {
    const hir = lowering.file.hir;
    let jsx: JsxId = 0;
    switch (hir.exprAt(expression).kind) {
        .Jsx j => jsx = j,
        else => return lowering.builder.@"undefined"(),
    }
    const element = JsxElementInfo{
        expression: expression,
        jsx: jsx,
        position: hir.exprAt(expression).pos,
        key: hir.find_key_attribute(jsx).key(),
    };
    const target = hir.jsx_callee(lowering.file.compiled.jsx_mode, jsx);
    lowering.set_position(element.position);

    let callee: JsxCalleeResult = undefined;
    switch (target) {
        .Import imp => callee = get_jsx_import(lowering, imp, module_mod),
        .Factory => {
            const settings = lowering.file.compiled.jsx;
            callee = lower_jsx_member_path(lowering, element, .Factory, settings.factory);
        }
    }
    const tag = lower_jsx_tag(lowering, element, module_mod);

    let arguments = undefined;
    switch (target) {
        .Factory => arguments = lower_create_element_arguments(allocator, lowering, element, tag)?,
        .Import imp => {
            switch (imp) {
                .CreateElement => arguments = lower_create_element_arguments(allocator, lowering, element, tag)?,
                .Jsx, .Jsxs, .Fragment => arguments = lower_jsx_runtime_arguments(allocator, lowering, element, tag, .Production)?,
                .JsxDev => arguments = lower_jsx_runtime_arguments(allocator, lowering, element, tag, .Development)?,
            }
        }
    }
    lowering.set_position(element.position);
    const call_val = call_mod.emit_call_of_callee(lowering, callee, arguments);
    return lowering.return_call_in_tail_position(call_val, tail);
}

fn get_jsx_import(lowering: auto, imp: auto, module_mod: auto): JsxCalleeResult {
    const modules = lowering.file.inputs.modules;
    const binding = modules.jsx_binding(lowering.file.file, imp);
    const asked = modules.find_jsx_asked(lowering.file, imp);
    const name = lowering.file.intern_bytes(imp.export_name());
    const required = lowering.emit_required_jsx_import(imp, name);
    let function_val: ValueId = undefined;
    if (req := required) {
        function_val = req;
    } else {
        function_val = module_mod.emit_import_binding_asked(lowering, binding, name, asked);
    }
    return JsxCalleeResult{
        function: function_val,
        receiver: null,
        key: null,
        name: name,
    };
}

fn lower_jsx_member_path(
    lowering: auto,
    element: JsxElementInfo,
    root: JsxRoot,
    path: []const []const u8,
): JsxCalleeResult {
    const references = lowering.file.bound.runtime.implicit_references();
    const reference = find_jsx_reference(references, element.expression, root);
    const root_name = lowering.file.intern_binding_name(reference.binding, reference.name);

    let function_val: ValueId = undefined;
    if (text := unquote_plain_string(path[0])) {
        const interned = lowering.file.intern_bytes(text);
        function_val = lowering.builder.string(interned);
    } else {
        function_val = lowering.get_binding_without_expression(reference.binding, reference.name);
    }
    if (lowering.atom_some(reference.member) != null) {
        const key = lowering.file.name_key(reference.member);
        function_val = lowering.emit_get(function_val, lowering.constant_property_name(key));
    }
    let callee = JsxCalleeResult{
        function: function_val,
        receiver: null,
        key: null,
        name: root_name,
    };
    let idx: usize = 1;
    while (idx < path.len) : (idx += 1) {
        const text = lowering.file.intern_bytes(path[idx]);
        const key = lowering.file.text_key(text);
        const receiver = callee.function;
        callee = JsxCalleeResult{
            function: lowering.emit_get(receiver, lowering.constant_property_name(key)),
            receiver: receiver,
            key: key,
            name: text,
        };
    }
    return callee;
}

fn lower_jsx_tag(lowering: auto, element: JsxElementInfo, module_mod: auto): ValueId {
    const hir = lowering.file.hir;
    const tag_opt = hir.jsxAt(element.jsx).tag.some();
    if (tag_opt == null) {
        const settings = lowering.file.compiled.jsx;
        if (settings.runtime == .Automatic) {
            return get_jsx_import(lowering, .Fragment, module_mod).function;
        }
        return lower_jsx_member_path(lowering, element, .Fragment, settings.fragment).function;
    }
    const tag = tag_opt.?;
    if (name := find_intrinsic_tag_name(lowering.file, tag)) {
        lowering.set_position(hir.exprAt(tag).pos);
        return lowering.emit_string_constant(name);
    }
    return lowering.lower_expression(tag);
}

fn lower_jsx_runtime_arguments(
    allocator: std.mem.Allocator,
    lowering: auto,
    element: JsxElementInfo,
    tag: ValueId,
    build: JsxBuild,
): @TypeOf(lowering.make_arguments_values(undefined))! {
    const props = lowering.lower_runtime_props(element);
    let key_val: ValueId? = null;
    if (k := element.key) {
        key_val = lowering.lower_attribute_value(k);
    }
    lowering.set_position(element.position);
    let args = std.array_list.Managed(ValueId).init(allocator);
    defer args.deinit();
    args.append(tag)?;
    args.append(props)?;
    if (build == .Development) {
        const is_static = lowering.file.hir.has_static_children(element.jsx);
        args.append(key_val ?? lowering.builder.@"undefined"())?;
        args.append(lowering.builder.boolean(is_static))?;
        args.append(lowering.builder.@"undefined"())?;
        const this_val = if (lowering.is_this_of_derived_constructor())
            lowering.builder.@"undefined"()
        else
            lowering.get_this();
        args.append(this_val)?;
    } else if (kv := key_val) {
        args.append(kv)?;
    }
    return lowering.make_arguments_values(args.items);
}

fn lower_create_element_arguments(
    allocator: std.mem.Allocator,
    lowering: auto,
    element: JsxElementInfo,
    tag: ValueId,
): @TypeOf(lowering.make_arguments_values(undefined))! {
    const hir = lowering.file.hir;
    const props = lowering.lower_create_element_props(element);
    let children = std.array_list.Managed(ExprId).init(allocator);
    defer children.deinit();
    let has_spread = false;
    for (child_id of hir.jsx_children(element.jsx)) {
        children.append(child_id)?;
        switch (hir.exprAt(child_id).kind) {
            .Spread => has_spread = true,
            else => {}
        }
    }
    if (has_spread) {
        const prefix: [2]ValueId = [tag, props];
        const list = lowering.lower_argument_list(prefix[0..2], children.items, element.position);
        return lowering.make_arguments_list(list);
    }
    let args = std.array_list.Managed(ValueId).init(allocator);
    defer args.deinit();
    args.append(tag)?;
    args.append(props)?;
    for (child_id of children.items) {
        args.append(lowering.lower_expression(child_id))?;
    }
    return lowering.make_arguments_values(args.items);
}

pub fn unquote_plain_string(name: []const u8): ([]const u8)? {
    if (name.len < 2) {
        return null;
    }
    const quote = name[0];
    if (quote != '"' && quote != '\'') {
        return null;
    }
    if (name[name.len - 1] != quote) {
        return null;
    }
    const text = name[1 .. name.len - 1];
    for (byte of text) {
        if (byte == quote || byte == '\\' || byte == '\n' || byte == '\r') {
            return null;
        }
    }
    return text;
}
