// Source: bun-v1.5.0 src/js_printer/print_jsx.rs | Eco: decouple
//! JSX that the parser preserved.

import kv from "../ast/known_value.cp";
import lf from "./late_fold.cp";

pub const Loc = kv.Loc;
pub const Ref = kv.Ref;
pub type DotPtr = *const EDot!;

pub enum Level { lowest, comma, assign, ternary, conditional, postfix, call, new_expr, member, primary }
pub struct ExprFlag { bits: u16 = 0, static const NONE: ExprFlag = ExprFlag{ bits: 0 }; }
pub struct PropertyFlags { bits: u16 = 0, static const WAS_SHORTHAND: u16 = 1; fn contains(m: u16): bool { return (_.bits & m) == m; } }
pub struct JSXElementFlags { bits: u8 = 0, static const IS_TAG_MULTI_LINE: u8 = 1; fn contains(m: u8): bool { return (_.bits & m) == m; } }

pub struct EString { bytes: []const u8 = "", is_utf8: bool = true }
pub struct EIdentifier { ref_: Ref = Ref{} }
pub struct EImportIdentifier { ref_: Ref = Ref{} }
pub struct EDot { target: Expr, name: []const u8 = "", name_loc: Loc = Loc.EMPTY }
pub struct Property { key: Expr? = null, value: Expr? = null, flags: PropertyFlags = PropertyFlags{} }
pub struct JSXElement {
    tag: Expr? = null, properties: []const Property = [], children: []const Expr = [],
    close_tag_loc: Loc = Loc.EMPTY, flags: JSXElementFlags = JSXElementFlags{},
}

pub union(enum) ExprData {
    e_string: EString, e_identifier: EIdentifier, e_import_identifier: EImportIdentifier,
    e_dot: *const EDot!, e_boolean: bool, e_jsx_text: void, e_jsx_element: *const JSXElement!, e_other: void,
}
pub struct Expr { data: ExprData = .e_other, loc: Loc = Loc.EMPTY }

fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$' || c >= 0x80;
}

fn isAttributeSegment(seg: []const u8, base_offset: usize): bool {
    if (seg.len == 0) return false;
    let i: usize = 0;
    while (i < seg.len) : (i += 1) {
        const raw = seg[i];
        const c: u8 = if (base_offset + i > 0 && raw == '-') '_' else raw;
        if (i == 0) { if (!isIdentStart(c)) return false; }
        else if (!isIdentStart(c) && !(c >= '0' && c <= '9')) return false;
    }
    return true;
}

/// Bun's `{a["b c"]}` shorthand can name a prop that an attribute cannot.
pub fn isAttributeName(name: []const u8): bool {
    let colon_idx: usize? = null;
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        if (name[i] == ':') {
            if (colon_idx != null) return false;
            colon_idx = i;
        }
    }
    if (pos := colon_idx) return isAttributeSegment(name[0..pos], 0) && isAttributeSegment(name[pos + 1..], pos + 1);
    return isAttributeSegment(name, 0);
}

/// Decoupled printer sink for JSX rendering.
pub struct JsxPrinterSink {
    ctx: *!,
    minify_whitespace: bool = false,
    written_fn: *const fn (*!) usize,
    prev_char_fn: *const fn (*!) u8,
    print_fn: *const fn (*!, []const u8) void,
    print_space_fn: *const fn (*!) void,
    print_newline_fn: *const fn (*!) void,
    print_indent_fn: *const fn (*!) void,
    indent_fn: *const fn (*!) void,
    unindent_fn: *const fn (*!) void,
    add_source_mapping_fn: *const fn (*!, Loc) void,
    name_for_symbol_fn: *const fn (*!, Ref) []const u8,
    has_namespace_alias_fn: *const fn (*!, Ref) bool,
    print_expr_fn: *const fn (*!, Expr, Level, ExprFlag) void,
    print_property_fn: *const fn (*!, Property) void,
}

pub struct JsxPrinter {
    sink: JsxPrinterSink,

    /// Not `print_symbol`: a JSX name cannot contain an escape sequence.
    fn printJsxSymbol(ref_: Ref) { _.sink.print_fn(_.sink.ctx, _.sink.name_for_symbol_fn(_.sink.ctx, ref_)); }

    fn printJsxTag(tag_opt: Expr?) {
        if (tag_opt == null) return;
        let tag = tag_opt.?;
        let members = lf.OwnedBuf<DotPtr>.init();
        while (true) {
            switch (tag.data) {
                .e_dot dot => { members.push(dot); tag = unsafe { dot.target }; },
                else => break,
            }
        }
        _.sink.add_source_mapping_fn(_.sink.ctx, tag.loc);
        switch (tag.data) {
            .e_string name => _.sink.print_fn(_.sink.ctx, name.bytes),
            .e_identifier id => _.printJsxSymbol(id.ref_),
            .e_import_identifier id => {
                if (_.sink.has_namespace_alias_fn(_.sink.ctx, id.ref_)) _.sink.print_expr_fn(_.sink.ctx, tag, .lowest, ExprFlag.NONE)
                else _.printJsxSymbol(id.ref_);
            },
            else => _.sink.print_expr_fn(_.sink.ctx, tag, .lowest, ExprFlag.NONE),
        }
        while (dot := members.pop()) {
            _.sink.print_fn(_.sink.ctx, ".");
            _.sink.add_source_mapping_fn(_.sink.ctx, unsafe { dot.name_loc });
            _.sink.print_fn(_.sink.ctx, unsafe { dot.name });
        }
    }

    fn printJsxExpression(open: []const u8, value: Expr) {
        _.sink.print_fn(_.sink.ctx, open);
        _.sink.print_expr_fn(_.sink.ctx, value, .comma, ExprFlag.NONE);
        _.sink.print_fn(_.sink.ctx, "}");
    }

    fn printJsxAttribute(property: Property) {
        if (property.value == null) return;
        const value = property.value.?;
        if (property.key == null) { _.printJsxExpression("{...", value); return; }
        const key = property.key.?;
        let printed_key = false;
        switch (key.data) {
            .e_string name => {
                if (name.is_utf8 && isAttributeName(name.bytes)) {
                    _.sink.add_source_mapping_fn(_.sink.ctx, key.loc);
                    _.sink.print_fn(_.sink.ctx, name.bytes);
                    printed_key = true;
                }
            },
            else => {},
        }
        if (!printed_key) {
            _.sink.print_fn(_.sink.ctx, "{...{");
            _.sink.print_property_fn(_.sink.ctx, property);
            _.sink.print_fn(_.sink.ctx, "}}");
            return;
        }
        switch (value.data) {
            // Implicit "true" value
            .e_boolean => { if (!property.flags.contains(PropertyFlags.WAS_SHORTHAND)) _.printJsxExpression("={", value); },
            .e_jsx_text => { _.sink.print_fn(_.sink.ctx, "="); _.sink.print_expr_fn(_.sink.ctx, value, .lowest, ExprFlag.NONE); },
            else => _.printJsxExpression("={", value),
        }
    }

    fn printJsxElement(loc: Loc, elem: JSXElement, level: Level) {
        // TypeScript does not parse "<a />.b", and "a<<b />" is a shift
        const wrap = @intFromEnum(level) >= @intFromEnum(Level.postfix)
            || (_.sink.written_fn(_.sink.ctx) > 0 && _.sink.prev_char_fn(_.sink.ctx) == '<');
        if (wrap) _.sink.print_fn(_.sink.ctx, "(");
        _.sink.add_source_mapping_fn(_.sink.ctx, loc);
        _.sink.print_fn(_.sink.ctx, "<");
        _.printJsxTag(elem.tag);
        const is_multi_line = elem.flags.contains(JSXElementFlags.IS_TAG_MULTI_LINE)
            && elem.properties.len > 0 && !_.sink.minify_whitespace;
        if (is_multi_line) _.sink.indent_fn(_.sink.ctx);
        for (property of elem.properties) {
            if (is_multi_line) { _.sink.print_newline_fn(_.sink.ctx); _.sink.print_indent_fn(_.sink.ctx); }
            else _.sink.print_fn(_.sink.ctx, " ");
            _.printJsxAttribute(property);
        }
        if (is_multi_line) { _.sink.unindent_fn(_.sink.ctx); _.sink.print_newline_fn(_.sink.ctx); _.sink.print_indent_fn(_.sink.ctx); }
        if (elem.tag != null && elem.children.len == 0) {
            if (!is_multi_line) _.sink.print_space_fn(_.sink.ctx);
            _.sink.add_source_mapping_fn(_.sink.ctx, elem.close_tag_loc);
            _.sink.print_fn(_.sink.ctx, "/>");
        } else {
            _.sink.print_fn(_.sink.ctx, ">");
            for (child of elem.children) {
                switch (child.data) {
                    .e_jsx_element, .e_jsx_text => _.sink.print_expr_fn(_.sink.ctx, child, .lowest, ExprFlag.NONE),
                    else => _.printJsxExpression("{", child),
                }
            }
            _.sink.add_source_mapping_fn(_.sink.ctx, elem.close_tag_loc);
            _.sink.print_fn(_.sink.ctx, "</");
            _.printJsxTag(elem.tag);
            _.sink.print_fn(_.sink.ctx, ">");
        }
        if (wrap) _.sink.print_fn(_.sink.ctx, ")");
    }
}
