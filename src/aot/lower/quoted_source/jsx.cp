// Source: bun-v1.5.0 src/aot/lower/quoted_source/jsx.rs | Eco: decouple

pub const Atom = u32;
pub const ExprId = u32;
pub const JsxId = u32;
pub const PropId = u32;

fn after_last_slash(bytes: []const u8): []const u8 {
    let idx = bytes.len;
    while (idx > 0) {
        idx -= 1;
        if (bytes[idx] == '/') return bytes[idx + 1..];
    }
    return bytes;
}

fn is_ascii_alnum(byte: u8): bool {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9');
}

fn append_joined_parts(text: auto, parts: []const []const u8)! {
    let idx: usize = 0;
    for (part of parts) {
        if (idx > 0) text.append('.')?;
        text.appendSlice(part)?;
        idx += 1;
    }
}

fn jsx_import_name(printer: auto, import_kind: auto)! {
    const automatic = switch (printer.file.compiled.jsx_mode) {
        .Automatic auto_cfg => auto_cfg,
        .Classic => unreachable,
    };
    const specifier = switch (import_kind) {
        .CreateElement => automatic.package_specifier,
        .Jsx, .Jsxs, .JsxDev, .Fragment => automatic.runtime_specifier,
    };
    const modules = printer.file.inputs.modules;
    let is_commonjs = false;
    if (ans := modules.find_site_answer(printer.file.file, import_kind.site_kind())) {
        switch (ans) {
            .Module module_ref => {
                if (modules.interop(module_ref).kind == .CommonJs) is_commonjs = true;
            }
            else => {}
        }
    }
    if (is_commonjs) {
        const tail = after_last_slash(printer.file.queries.atom_bytes(specifier));
        for (byte of tail) printer.text.append(if (is_ascii_alnum(byte)) byte else '_')?;
        printer.text.append('.')?;
    }
    printer.text.appendSlice(import_kind.export_name())?;
}

fn jsx_callee_name(printer: auto, callee: auto)! {
    switch (callee) {
        .Factory => append_joined_parts(&printer.text, printer.file.compiled.jsx.factory)?,
        .Import import_kind => jsx_import_name(printer, import_kind)?,
    }
}

fn jsx_tag(printer: auto, tag_expr: ExprId, known_this: Atom, hir_mod: auto, quote_mod: auto)! {
    const hir = printer.file.hir;
    if (tag_expr.some() == null) {
        switch (printer.file.compiled.jsx_mode) {
            .Classic => append_joined_parts(&printer.text, printer.file.compiled.jsx.fragment)?,
            .Automatic => jsx_import_name(printer, .Fragment)?,
        }
        return;
    }
    const tag = tag_expr.some().?;
    let intrinsic: Atom? = null;
    switch (hir.exprAt(tag).kind) {
        .String name => intrinsic = name,
        .This => intrinsic = known_this,
        .Ident name => {
            if (hir_mod.is_intrinsic_jsx_name(printer.file.queries.atom_bytes(name))) intrinsic = name;
        }
        else => {}
    }
    if (name := intrinsic) {
        quote_mod.append_printed_string(printer.file.queries.atom_bytes(name), &printer.text)?;
    } else {
        printer.expression_comma_default(tag)?;
    }
}

fn jsx_attribute_value(printer: auto, attribute: PropId, hir_mod: auto, quote_mod: auto)! {
    const hir = printer.file.hir;
    const value_opt = hir.propAt(attribute).value.some();
    if (value_opt == null) { printer.word("true")?; return; }
    const value = value_opt.?;
    switch (hir.exprAt(value).kind) {
        .String => {
            if (hir_mod.jsx_expression_around(hir, value) == null) {
                const text = hir.jsx_attribute_text(value);
                quote_mod.append_printed_string(printer.file.queries.atom_bytes(text), &printer.text)?;
                return;
            }
        }
        else => {}
    }
    printer.expression_comma_default(value)?;
}

fn jsx_attribute(printer: auto, attribute: PropId, hir_mod: auto, quote_mod: auto)! {
    const hir = printer.file.hir;
    const prop = hir.propAt(attribute);
    let name: Atom = 0;
    switch (prop.key) {
        .Name n => name = n,
        else => {
            printer.few_characters("...")?;
            printer.expression_comma_default(prop.value)?;
            return;
        }
    }
    const is_name = printer.key_jsx(printer.file.queries.atom_bytes(name))?;
    let is_named_like_key = false;
    if (value := prop.value.some()) {
        const written = printer.file.skip_to_written_expression(value);
        switch (hir.exprAt(written).kind) {
            .Ident it => {
                if (it == name && printer.constant_of(written) == null) is_named_like_key = true;
            }
            else => {}
        }
    }
    if (!(is_name && is_named_like_key)) {
        printer.text.append(':')?;
        jsx_attribute_value(printer, attribute, hir_mod, quote_mod)?;
    }
}

fn jsx_child(printer: auto, child_expr: ExprId, quote_mod: auto)! {
    switch (printer.file.hir.exprAt(child_expr).kind) {
        .JsxText text => quote_mod.append_printed_string(printer.file.queries.atom_bytes(text), &printer.text)?,
        else => printer.expression_comma_default(child_expr)?,
    }
}

fn jsx_children_property(printer: auto, jsx: JsxId, sites_mod: auto, quote_mod: auto)! {
    const hir = printer.file.hir;
    printer.word("children:")?;
    const is_list = sites_mod.has_static_children(hir, jsx);
    if (is_list) printer.text.append('[')?;
    let index: usize = 0;
    for (child_expr of sites_mod.jsx_children(hir, jsx)) {
        printer.comma_between(index)?;
        jsx_child(printer, child_expr, quote_mod)?;
        index += 1;
    }
    if (is_list) printer.text.append(']')?;
}

pub fn print_jsx(
    allocator: std.mem.Allocator,
    printer: auto,
    jsx: JsxId,
    known_this: Atom,
    hir_mod: auto,
    sites_mod: auto,
    quote_mod: auto,
)! {
    const hir = printer.file.hir;
    const callee = sites_mod.jsx_callee(hir, printer.file.compiled.jsx_mode, jsx);
    const takes_children = callee.is_factory_or_create_element();

    let attributes = std.array_list.Managed(PropId).init(allocator);
    defer attributes.deinit();
    for (attr of hir.jsxAt(jsx).attrs.iter()) {
        if (!sites_mod.is_ignored_key(hir, attr) && (takes_children || !sites_mod.is_named_key(hir.propAt(attr)))) {
            attributes.append(attr)?;
        }
    }
    const has_children = sites_mod.has_any_jsx_children(hir, jsx);
    printer.space_before_name()?;
    jsx_callee_name(printer, callee)?;
    printer.text.append('(')?;
    jsx_tag(printer, hir.jsxAt(jsx).tag, known_this, hir_mod, quote_mod)?;

    const has_properties = attributes.items.len > 0 || (has_children && !takes_children);
    if (!has_properties) {
        if (callee.is_factory()) printer.few_characters(",null")? else printer.few_characters(",{}")?;
    } else {
        printer.few_characters(",{")?;
        let index: usize = 0;
        for (attribute of attributes.items) {
            printer.comma_between(index)?;
            jsx_attribute(printer, attribute, hir_mod, quote_mod)?;
            index += 1;
        }
        if (has_children && !takes_children) {
            printer.comma_between(attributes.items.len)?;
            jsx_children_property(printer, jsx, sites_mod, quote_mod)?;
        }
        printer.text.append('}')?;
    }

    if (takes_children) {
        for (child_expr of sites_mod.jsx_children(hir, jsx)) {
            printer.text.append(',')?;
            jsx_child(printer, child_expr, quote_mod)?;
        }
    } else {
        const key_attr = sites_mod.find_key_attribute(hir, jsx).key();
        const is_dev = callee.is_jsx_dev();
        if (key := key_attr) {
            printer.text.append(',')?;
            jsx_attribute_value(printer, key, hir_mod, quote_mod)?;
        } else if (is_dev) {
            printer.few_characters(",undefined")?;
        }
        if (is_dev) {
            const suffix = if (sites_mod.has_static_children(hir, jsx)) ",true,undefined,this" else ",false,undefined,this";
            printer.text.appendSlice(suffix)?;
        }
    }
    printer.text.append(')')?;
}
