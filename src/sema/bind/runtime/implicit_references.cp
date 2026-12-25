// Source: bun-v1.5.0 src/sema/bind/runtime/implicit_references.rs | Eco: standalone
//! Resolves implicit runtime references for classic JSX pragmas and defined paths.

pub type Atom = u32; pub type ExprId = u32; pub type ScopeId = u32; pub type SymbolId = u32; pub type JsxId = u32;
pub const ATOM_NONE: Atom = 0; pub const KNOWN_REACT: Atom = 1; pub const SCOPE_NONE: ScopeId = 0xFFFF_FFFF;
pub enum JsxRuntimePragma: u8 { Classic, Automatic }
pub enum CommonJsVariable: u8 { Require, Filename, Dirname, Exports, Module }
pub enum ImplicitReferenceKind: u8 { JsxFactory, JsxFragment, DefinedPath }
pub enum ParentKind: u8 { None, Some }
pub union(enum) Binding { Free, Symbol: SymbolId, Arguments: u32, CommonJs: CommonJsVariable }
pub union(enum) MemberKey { Name: Atom, Other }
pub union(enum) ExprKind { Ident: Atom, ImportMeta, Jsx: JsxId, Other }
pub union(enum) NodeData { Expr: ExprId }
pub union(enum) DefineRoot { ImportMeta, Global: Atom }

pub struct MemberLookup { object: ExprId, key: MemberKey }
pub struct DefinePath { root: DefineRoot, members: []const Atom }
pub struct PathInPlace { path: DefinePath, first_name: Atom, is_in_bundle: bool, is_one_name: bool }
pub struct Found { binding: Binding, scope: ScopeId }
pub struct JsxPragmas { runtime: JsxRuntimePragma? = null, factory: Atom = ATOM_NONE, fragment_factory: Atom = ATOM_NONE }
pub struct RuntimeOptions { jsx_factory_root: Atom? = null, jsx_fragment_root: Atom? = null }
pub struct IdentScope { expr: ExprId, scope: ScopeId }
pub struct LoadedImportName { variable: Atom, key: Atom }
pub struct ImplicitReference { node: NodeData, kind: ImplicitReferenceKind, name: Atom, binding: Binding, member: Atom }

pub struct ImplicitReferenceBuf {
    ptr: ([*]ImplicitReference)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const ImplicitReference {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]ImplicitReference = undefined;
        return empty[0..0];
    }
    fn push(*_, item: ImplicitReference) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(ImplicitReference, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }
    ~init() { if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len = 0; _.cap = 0; }
}

pub struct HirView {
    ctx: *!? = null,
    member_key_fn: *const fn (*!?, ExprId) MemberLookup?,
    skip_type_assertions_fn: *const fn (*!?, ExprId) ExprId,
}

pub fn find_root_of_written_path(hir: HirView, path: ExprId, members: []const Atom): ExprId? {
    let cur = path;
    let i = members.len;
    while (i > 0) {
        i -= 1;
        const lookup_opt = hir.member_key_fn(hir.ctx, cur);
        if (lookup_opt == null) return null;
        const lookup = lookup_opt.?;
        switch (lookup.key) {
            .Name name => {
                if (name != members[i]) return null;
                cur = hir.skip_type_assertions_fn(hir.ctx, lookup.object);
            }
            .Other => return null,
        }
    }
    return cur;
}

pub struct ReferencePass {
    ctx: *!? = null, pragmas: JsxPragmas = JsxPragmas{}, options: RuntimeOptions = RuntimeOptions{},
    expr_count: usize = 0, jsx_count: usize = 0,
    names_in_place: []const PathInPlace = [], idents: []const IdentScope = [],
    references: ImplicitReferenceBuf = ImplicitReferenceBuf{},
    expr_kind_fn: *const fn (*!?, ExprId) ExprKind, expr_pos_fn: *const fn (*!?, ExprId) u32,
    expr_scope_fn: *const fn (*!?, ExprId) ScopeId?, parent_of_expr_fn: *const fn (*!?, ExprId) ParentKind,
    type_only_has_expr_fn: *const fn (*!?, ExprId, ScopeId) bool, jsx_has_tag_fn: *const fn (*!?, JsxId) bool,
    member_key_fn: *const fn (*!?, ExprId) MemberLookup?, skip_type_assertions_fn: *const fn (*!?, ExprId) ExprId,
    is_in_known_eval_fn: *const fn (*!?, u32) bool, is_replaced_by_parser_fn: *const fn (*!?, ExprId) bool,
    lookup_find_fn: *const fn (*!?, ScopeId, Atom, u32) Found, lookup_find_binding_fn: *const fn (*!?, ScopeId, Atom) Binding,
    atom_bytes_fn: *const fn (*!?, Atom) []const u8, atom_intern_fn: *const fn (*!?, []const u8) Atom,
    find_loaded_import_fn: *const fn (*!?, Atom) LoadedImportName?,

    fn resolve_classic_jsx(*_) {
        const is_classic = if (_.pragmas.runtime != null) _.pragmas.runtime.? == .Classic else _.options.jsx_factory_root != null;
        if (!is_classic || _.jsx_count == 0) return;
        const factory = _.jsx_root(_.pragmas.factory, _.options.jsx_factory_root);
        const fragment = _.jsx_root(_.pragmas.fragment_factory, _.options.jsx_fragment_root);
        let idx: usize = 0;
        while (idx < _.expr_count) : (idx += 1) {
            const e = idx as ExprId;
            const jsx_id = switch (_.expr_kind_fn(_.ctx, e)) { .Jsx j => j, .Ident, .ImportMeta, .Other => continue };
            const scope_opt = _.expr_scope_fn(_.ctx, e);
            const scope = scope_opt ?? SCOPE_NONE;
            const is_reached = _.parent_of_expr_fn(_.ctx, e) != .None && scope != SCOPE_NONE;
            if (!is_reached || _.type_only_has_expr_fn(_.ctx, e, scope)) continue;
            const node = NodeData{ Expr: e };
            _.add_implicit_reference(scope, factory, node, .JsxFactory);
            if (!_.jsx_has_tag_fn(_.ctx, jsx_id)) _.add_implicit_reference(scope, fragment, node, .JsxFragment);
        }
    }

    fn find_name_in_place(scope: ScopeId, in_place: PathInPlace, pos: u32): Found? {
        const found = _.lookup_find_fn(_.ctx, scope, in_place.first_name, pos);
        const is_seen = switch (found.binding) {
            .Free => false,
            .CommonJs cjs => if (cjs == .Require) !in_place.is_in_bundle
                else (!in_place.is_in_bundle || in_place.is_one_name || found.scope != 0),
            .Symbol, .Arguments => !in_place.is_in_bundle || in_place.is_one_name || found.scope != 0,
        };
        return if (is_seen) found else null;
    }

    fn scope_of_ident(target: ExprId): ScopeId? {
        for (entry of _.idents) { if (entry.expr == target) return entry.scope; }
        return null;
    }

    fn resolve_defined_paths(*_) {
        if (_.names_in_place.len == 0) return;
        const hir = HirView{ ctx: _.ctx, member_key_fn: _.member_key_fn, skip_type_assertions_fn: _.skip_type_assertions_fn };
        let idx: usize = 0;
        while (idx < _.expr_count) : (idx += 1) {
            const e = idx as ExprId;
            let last: Atom? = null;
            switch (_.expr_kind_fn(_.ctx, e)) {
                .Ident, .ImportMeta => { last = null; }
                .Jsx, .Other => {
                    const lookup_opt = _.member_key_fn(_.ctx, e);
                    if (lookup_opt == null) continue;
                    switch (lookup_opt.?.key) { .Name n => { last = n; } .Other => continue }
                }
            }
            const pos = _.expr_pos_fn(_.ctx, e);
            if (_.is_in_known_eval_fn(_.ctx, pos)) continue;
            for (in_place of _.names_in_place) {
                const mem_len = in_place.path.members.len;
                const mem_last: Atom? = if (mem_len > 0) in_place.path.members[mem_len - 1] else null;
                const ends_same = if (mem_last != null && last != null) mem_last.? == last.? else mem_last == null && last == null;
                if (!ends_same) continue;
                const root_opt = find_root_of_written_path(hir, e, in_place.path.members);
                if (root_opt == null) continue;
                const root = root_opt.?;
                let scope_opt: ScopeId? = null;
                switch (_.expr_kind_fn(_.ctx, root)) {
                    .ImportMeta => { if (in_place.path.root == .ImportMeta) scope_opt = _.expr_scope_fn(_.ctx, root); }
                    .Ident name => switch (in_place.path.root) {
                        .Global written => { if (name == written) scope_opt = _.scope_of_ident(root); }
                        .ImportMeta => {}
                    },
                    .Jsx, .Other => {}
                }
                if (scope_opt == null) continue;
                const scope = scope_opt.?;
                const is_free = switch (_.expr_kind_fn(_.ctx, root)) {
                    .Ident name => switch (_.lookup_find_binding_fn(_.ctx, scope, name)) {
                        .Free => true,
                        .CommonJs cjs => cjs == .Require || cjs == .Filename || cjs == .Dirname,
                        .Symbol, .Arguments => false,
                    },
                    .ImportMeta, .Jsx, .Other => true,
                };
                if (is_free && !_.is_replaced_by_parser_fn(_.ctx, root) && _.parent_of_expr_fn(_.ctx, e) != .None
                    && _.find_name_in_place(scope, in_place, pos) != null) {
                    _.add_implicit_reference(scope, in_place.first_name, NodeData{ Expr: e }, .DefinedPath);
                }
            }
        }
    }

    fn jsx_root(pragma: Atom, option: Atom?): Atom {
        if (pragma == ATOM_NONE) return option ?? KNOWN_REACT;
        const text = _.atom_bytes_fn(_.ctx, pragma);
        let end = text.len; let i: usize = 0;
        while (i < text.len) : (i += 1) { if (text[i] == '.') { end = i; break; } }
        return _.atom_intern_fn(_.ctx, text[0..end]);
    }

    fn add_implicit_reference(*_, scope: ScopeId, name: Atom, node: NodeData, kind: ImplicitReferenceKind) {
        let binding = _.lookup_find_binding_fn(_.ctx, scope, name);
        let member = ATOM_NONE;
        const is_free = switch (binding) { .Free => true, .Symbol, .Arguments, .CommonJs => false };
        if (is_free) {
            if (loaded := _.find_loaded_import_fn(_.ctx, name)) {
                binding = _.lookup_find_binding_fn(_.ctx, scope, loaded.variable);
                member = loaded.key;
            }
        }
        _.references.push(ImplicitReference{ node: node, kind: kind, name: name, binding: binding, member: member });
    }
}
