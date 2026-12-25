// Source: bun-v1.5.0 src/sema/hir/module_syntax.rs | Eco: standalone
//! Module-level HIR syntax queries: import attributes, loaded imports, exports, and type-only checks.

pub type StmtId = u32;
pub type ExprId = u32;
pub type ImportId = u32;
pub type ExportId = u32;
pub type Atom = u32;

pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const ATOM_NONE: Atom = 0xFFFF_FFFF;
pub const KNOWN_DEFAULT: Atom = 0;
pub const RARE_TOP_LEVEL_AWAIT: u32 = 1 << 0;
pub const FLAG_EXPORT: u32 = 1 << 0;

pub struct Range { start: u32 = 0, len: u32 = 0 }
pub struct ExportStarAttr { stmt: StmtId = 0, expr: ExprId = EXPR_NONE }
pub struct LoadedImportName { loaded_as: Atom = ATOM_NONE, key: Atom = ATOM_NONE }
pub enum PropKind: u8 { Init, Spread, Other }
pub union(enum) PropKey { Name: Atom, Computed: ExprId, Other }
pub struct Prop { kind: PropKind = .Other, key: PropKey = .Other, value: ExprId = EXPR_NONE }
pub union(enum) ExprKind { String: Atom, Object: Range, Other }
pub struct ImportSpec { local: Atom = ATOM_NONE, imported: Atom = ATOM_NONE, type_only: bool = false }
pub struct ExportSpec { type_only: bool = false }
pub struct ImportDecl {
    attributes: ExprId = EXPR_NONE, loaded_as: Atom = ATOM_NONE,
    default_atom: Atom = ATOM_NONE, namespace: Atom = ATOM_NONE,
    named: Range = Range{}, type_only: bool = false,
}
pub struct ExportDecl { attributes: ExprId = EXPR_NONE, items: Range = Range{}, type_only: bool = false }
pub union(enum) StmtKind {
    Import: ImportId, ExportNamed: ExportId, ExportStar, ExportDefault,
    ExportAsNamespace, Var, DeclWithFlags: u32, Other,
}

pub const StmtModifiersFlagsFn = *const fn (*!?, StmtId) u32;
pub const MentionBitFn = *const fn ([]const u8) u32;

pub struct FileInView {
    ctx: *!? = null,
    stmts: []const StmtKind = [],
    exprs: []const ExprKind = [],
    props: []const Prop = [],
    imports: []const ImportDecl = [],
    import_specs: []const ImportSpec = [],
    exports: []const ExportDecl = [],
    export_specs: []const ExportSpec = [],
    export_star_attributes: []const ExportStarAttr = [],
    mentioned: []const u64 = [],
    rare_syntax: u32 = 0,
    stmt_modifiers_flags_fn: StmtModifiersFlagsFn? = null,
    mention_bit_fn: MentionBitFn? = null,

    fn statementImportAttributes(stmt: StmtId): ExprId {
        const idx: usize = @intCast(stmt);
        if (idx >= _.stmts.len) return EXPR_NONE;
        return switch (_.stmts[idx]) {
            .Import imp => _.imports[@as(usize, @intCast(imp))].attributes,
            .ExportNamed exp => _.exports[@as(usize, @intCast(exp))].attributes,
            .ExportStar => {
                let lo: usize = 0;
                let hi = _.export_star_attributes.len;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    const entry = _.export_star_attributes[mid];
                    if (entry.stmt == stmt) return entry.expr;
                    if (entry.stmt < stmt) lo = mid + 1 else hi = mid;
                }
                return EXPR_NONE;
            },
            else => EXPR_NONE,
        };
    }

    fn importAttribute(attributes: ExprId, key: Atom): Atom? {
        const value = _.importAttributeValue(attributes, key) ?? return null;
        const idx: usize = @intCast(value);
        if (idx >= _.exprs.len) return null;
        return switch (_.exprs[idx]) { .String text => text, else => null };
    }

    fn importAttributeValue(attributes: ExprId, key: Atom): ExprId? {
        const idx: usize = @intCast(attributes);
        if (idx >= _.exprs.len) return null;
        const props = switch (_.exprs[idx]) { .Object r => r, else => return null };
        let found: ExprId? = null;
        const s: usize = @intCast(props.start);
        for (prop of _.props[s .. s + @as(usize, @intCast(props.len))]) {
            if (prop.kind == .Spread) { found = null; continue; }
            switch (prop.key) {
                .Computed => found = null,
                .Name name => { if (name == key) { found = if (prop.kind == .Init) prop.value else null; } },
                .Other => {},
            }
        }
        return found;
    }

    /// True if `key` is constant: every property is `name: value` and exactly one is `key` with a string.
    fn isImportAttributeSettled(attributes: ExprId, key: Atom): bool {
        const idx: usize = @intCast(attributes);
        if (idx >= _.exprs.len) return false;
        const props = switch (_.exprs[idx]) { .Object r => r, else => return false };
        let found: usize = 0;
        const s: usize = @intCast(props.start);
        for (prop of _.props[s .. s + @as(usize, @intCast(props.len))]) {
            if (prop.kind != .Init) return false;
            const name = switch (prop.key) { .Name n => n, else => return false };
            if (name == key) {
                found += 1;
                const vi: usize = @intCast(prop.value);
                if (vi >= _.exprs.len) return false;
                switch (_.exprs[vi]) { .String => {}, else => return false }
            }
        }
        return found == 1;
    }

    fn findNameOfLoadedImport(name: Atom): LoadedImportName? {
        for (it of _.imports) {
            if (it.loaded_as == ATOM_NONE) continue;
            if (it.default_atom == name) return LoadedImportName{ loaded_as: it.loaded_as, key: KNOWN_DEFAULT };
            if (it.namespace == name) return LoadedImportName{ loaded_as: it.loaded_as, key: ATOM_NONE };
            const s: usize = @intCast(it.named.start);
            for (spec of _.import_specs[s .. s + @as(usize, @intCast(it.named.len))]) {
                if (spec.local == name) return LoadedImportName{ loaded_as: it.loaded_as, key: spec.imported };
            }
        }
        return null;
    }

    fn mayMention(text: []const u8): bool {
        let bit: u32 = 0;
        if (f := _.mention_bit_fn) bit = f(text);
        const word_idx: usize = @as(usize, @intCast(bit)) / 64;
        if (word_idx >= _.mentioned.len) return true;
        const shift: u6 = @intCast(bit % 64);
        return ((_.mentioned[word_idx] >> shift) & 1) != 0;
    }

    fn hasTopLevelAwait(): bool { return (_.rare_syntax & RARE_TOP_LEVEL_AWAIT) != 0; }

    fn isExportDeclaration(stmt: StmtId): bool {
        const idx: usize = @intCast(stmt);
        if (idx >= _.stmts.len) return false;
        let flags: u32 = 0;
        switch (_.stmts[idx]) {
            .ExportNamed, .ExportStar, .ExportDefault, .ExportAsNamespace => return true,
            .Var => { if (f := _.stmt_modifiers_flags_fn) { flags = f(_.ctx, stmt); } },
            .DeclWithFlags fl => flags = fl,
            else => {},
        }
        return (flags & FLAG_EXPORT) != 0;
    }

    fn isTypeOnlyImport(imp: ImportId): bool {
        const it = _.imports[@as(usize, @intCast(imp))];
        if (it.type_only) return true;
        if (it.default_atom != ATOM_NONE || it.namespace != ATOM_NONE || it.named.len == 0) return false;
        const s: usize = @intCast(it.named.start);
        for (spec of _.import_specs[s .. s + @as(usize, @intCast(it.named.len))]) {
            if (!spec.type_only) return false;
        }
        return true;
    }

    fn isTypeOnlyExport(exp: ExportId): bool {
        const it = _.exports[@as(usize, @intCast(exp))];
        if (it.type_only) return true;
        if (it.items.len == 0) return false;
        const s: usize = @intCast(it.items.start);
        for (spec of _.export_specs[s .. s + @as(usize, @intCast(it.items.len))]) {
            if (!spec.type_only) return false;
        }
        return true;
    }
}
