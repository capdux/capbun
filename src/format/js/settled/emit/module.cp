// Source: bun-v1.5.0 src/format/js/settled/emit/module.rs | Eco: standalone

pub const NodeId = u32;
pub const NONE_ID: NodeId = 0;

pub const FLAG_TYPE_ONLY: u16 = 1 << 0;
pub const FLAG_COMMENT: u16 = 1 << 1;
pub const FLAG_DECLARATION: u16 = 1 << 2;

pub enum ModNodeKind: u8 { Interface, Var, Other }
pub enum ModOpKind: u8 { Str, Other }

pub struct ModNode {
    kind: ModNodeKind = .Other,
    op: ModOpKind = .Other,
    flags: u16 = 0,
    len: u32 = 0,
    parent: NodeId = 0,
    a: NodeId = 0,
    b: NodeId = 0,
    c: NodeId = 0,
    d: NodeId = 0,

    fn has(mask: u16): bool { return (_.flags & mask) != 0; }
}

pub struct ModuleEmitterVTable {
    node: *const fn (*!, NodeId) ModNode,
    list: *const fn (*!, NodeId) []const NodeId,
    token: *const fn (*!, []const u8) void,
    keyword: *const fn (*!, []const u8) void,
    space: *const fn (*!) void,
    semicolon: *const fn (*!) void,
    source_of: *const fn (*!, NodeId) void,
    string: *const fn (*!, NodeId) void,
    statement: *const fn (*!, NodeId) void,
    expr: *const fn (*!, NodeId) void,
    give_up: *const fn (*!) void,
    comma_separated_specifiers: *const fn (*!, NodeId, bool) void,
    has_bracket_spacing: *const fn (*!) bool,
    has_sort_imports: *const fn (*!) bool,
}

/// Emits settled ES module `import` / `export` declarations via the emitter vtable.
pub struct ModuleEmitter {
    ctx: *!,
    vt: *const ModuleEmitterVTable!,

    fn node(id: NodeId): ModNode { return unsafe { _.vt.node(_.ctx, id) }; }
    fn list(id: NodeId): []const NodeId { return unsafe { _.vt.list(_.ctx, id) }; }
    fn token(*_, text: []const u8) { unsafe { _.vt.token(_.ctx, text); } }
    fn tokenIf(*_, cond: bool, text: []const u8) { if (cond) _.token(text); }
    fn keyword(*_, text: []const u8) { unsafe { _.vt.keyword(_.ctx, text); } }
    fn space(*_) { unsafe { _.vt.space(_.ctx); } }
    fn semicolon(*_) { unsafe { _.vt.semicolon(_.ctx); } }
    fn sourceOf(*_, id: NodeId) { unsafe { _.vt.source_of(_.ctx, id); } }
    fn string(*_, id: NodeId) { unsafe { _.vt.string(_.ctx, id); } }
    fn statement(*_, id: NodeId) { unsafe { _.vt.statement(_.ctx, id); } }
    fn expr(*_, id: NodeId) { unsafe { _.vt.expr(_.ctx, id); } }
    fn giveUp(*_) { unsafe { _.vt.give_up(_.ctx); } }

    fn specifier(*_, id: NodeId) {
        const n = _.node(id);
        _.tokenIf(n.has(FLAG_TYPE_ONLY), "type ");
        _.sourceOf(n.a);
        if (n.b != NONE_ID) {
            _.space();
            _.keyword("as");
            _.sourceOf(n.b);
        }
    }

    fn specifiers(*_, id: NodeId, are_alone: bool) {
        const has_space = unsafe { _.vt.has_bracket_spacing(_.ctx) };
        _.token("{");
        const items = _.list(id);
        const items_len = items.len;
        const first_item: NodeId = if (items_len > 0) items[0] else NONE_ID;
        const has_comment = _.node(id).has(FLAG_COMMENT);
        if (items_len == 1 && are_alone && !has_comment) {
            _.tokenIf(has_space, " ");
            _.specifier(first_item);
            _.tokenIf(has_space, " ");
        } else if (items_len > 0) {
            unsafe { _.vt.comma_separated_specifiers(_.ctx, id, has_space); }
        }
        _.token("}");
    }

    fn sourceAndSemicolon(*_, source: NodeId) {
        _.string(source);
        const attrs = _.list(_.node(source).parent);
        const attrs_len = attrs.len;
        const first_attr: NodeId = if (attrs_len == 1) attrs[0] else NONE_ID;
        if (attrs_len == 1) {
            const has_space = unsafe { _.vt.has_bracket_spacing(_.ctx) };
            _.token(" with {");
            _.tokenIf(has_space, " ");
            _.token("type: ");
            _.string(first_attr);
            _.tokenIf(has_space, " ");
            _.token("}");
        }
        _.semicolon();
    }

    fn importDeclaration(*_, id: NodeId) {
        const n = _.node(id);
        if ((n.has(FLAG_COMMENT) || n.len > 0) && unsafe { _.vt.has_sort_imports(_.ctx) }) {
            _.giveUp();
            return;
        }
        _.token("import ");
        _.tokenIf(n.has(FLAG_TYPE_ONLY), "type ");
        if (n.a != NONE_ID) {
            _.sourceOf(n.a);
            if (n.b != NONE_ID || _.node(n.c).len > 0) _.keyword(",");
        }
        if (n.b != NONE_ID) {
            _.token("* as ");
            _.sourceOf(n.b);
        } else if (n.c != NONE_ID && (n.a == NONE_ID || _.node(n.c).len > 0)) {
            _.specifiers(n.c, n.a == NONE_ID);
        }
        _.tokenIf(n.op != .Str, " from ");
        _.sourceAndSemicolon(n.d);
    }

    fn exportNamedDeclaration(*_, id: NodeId) {
        const n = _.node(id);
        _.token("export ");
        _.tokenIf(n.has(FLAG_TYPE_ONLY), "type ");
        _.specifiers(n.c, true);
        if (n.d == NONE_ID) { _.semicolon(); return; }
        _.space();
        _.keyword("from");
        _.sourceAndSemicolon(n.d);
    }

    fn exportAllDeclaration(*_, id: NodeId) {
        const n = _.node(id);
        _.keyword("export");
        _.tokenIf(n.has(FLAG_TYPE_ONLY), "type ");
        _.keyword("*");
        if (n.a != NONE_ID) { _.keyword("as"); _.sourceOf(n.a); _.space(); }
        _.keyword("from");
        _.sourceAndSemicolon(n.d);
    }

    fn exportDefaultDeclaration(*_, id: NodeId) {
        const value = _.node(id).a;
        _.token("export default ");
        if (_.node(value).has(FLAG_DECLARATION) || _.node(value).kind == .Interface) {
            _.statement(value);
            return;
        }
        _.expr(value);
        _.semicolon();
    }

    fn exportedDeclaration(*_, id: NodeId) {
        const declaration = _.node(id).a;
        _.keyword("export");
        _.statement(declaration);
        if (_.node(declaration).kind == .Var) _.semicolon();
    }
}
