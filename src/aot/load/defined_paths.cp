// Source: bun-v1.5.0 src/aot/load/defined_paths.rs | Eco: decouple

import resolve_mod from "../builtins/resolve.cp";

pub const Atom = resolve_mod.Atom;
pub const Binding = resolve_mod.Binding;
pub const BinOp = resolve_mod.BinOp;
pub const Bound = resolve_mod.Bound;
pub const Chain = resolve_mod.Chain;
pub const Decisions = resolve_mod.Decisions;
pub const ExprId = resolve_mod.ExprId;
pub const ExprKind = resolve_mod.ExprKind;
pub const HirFile = resolve_mod.HirFile;
pub const Interner = resolve_mod.Interner;
pub const Keyword = resolve_mod.Keyword;
pub const Parent = resolve_mod.Parent;
pub const PropKind = resolve_mod.PropKind;
pub const TypeNodeKind = resolve_mod.TypeNodeKind;

pub const NAME_OF_IMPORT_META: []const u8 = "import.meta";
pub const FLAG_PARENTHESIZED: u32 = 1 << 0;
pub const FLAG_WRITTEN_FOR_DEFINE: u32 = 1 << 1;
pub const RARE_IMPORT_META: u32 = 1 << 0;

pub enum TreeChange: u8 { Unchanged, Changed }

pub struct TextWrittenByLoader {
    start: u32,
    end: u32,
    text: Atom,
}

pub struct DefinedPathEntry {
    key: ExprId,
    root: Atom,
    members: []const Atom,
}

pub struct DefineFileBuilder {
    text: []const u8,
    is_js_file: bool,
    rare_syntax: u32 = 0,
    expr_flags: std.array_list.Managed(u32),
    texts_written_by_loader: std.array_list.Managed(TextWrittenByLoader),
    ~init() {
        _.expr_flags.deinit();
        _.texts_written_by_loader.deinit();
    }
    fn expr_pos(id: ExprId): u32 { * = id; return 0; }
    fn expr_end(id: ExprId): u32 { * = id; return 0; }
    fn expr_kind(id: ExprId): ExprKind { * = id; return ExprKind{ Other: {} }; }
    fn set_expr_kind(*_, id: ExprId, kind: ExprKind) { * = id; * = kind; }
    fn new_expr(*_, kind: ExprKind, pos: u32, end: u32): ExprId { * = kind; * = pos; * = end; return ExprId{ raw: 0 }; }
    fn new_dot(*_, obj: ExprId, member: Atom, pos: u32, end: u32): ExprKind { * = obj; * = member; * = pos; * = end; return ExprKind{ Other: {} }; }
    fn new_as_any(*_, expr: ExprId, pos: u32, end: u32): ExprKind { * = expr; * = pos; * = end; return ExprKind{ Other: {} }; }
    fn new_as_typeof(*_, expr: ExprId, name: Atom, pos: u32, end: u32): ExprKind { * = expr; * = name; * = pos; * = end; return ExprKind{ Other: {} }; }
    fn add_flags(*_, id: ExprId, flag: u32) {
        const idx = id.idx();
        if (idx < _.expr_flags.items.len) _.expr_flags.items[idx] |= flag;
    }
    fn is_prop_shorthand(prop_id: resolve_mod.PropId): bool { * = prop_id; return false; }
    fn set_prop_init(*_, prop_id: resolve_mod.PropId) { * = prop_id; }
    fn clear_optional_chain_on(*_, parent: ExprId, link: ExprId): bool { * = parent; * = link; return false; }
    fn is_jsx_tag_of(parent: ExprId, key: ExprId): bool { * = parent; * = key; return false; }
}

pub struct PathWriter {
    allocator: std.mem.Allocator,
    file: *DefineFileBuilder,
    bound: *const Bound,
    atoms: *Interner,
    known_this: Atom,

    fn expression(*_, at: ExprId, kind: ExprKind): ExprId {
        const written = _.file.new_expr(kind, _.file.expr_pos(at), _.file.expr_end(at));
        _.file.add_flags(written, FLAG_WRITTEN_FOR_DEFINE);
        return written;
    }

    fn parent(e: ExprId): ExprId? {
        return switch (_.bound.parent_of_expr(e)) {
            .Expr p => p,
            else => null,
        };
    }

    /// What follows `a?.b` is no optional chain once that is replaced.
    fn end_optional_chain(*_, start_link: ExprId) {
        let link = start_link;
        while (p := _.parent(link)) {
            if (!_.file.clear_optional_chain_on(p, link)) return;
            link = p;
        }
    }

    /// What `toString()` of the function around it shows.
    fn write_text(*_, key: ExprId, root: Atom, members: []const Atom)! {
        let lookup_key = key;
        if (p := _.parent(key)) {
            switch (_.file.expr_kind(p)) {
                .Assign data => {
                    if (data.target.eql(key)) lookup_key = p;
                },
                else => {},
            }
        }
        let text = std.array_list.Managed(u8).init(_.allocator);
        defer text.deinit();
        switch (_.file.expr_kind(key)) {
            .Ident name => {
                switch (_.bound.parent_of_expr(lookup_key)) {
                    .Prop prop_id => {
                        if (_.file.is_prop_shorthand(prop_id)) {
                            _.file.set_prop_init(prop_id);
                            text.appendSlice(_.atoms.bytes(name))?;
                            text.appendSlice(": ")?;
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
        text.appendSlice(_.atoms.bytes(root))?;
        for (member of members) {
            text.append('.')?;
            text.appendSlice(_.atoms.bytes(member))?;
        }
        const start = _.file.expr_pos(key);
        const end = _.file.expr_end(key);
        if (start > 0 && usize(start - 1) < _.file.text.len) {
            if (std.ascii.isLower(_.file.text[usize(start - 1)])) {
                text.insert(0, ' ')?;
            }
        }
        let behind_idx: usize = usize(end);
        while (behind_idx < _.file.text.len && _.file.text[behind_idx] == '!') : (behind_idx += 1) {}
        if (behind_idx < _.file.text.len && std.ascii.isLower(_.file.text[behind_idx])) {
            text.append(' ')?;
        }
        const interned = _.atoms.intern(text.items)?;
        _.file.texts_written_by_loader.append(TextWrittenByLoader{ start: start, end: end, text: interned })?;
    }

    fn write_path(*_, key: ExprId, root: Atom, members: []const Atom)! {
        _.write_text(key, root, members)?;
        _.end_optional_chain(key);

        const pos = _.file.expr_pos(key);
        const end = _.file.expr_end(key);
        let kind: ExprKind = ExprKind{ Ident: root };
        if (std.mem.eql(u8, _.atoms.bytes(root), NAME_OF_IMPORT_META)) {
            _.file.rare_syntax |= RARE_IMPORT_META;
            kind = ExprKind{ ImportMeta: {} };
        } else if (root.raw == _.known_this.raw) {
            kind = ExprKind{ This: {} };
        }
        if (!_.file.is_js_file) {
            const val = _.expression(key, kind);
            kind = _.file.new_as_any(val, pos, end);
        }
        for (member of members) {
            const obj = _.expression(key, kind);
            kind = _.file.new_dot(obj, member, pos, end);
        }
        const original_kind = _.file.expr_kind(key);
        switch (original_kind) {
            .Ident name => {
                if (name.raw != _.known_this.raw && !_.file.is_js_file) {
                    const val = _.expression(key, kind);
                    kind = _.file.new_as_typeof(val, name, pos, end);
                }
            },
            else => {},
        }
        switch (kind) {
            .Ident => {
                if (p := _.parent(key)) {
                    if (_.file.is_jsx_tag_of(p, key)) {
                        kind = ExprKind{ Binary: resolve_mod.BinaryData{
                            op: .Comma,
                            left: _.expression(key, ExprKind{ Other: {} }),
                            right: _.expression(key, kind),
                        } };
                    }
                }
            },
            else => {},
        }
        _.file.set_expr_kind(key, kind);
        const key_idx = key.idx();
        if (key_idx < _.file.expr_flags.items.len) {
            _.file.expr_flags.items[key_idx] &= FLAG_PARENTHESIZED;
        }
        _.file.add_flags(key, FLAG_WRITTEN_FOR_DEFINE);
    }
}

pub fn write_defined_paths(
    allocator: std.mem.Allocator,
    atoms: *Interner,
    bound: *const Bound,
    file: *DefineFileBuilder,
    paths: []const DefinedPathEntry,
    defined_this: []const ExprId,
    known_this: Atom,
): TreeChange! {
    if (paths.len == 0 && defined_this.len == 0) return .Unchanged;
    let writer = PathWriter{
        allocator: allocator,
        file: file,
        bound: bound,
        atoms: atoms,
        known_this: known_this,
    };
    for (this_expr of defined_this) {
        writer.file.set_expr_kind(this_expr, ExprKind{ Ident: known_this });
    }
    for (entry of paths) {
        writer.write_path(entry.key, entry.root, entry.members)?;
    }
    return .Changed;
}
