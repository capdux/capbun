// Source: bun-v1.5.0 src/sema/import_sites/jsx.rs | Eco: standalone
//! JSX import site classification, key attribute inspection, and static children analysis.

pub type Atom = u32;
pub type ExprId = u32;
pub type JsxId = u32;
pub type PropId = u32;
pub const KNOWN_KEY_ATOM: Atom = 1;

pub enum ImportSiteKind: u8 { JsxRuntime, JsxPackage }

pub struct AutomaticJsx { runtime_specifier: Atom, package_specifier: Atom, is_development: bool }
pub union(enum) JsxMode { Classic, Automatic: AutomaticJsx }

pub enum JsxImport: u8 {
    Jsx = 0,
    Jsxs = 1,
    JsxDev = 2,
    Fragment = 3,
    CreateElement = 4,

    fn siteKind(): ImportSiteKind {
        return switch (_) {
            .Jsx, .Jsxs, .JsxDev, .Fragment => .JsxRuntime,
            .CreateElement => .JsxPackage,
        };
    }

    fn exportName(): []const u8 {
        return switch (_) {
            .Jsx => "jsx",
            .Jsxs => "jsxs",
            .JsxDev => "jsxDEV",
            .Fragment => "Fragment",
            .CreateElement => "createElement",
        };
    }
}

pub const ALL_JSX_IMPORTS: [5]JsxImport = [ .Jsx, .Jsxs, .JsxDev, .Fragment, .CreateElement ];

pub struct JsxImportIter {
    set: JsxImportSet,
    index: usize = 0,

    fn next(*_): JsxImport? {
        while (_.index < 5) {
            const item = ALL_JSX_IMPORTS[_.index];
            _.index += 1;
            if (_.set.contains(item)) return item;
        }
        return null;
    }
}

pub struct JsxImportSet {
    bits: u8 = 0,

    fn contains(imp: JsxImport): bool {
        const shift: u3 = @intCast(@intFromEnum(imp));
        return (_.bits & (@as(u8, 1) << shift)) != 0;
    }

    fn iter(): JsxImportIter { return JsxImportIter{ set: _ }; }

    fn insert(*_, imp: JsxImport) {
        const shift: u3 = @intCast(@intFromEnum(imp));
        _.bits |= (@as(u8, 1) << shift);
    }

    fn isEmpty(): bool { return _.bits == 0; }
}

pub union(enum) JsxCallee { Factory, Import: JsxImport }

pub union(enum) KeyAttribute {
    Absent,
    BeforeAnySpread: PropId,
    AfterSpread: PropId,

    fn key(): PropId? {
        return switch (_) {
            .Absent => null,
            .BeforeAnySpread k => k,
            .AfterSpread k => k,
        };
    }
}

pub enum PropKind: u8 { Init, Spread, Other }
pub union(enum) PropKey { Name: Atom, Other }
pub struct Prop { kind: PropKind = .Other, key: PropKey = .Other, has_value: bool = false }
pub union(enum) ExprKind { Jsx: JsxId, Missing, Spread: ExprId, Other }
pub struct HirExpr { kind: ExprKind = .Other }

pub struct JsxElement {
    has_tag: bool = true,
    attrs_start: PropId = 0,
    attrs_len: u32 = 0,
    children: []const ExprId = [],
}

pub struct HirFileView {
    exprs: []const HirExpr = [],
    jsx: []const JsxElement = [],
    props: []const Prop = [],
    key_atom: Atom = KNOWN_KEY_ATOM,
}

pub const HasParentFn = *const fn (*!?, ExprId) bool;
pub const IsDeadExprFn = *const fn (*!?, ExprId) bool;

pub struct BoundView {
    ctx: *!? = null,
    has_parent_fn: HasParentFn,
    fn hasParent(e: ExprId): bool { return _.has_parent_fn(_.ctx, e); }
}

pub struct DecisionsView {
    ctx: *!? = null,
    is_dead_expr_fn: IsDeadExprFn,
    fn isDeadExpr(e: ExprId): bool { return _.is_dead_expr_fn(_.ctx, e); }
}

pub fn isNamedKey(attribute: Prop, key_atom: Atom): bool {
    if (attribute.kind != .Init) return false;
    return switch (attribute.key) { .Name atom => atom == key_atom, .Other => false };
}

pub fn jsxCallee(hir: HirFileView, mode: JsxMode, jsx: JsxId): JsxCallee {
    const automatic: AutomaticJsx = switch (mode) {
        .Classic => return .Factory,
        .Automatic a => a,
    };
    const is_after_spread = switch (findKeyAttribute(hir, jsx)) { .AfterSpread => true, else => false };
    const imp: JsxImport = if (is_after_spread)
        .CreateElement
    else if (automatic.is_development)
        .JsxDev
    else if (hasStaticChildren(hir, jsx))
        .Jsxs
    else
        .Jsx;
    return JsxCallee{ Import: imp };
}

pub fn collectJsxImports(hir: HirFileView, bound: BoundView, decisions: DecisionsView, mode: JsxMode): JsxImportSet {
    let imports = JsxImportSet{};
    const is_classic = switch (mode) { .Classic => true, else => false };
    if (is_classic || hir.jsx.len == 0) return imports;
    let index: usize = 0;
    while (index < hir.exprs.len) : (index += 1) {
        const jsx: JsxId = switch (hir.exprs[index].kind) { .Jsx j => j, else => continue };
        const e: ExprId = @intCast(index);
        if (!bound.hasParent(e) || decisions.isDeadExpr(e)) continue;
        switch (jsxCallee(hir, mode, jsx)) {
            .Import imp => imports.insert(imp),
            .Factory => {},
        }
        const jsx_idx: usize = @intCast(jsx);
        if (!hir.jsx[jsx_idx].has_tag) imports.insert(.Fragment);
    }
    return imports;
}

pub fn findKeyAttribute(hir: HirFileView, jsx: JsxId): KeyAttribute {
    const jsx_idx: usize = @intCast(jsx);
    const elem = hir.jsx[jsx_idx];
    let found: KeyAttribute = .Absent;
    let has_spread = false;
    let i: u32 = 0;
    while (i < elem.attrs_len) : (i += 1) {
        const id: PropId = elem.attrs_start + i;
        const prop_idx: usize = @intCast(id);
        const attribute = hir.props[prop_idx];
        if (attribute.kind == .Spread) {
            has_spread = true;
        } else if (isNamedKey(attribute, hir.key_atom) && attribute.has_value) {
            found = if (has_spread) KeyAttribute{ AfterSpread: id } else KeyAttribute{ BeforeAnySpread: id };
        }
    }
    return found;
}

pub fn isIgnoredKey(hir: HirFileView, attribute: PropId): bool {
    const prop_idx: usize = @intCast(attribute);
    const prop = hir.props[prop_idx];
    return isNamedKey(prop, hir.key_atom) && !prop.has_value;
}

pub struct JsxChildrenIter {
    hir: HirFileView,
    ids: []const ExprId,
    index: usize = 0,

    fn next(*_): ExprId? {
        while (_.index < _.ids.len) {
            const id = _.ids[_.index];
            _.index += 1;
            const expr_idx: usize = @intCast(id);
            const is_missing = switch (_.hir.exprs[expr_idx].kind) { .Missing => true, else => false };
            if (!is_missing) return id;
        }
        return null;
    }
}

pub fn jsxChildren(hir: HirFileView, jsx: JsxId): JsxChildrenIter {
    const jsx_idx: usize = @intCast(jsx);
    return JsxChildrenIter{ hir: hir, ids: hir.jsx[jsx_idx].children };
}

pub fn hasStaticChildren(hir: HirFileView, jsx: JsxId): bool {
    let it = jsxChildren(hir, jsx);
    const first = it.next() ?? return false;
    if (it.next() != null) return true;
    const first_idx: usize = @intCast(first);
    return switch (hir.exprs[first_idx].kind) { .Spread => true, else => false };
}
