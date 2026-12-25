// Source: bun-v1.5.0 src/aot/lower/function/text_of_jsx.rs | Eco: decouple

pub const ExprId = u32;
pub const JsxId = u32;
pub const Atom = u32;

pub struct ReplacedText {
    start: u32,
    end: u32,
    text: std.array_list.Managed(u8),
    ~init() { _.text.deinit(); }
}

pub struct ReplacedList {
    items: std.array_list.Managed(ReplacedText),
    static fn init(allocator: std.mem.Allocator): ReplacedList { return ReplacedList{ items: std.array_list.Managed(ReplacedText).init(allocator) }; }
    ~init() { for (*item of _.items.items) item.~init(); _.items.deinit(); }
    fn push(*_, start: u32, end: u32, move text: std.array_list.Managed(u8))! { _.items.append(ReplacedText{ start: start, end: end, text: text })?; }
}

pub struct PrefixEntry { prefix: []const u8, start: u32 }
pub struct AttrWriteResult { has_props: bool, end_pos: u32 }
pub struct ChildrenWriteResult { has_children: bool, end_pos: u32 }

pub fn is_written_as_name(key: []const u8): bool {
    if (key.len == 0) return false;
    if (key[0] >= '0' && key[0] <= '9') return false;
    for (byte of key) {
        const is_alpha = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
        const is_digit = byte >= '0' && byte <= '9';
        if (!is_alpha && !is_digit && byte != '_' && byte != '$') return false;
    }
    return true;
}

fn append_dotted(buf: *std.array_list.Managed(u8), parts: []const []const u8)! {
    let idx: usize = 0;
    for (part of parts) { if (idx > 0) buf.append('.')?; buf.appendSlice(part)?; idx += 1; }
}

fn append_printed_string(buf: *std.array_list.Managed(u8), bytes: []const u8, text_mod: auto)! {
    let printed = text_mod.print_string_list(buf.allocator, bytes)?;
    defer printed.deinit();
    buf.appendSlice(printed.items)?;
}

fn find_intrinsic_tag_name(hir: auto, atoms: auto, tag: ExprId): Atom? {
    const expr = hir.exprAt(tag);
    switch (expr.kind) {
        .String name => return name,
        .This => return hir.known_this(),
        .Ident name => {
            if (hir.is_intrinsic_jsx_name(atoms.bytes(name))) {
                return name;
            }
            return null;
        }
        else => return null,
    }
}

fn append_callee(buf: *std.array_list.Managed(u8), settings: auto, callee: auto)! {
    switch (callee) {
        .Factory => append_dotted(buf, settings.factory)?,
        .Import imp => {
            buf.append('$')?;
            buf.appendSlice(imp.export_name())?;
        }
    }
}

fn append_fragment(buf: *std.array_list.Managed(u8), mode: auto, settings: auto)! {
    switch (mode) {
        .Classic => append_dotted(buf, settings.fragment)?,
        .Automatic => buf.appendSlice("$Fragment")?,
    }
}

fn push_replace_slice(
    replaced: *ReplacedList,
    allocator: std.mem.Allocator,
    start: u32,
    end: u32,
    slice: []const u8,
)! {
    let buf = std.array_list.Managed(u8).init(allocator);
    errdefer buf.deinit();
    buf.appendSlice(slice)?;
    replaced.push(start, end, move buf)?;
}

fn push_leave_out(
    replaced: *ReplacedList,
    allocator: std.mem.Allocator,
    start: u32,
    end: u32,
)! {
    const empty = std.array_list.Managed(u8).init(allocator);
    replaced.push(start, end, move empty)?;
}

fn write_attributes(
    allocator: std.mem.Allocator,
    hir: auto,
    atoms: auto,
    jsx: JsxId,
    end_of_tag: u32,
    replaced: *ReplacedList,
    text_mod: auto,
): AttrWriteResult! {
    let has_props = false;
    let cursor = end_of_tag;
    for (attribute of hir.jsxAt(jsx).attrs.iter()) {
        const prop = hir.propAt(attribute);
        const start = cursor;
        cursor = prop.end;
        if (hir.is_ignored_key(attribute)) {
            push_leave_out(replaced, allocator, start, prop.end)?;
            continue;
        }
        let text = std.array_list.Managed(u8).init(allocator);
        defer text.deinit();
        if (has_props) {
            text.appendSlice(", ")?;
        } else {
            text.appendSlice(", { ")?;
        }
        has_props = true;

        switch (prop.key) {
            .Name name => {
                const name_bytes = atoms.bytes(name);
                if (is_written_as_name(name_bytes)) {
                    text.appendSlice(name_bytes)?;
                } else {
                    append_printed_string(*text, name_bytes, text_mod)?;
                }
                text.appendSlice(": ")?;
                const value_opt = prop.value.some();
                if (val_id := value_opt) {
                    const braces_opt = hir.jsx_expression_around(val_id);
                    if (braces := braces_opt) {
                        const open = braces[0];
                        const close = braces[1];
                        push_replace_slice(replaced, allocator, start, open + 1, text.items)?;
                        push_leave_out(replaced, allocator, close - 1, close)?;
                    } else {
                        const val_expr = hir.exprAt(val_id);
                        switch (val_expr.kind) {
                            .String => {
                                const attr_text = atoms.bytes(hir.jsx_attribute_text(prop.value));
                                append_printed_string(*text, attr_text, text_mod)?;
                                push_replace_slice(replaced, allocator, start, prop.end, text.items)?;
                            }
                            else => {
                                push_replace_slice(replaced, allocator, start, val_expr.pos, text.items)?;
                            }
                        }
                    }
                } else {
                    text.appendSlice("true")?;
                    push_replace_slice(replaced, allocator, start, prop.end, text.items)?;
                }
            }
            else => {
                push_replace_slice(replaced, allocator, start, prop.start + 1, text.items)?;
                push_leave_out(replaced, allocator, prop.end - 1, prop.end)?;
            }
        }
    }
    return AttrWriteResult{
        has_props: has_props,
        end_pos: cursor,
    };
}

fn write_children(
    allocator: std.mem.Allocator,
    hir: auto,
    atoms: auto,
    jsx: JsxId,
    first: []const u8,
    written_in_front: *std.AutoHashMap(ExprId, PrefixEntry),
    replaced: *ReplacedList,
    text_mod: auto,
): ChildrenWriteResult! {
    let in_front: []const u8 = first;
    let has_children = false;
    let cursor = hir.jsxAt(jsx).opening_end;
    for (child_id of hir.ids(hir.jsxAt(jsx).children)) {
        const braces_opt = hir.jsx_expression_around(child_id);
        const child_expr = hir.exprAt(child_id);
        let end = child_expr.end;
        if (braces := braces_opt) {
            end = braces[1];
        }
        const start = cursor;
        cursor = end;
        if (child_expr.kind == .Missing) {
            push_leave_out(replaced, allocator, start, end)?;
            continue;
        }
        if (braces := braces_opt) {
            const open = braces[0];
            const close = braces[1];
            push_replace_slice(replaced, allocator, start, open + 1, in_front)?;
            push_leave_out(replaced, allocator, close - 1, close)?;
        } else {
            switch (child_expr.kind) {
                .JsxText text_atom => {
                    let combined = std.array_list.Managed(u8).init(allocator);
                    defer combined.deinit();
                    combined.appendSlice(in_front)?;
                    append_printed_string(*combined, atoms.bytes(text_atom), text_mod)?;
                    push_replace_slice(replaced, allocator, start, end, combined.items)?;
                }
                else => {
                    written_in_front.put(child_id, PrefixEntry{
                        prefix: in_front,
                        start: start,
                    })?;
                }
            }
        }
        in_front = ", ";
        has_children = true;
    }
    return ChildrenWriteResult{
        has_children: has_children,
        end_pos: cursor,
    };
}

fn write_element(
    allocator: std.mem.Allocator,
    hir: auto,
    atoms: auto,
    mode: auto,
    settings: auto,
    expression: ExprId,
    jsx: JsxId,
    written_in_front: *std.AutoHashMap(ExprId, PrefixEntry),
    replaced: *ReplacedList,
    text_mod: auto,
)! {
    const element = hir.jsxAt(jsx);
    const callee = hir.jsx_callee(mode, jsx);
    const takes_children_as_arguments = callee.takes_children_as_arguments();

    let in_front: []const u8 = "";
    let start: u32 = hir.exprAt(expression).pos;
    if (entry := written_in_front.get(expression)) {
        in_front = entry.prefix;
        start = entry.start;
    } else if (text_mod.follows_keyword(hir, start)) {
        in_front = " ";
    }

    let head = std.array_list.Managed(u8).init(allocator);
    defer head.deinit();
    head.appendSlice(in_front)?;
    append_callee(*head, settings, callee)?;
    head.append('(')?;

    let end_of_tag = start;
    if (tag := element.tag.some()) {
        let end_of_head = hir.exprAt(tag).pos;
        if (intrinsic_name := find_intrinsic_tag_name(hir, atoms, tag)) {
            append_printed_string(*head, atoms.bytes(intrinsic_name), text_mod)?;
            end_of_head = hir.exprAt(tag).end;
        }
        push_replace_slice(replaced, allocator, start, end_of_head, head.items)?;
        head.clearRetainingCapacity();
        end_of_tag = hir.exprAt(tag).end;
    } else {
        append_fragment(*head, mode, settings)?;
    }

    const attr_res = write_attributes(allocator, hir, atoms, jsx, end_of_tag, replaced, text_mod)?;
    const has_props = attr_res.has_props;
    const end_of_attributes = attr_res.end_pos;
    const is_static = hir.has_static_children(jsx);

    let first: []const u8 = ", ";
    if (!takes_children_as_arguments) {
        if (has_props && !is_static) {
            first = ", children: ";
        } else if (has_props && is_static) {
            first = ", children: [";
        } else if (!has_props && !is_static) {
            first = ", { children: ";
        } else {
            first = ", { children: [";
        }
    }

    const child_res = write_children(
        allocator,
        hir,
        atoms,
        jsx,
        first,
        written_in_front,
        replaced,
        text_mod,
    )?;
    const has_children = child_res.has_children;
    const end_of_children = child_res.end_pos;

    let end_of_props: []const u8 = "";
    if ((takes_children_as_arguments && has_props) || (!takes_children_as_arguments && has_props && !has_children)) {
        end_of_props = " }";
    } else if (takes_children_as_arguments && !has_props) {
        end_of_props = ", null";
    } else if (!takes_children_as_arguments && !has_props && !has_children) {
        end_of_props = ", {}";
    }
    head.appendSlice(end_of_props)?;

    let tail: []const u8 = ")";
    if (!takes_children_as_arguments && has_children) {
        tail = if (is_static) "] })" else " })";
    }

    if (element.close_pos == std.math.maxInt(u32)) {
        head.appendSlice(tail)?;
    } else {
        push_replace_slice(replaced, allocator, end_of_children, element.end, tail)?;
    }
    push_replace_slice(replaced, allocator, end_of_attributes, element.opening_end, head.items)?;
}

pub fn find_text_written_for_jsx(
    allocator: std.mem.Allocator,
    hir: auto,
    atoms: auto,
    mode: auto,
    settings: auto,
    text_mod: auto,
): ReplacedList! {
    let replaced = ReplacedList.init(allocator);
    if (hir.jsx.len == 0) {
        return replaced;
    }
    let written_in_front = std.AutoHashMap(ExprId, PrefixEntry).init(allocator);
    defer written_in_front.deinit();

    let idx: usize = hir.exprs.len;
    while (idx > 0) {
        idx -= 1;
        const expr = hir.exprs[idx];
        switch (expr.kind) {
            .Jsx jsx => {
                write_element(
                    allocator,
                    hir,
                    atoms,
                    mode,
                    settings,
                    @as(ExprId, @intCast(idx)),
                    jsx,
                    *written_in_front,
                    *replaced,
                    text_mod,
                )?;
            }
            else => {}
        }
    }
    return replaced;
}
