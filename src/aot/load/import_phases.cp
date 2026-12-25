// Source: bun-v1.5.0 src/aot/load/import_phases.rs | Eco: decouple

import resolve_mod from "../builtins/resolve.cp";

pub const Atom = resolve_mod.Atom; pub const ExprKind = resolve_mod.ExprKind;
pub const HirFile = resolve_mod.HirFile; pub const Interner = resolve_mod.Interner;
pub const HELPERS_OF_IMPORT_PHASES = resolve_mod.HELPERS_OF_IMPORT_PHASES;

/// What such a module calls the file that the import was resolved to.
pub const TARGET: []const u8 = "%target";
pub struct ImportAttribute { key: []const u8, value: []const u8 }

pub union(enum) Imported {
    DeferredNamespace: void,
    DeferredNamespaceFromLoader: void,
    SourceOfEmbeddedFile: void,
    SourceOfFileInPlace: []const u8,
    SourceOfExternal: bool,
    NoSource: ([]const u8)?,
}

fn append_quoted(out: *std.array_list.Managed(u8), text: []const u8)! {
    const hex = "0123456789abcdef";
    out.append('"')?;
    for (b of text) {
        switch (b) {
            '"' => out.appendSlice("\\\"")?, '\\' => out.appendSlice("\\\\")?,
            '\n' => out.appendSlice("\\n")?, '\r' => out.appendSlice("\\r")?,
            '\t' => out.appendSlice("\\t")?, 0x08 => out.appendSlice("\\b")?, 0x0C => out.appendSlice("\\f")?,
            else => {
                if (b < 0x20) {
                    const esc: [6]u8 = [ '\\', 'u', '0', '0', hex[b >> 4], hex[b & 0x0F] ];
                    out.appendSlice(&esc)?;
                } else { out.append(b)?; }
            },
        }
    }
    out.append('"')?;
}

fn append_load_source(out: *std.array_list.Managed(u8), target_expr: []const u8, options: []const u8)! {
    out.appendSlice("const value = $loadModuleSource(")?;
    out.appendSlice(target_expr)?; out.appendSlice(", ")?;
    out.appendSlice(options)?; out.appendSlice(", import.meta.path);")?;
}

pub fn write_module(allocator: std.mem.Allocator, imported: Imported, specifier: []const u8, attributes: []const ImportAttribute): std.array_list.Managed(u8)! {
    let attrs = std.array_list.Managed(u8).init(allocator); defer attrs.deinit();
    let attr_idx: usize = 0;
    for (attr of attributes) {
        if (attr_idx > 0) attrs.appendSlice(", ")?;
        attrs.appendSlice(attr.key)?; attrs.appendSlice(": ")?;
        append_quoted(*attrs, attr.value)?;
        attr_idx += 1;
    }
    let name = std.array_list.Managed(u8).init(allocator); defer name.deinit();
    append_quoted(*name, specifier)?;
    let options = std.array_list.Managed(u8).init(allocator); defer options.deinit();
    options.appendSlice("{ with: { ")?; options.appendSlice(attrs.items)?; options.appendSlice(" } }")?;
    let from_clause = std.array_list.Managed(u8).init(allocator); defer from_clause.deinit();
    from_clause.appendSlice(name.items)?;
    if (attrs.items.len > 0) { from_clause.appendSlice(" with { ")?; from_clause.appendSlice(attrs.items)?; from_clause.appendSlice(" }")?; }

    let out = std.array_list.Managed(u8).init(allocator); errdefer out.deinit();
    switch (imported) {
        .DeferredNamespace => { out.appendSlice("import defer * as value from ")?; out.appendSlice(from_clause.items)?; out.appendSlice(";")?; },
        .DeferredNamespaceFromLoader => {
            out.appendSlice("export * as members from ")?; out.appendSlice(from_clause.items)?;
            out.appendSlice(";\nconst value = $importDeferredByName(")?; out.appendSlice(name.items)?;
            out.appendSlice(", ")?; out.appendSlice(options.items)?; out.appendSlice(", import.meta.path);")?;
        },
        .SourceOfEmbeddedFile => {
            out.appendSlice("import path from ")?; out.appendSlice(from_clause.items)?; out.appendSlice(";\n")?;
            append_load_source(*out, "path", options.items)?;
        },
        .SourceOfFileInPlace path => {
            out.appendSlice("export const file = () => import(")?; out.appendSlice(name.items)?;
            if (attrs.items.len > 0) { out.appendSlice(", ")?; out.appendSlice(options.items)?; }
            out.appendSlice(");\n")?;
            let qpath = std.array_list.Managed(u8).init(allocator); defer qpath.deinit();
            append_quoted(*qpath, path)?;
            append_load_source(*out, qpath.items, options.items)?;
        },
        .SourceOfExternal is_imported => {
            if (is_imported) { out.appendSlice("import ")?; out.appendSlice(from_clause.items)?; out.appendSlice(";\n")?; }
            append_load_source(*out, name.items, options.items)?;
        },
        .NoSource maybe_name => {
            out.appendSlice("const value = $throwWithoutModuleSource(")?;
            if (n := maybe_name) { append_quoted(*out, n)?; } else { out.appendSlice("import.meta.path")?; }
            out.appendSlice(");")?;
        },
    }
    out.appendSlice("\nexport default value;\nexport function then(resolve) {\n  resolve(value);\n}\n")?;
    return out;
}

/// `$name` becomes `%name`, which no program can write.
pub fn name_helpers(allocator: std.mem.Allocator, hir: *HirFile, atoms: *Interner)! {
    for (helper of HELPERS_OF_IMPORT_PHASES) {
        let buf = std.array_list.Managed(u8).init(allocator); defer buf.deinit();
        buf.append('$')?; buf.appendSlice(helper.name[1..])?;
        const written = atoms.intern(buf.items)?;
        const target = atoms.intern(helper.name)?;
        for (*expr of hir.exprs) {
            switch (expr.kind) {
                .Ident id => { if (id.raw == written.raw) expr.kind = ExprKind{ Ident: target }; },
                else => {},
            }
        }
    }
}
