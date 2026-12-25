// Source: bun-v1.5.0 src/sema/check/aot/early_errors/classes.rs | Eco: standalone

pub type FileId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type MemberId = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type Node = u32;
pub type Atom = u32;
pub type Flags = u32;
pub type Span = u64;

pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const RARE_NOTABLE_CLASS_MEMBER: u32 = 1 << 0;
pub const FLAGS_GENERATOR: Flags = 1 << 0;
pub const FLAGS_AMBIENT: Flags = 1 << 1;
pub const FLAGS_ABSTRACT: Flags = 1 << 2;
pub const FLAGS_ACCESSOR: Flags = 1 << 3;
pub const FLAGS_STATIC: Flags = 1 << 4;
pub const KNOWN_PROTOTYPE: Atom = 1;
pub const KNOWN_CONSTRUCTOR: Atom = 2;

pub enum DiagnosticClass: u8 { EarlyError, TypeScriptGrammar, Semantic }
pub enum FnOwnerKind: u8 { None, Member, Type, Expr, Stmt }
pub enum FnKind: u8 { Decl, Expr, Arrow, Constructor, Method, Getter, Setter, StaticBlock, CallSignature, ConstructSignature, FunctionType, ConstructorType, IndexSignature }
pub enum MemberKind: u8 { Property, Method, Getter, Setter, Constructor, StaticBlock, CallSignature, ConstructSignature, IndexSignature }
pub enum ModifierKind: u8 { Decorator, Other }
pub union(enum) ClassOwner { Expr: ExprId, Stmt: StmtId }
pub union(enum) MemberOwner { None: void, Class: ClassId, Other: void }
pub union(enum) PropKey { Name: Atom, Private: Atom, Other: void }

pub struct FnInfo { kind: FnKind = .Decl, flags: Flags = 0 }
pub struct ClassInfo { members: []const MemberId = [] }
pub struct MemberInfo { kind: MemberKind = .Property, flags: Flags = 0, func: FnId = ID_NONE, key: PropKey = .Other, name_pos: u32 = 0, modifiers: []const ModifierKind = [] }

pub struct HirClassesView {
    ctx: *!? = null,
    rare_syntax: u32 = 0,
    fns: []const FnInfo = [],
    classes: []const ClassInfo = [],
    members: []const MemberInfo = [],
    node_of_member: *const fn (*!?, MemberId) Node,
    name_of_node: *const fn (*!?, Node) Node,
    parent_of_node: *const fn (*!?, Node) Node,
    is_ambient: *const fn (*!?, Node) bool,
    is_instance_constructor_name: *const fn (*!?, MemberId) bool,
    has_literal_property_name: *const fn (*!?, MemberId) bool,
}
pub struct BoundClassesView {
    fn_owners: []const FnOwnerKind = [],
    class_owners: []const ClassOwner = [],
    member_owners: []const MemberOwner = [],
}

pub struct ClassEarlyErrorChecker {
    ctx: *!? = null,
    hir_of: *const fn (*!?, FileId) HirClassesView,
    bound_of: *const fn (*!?, FileId) BoundClassesView,
    check_grammar_function_like_declaration: *const fn (*!?, FileId, FnId),
    check_grammar_method: *const fn (*!?, FileId, FnId),
    check_grammar_accessor: *const fn (*!?, FileId, FnId),
    check_grammar_modifiers_of_member: *const fn (*!?, FileId, MemberId),
    check_grammar_computed_property_name: *const fn (*!?, FileId, PropKey),
    check_private_identifiers: *const fn (*!?, FileId),
    early_error_on_node: *const fn (*!?, FileId, Node, u32),
    early_error_at_bytes: *const fn (*!?, Span, u32, []const u8),
    span_of_token: *const fn (*!?, FileId, u32) Span,
    is_instance_constructor_implementation: *const fn (*!?, FileId, MemberId) bool,
    report_static_property_name_conflict_early: *const fn (*!?, FileId, MemberId, Atom),

    fn check_function_early_errors(*_, file: FileId) {
        const hir = _.hir_of(_.ctx, file);
        const bound = _.bound_of(_.ctx, file);
        let i: usize = 0;
        while (i < hir.fns.len) : (i += 1) {
            switch (bound.fn_owners[i]) {
                .None, .Member, .Type => continue,
                .Expr, .Stmt => {}
            }
            const f: FnId = @intCast(i);
            switch (hir.fns[i].kind) {
                .Decl, .Expr, .Arrow, .Constructor => _.check_grammar_function_like_declaration(_.ctx, file, f),
                .Method => _.check_grammar_method(_.ctx, file, f),
                .Getter, .Setter => {
                    _.check_grammar_function_like_declaration(_.ctx, file, f);
                    _.check_grammar_accessor(_.ctx, file, f);
                }
                .StaticBlock, .CallSignature, .ConstructSignature, .FunctionType, .ConstructorType, .IndexSignature => {}
            }
        }
    }

    fn check_class_early_errors(*_, file: FileId) {
        const hir = _.hir_of(_.ctx, file);
        const bound = _.bound_of(_.ctx, file);
        const has_notable_member = (hir.rare_syntax & RARE_NOTABLE_CLASS_MEMBER) != 0;
        let i: usize = 0;
        while (i < hir.classes.len) : (i += 1) {
            let is_reached = false;
            switch (bound.class_owners[i]) {
                .Expr e => is_reached = e != ID_NONE,
                .Stmt s => is_reached = s != ID_NONE,
            }
            if (!is_reached) continue;
            const c: ClassId = @intCast(i);
            for (m of hir.classes[i].members) {
                if (is_member_of_class(bound.member_owners[m], c)) _.check_class_member_early_errors(file, m);
            }
            if (has_notable_member) _.check_class_member_names(file, c);
        }
        if (has_notable_member) _.check_private_identifiers(_.ctx, file);
    }

    fn check_class_member_early_errors(*_, file: FileId, m: MemberId) {
        const hir = _.hir_of(_.ctx, file);
        const member = hir.members[m];
        if (member.modifiers.len > 0) _.check_grammar_modifiers_of_member(_.ctx, file, m);
        const func = member.func;
        switch (member.kind) {
            .Property => {
                _.check_grammar_computed_property_name(_.ctx, file, member.key);
                _.check_decorated_private_declaration(file, m);
            }
            .Method => {
                if (func == ID_NONE) return;
                _.check_grammar_method(_.ctx, file, func);
                _.check_grammar_computed_property_name(_.ctx, file, member.key);
                if ((hir.fns[func].flags & FLAGS_GENERATOR) != 0 && hir.is_instance_constructor_name(hir.ctx, m)) {
                    _.early_error_on_node(_.ctx, file, hir.name_of_node(hir.ctx, hir.node_of_member(hir.ctx, m)), 1368);
                }
            }
            .Getter, .Setter => {
                if (func == ID_NONE) return;
                _.check_grammar_function_like_declaration(_.ctx, file, func);
                _.check_grammar_accessor(_.ctx, file, func);
                _.check_grammar_computed_property_name(_.ctx, file, member.key);
                if (hir.is_instance_constructor_name(hir.ctx, m)) {
                    _.early_error_on_node(_.ctx, file, hir.name_of_node(hir.ctx, hir.node_of_member(hir.ctx, m)), 1341);
                }
            }
            .Constructor => { if (func != ID_NONE) _.check_grammar_function_like_declaration(_.ctx, file, func); }
            .StaticBlock, .CallSignature, .ConstructSignature, .IndexSignature => {}
        }
    }

    /// `@decorator declare #x`: there is no field that the decorator could be given.
    fn check_decorated_private_declaration(*_, file: FileId, m: MemberId) {
        const hir = _.hir_of(_.ctx, file);
        const member = hir.members[m];
        let modifier: []const u8 = "";
        if ((member.flags & FLAGS_AMBIENT) != 0) modifier = "declare"
        else if ((member.flags & FLAGS_ABSTRACT) != 0) modifier = "abstract"
        else return;
        let is_private = false;
        switch (member.key) { .Private => is_private = true, else => {} }
        let has_decorator = false;
        for (mod of member.modifiers) { if (mod == .Decorator) { has_decorator = true; break; } }
        if (is_private && (member.flags & FLAGS_ACCESSOR) == 0 && has_decorator
            && !hir.is_ambient(hir.ctx, hir.parent_of_node(hir.ctx, hir.node_of_member(hir.ctx, m))))
        {
            _.early_error_at_bytes(_.ctx, _.span_of_token(_.ctx, file, member.name_pos), 18019, modifier);
        }
    }

    fn check_class_member_names(*_, file: FileId, c: ClassId) {
        const hir = _.hir_of(_.ctx, file);
        const bound = _.bound_of(_.ctx, file);
        let ctor_count: usize = 0;
        for (m of hir.classes[c].members) {
            if (is_member_of_class(bound.member_owners[m], c) && _.is_instance_constructor_implementation(_.ctx, file, m)) ctor_count += 1;
        }
        const has_dup_ctor = ctor_count > 1;
        for (m of hir.classes[c].members) {
            if (!is_member_of_class(bound.member_owners[m], c)) continue;
            if (has_dup_ctor && _.is_instance_constructor_implementation(_.ctx, file, m)) {
                _.early_error_on_node(_.ctx, file, hir.node_of_member(hir.ctx, m), 2392);
            }
            const member = hir.members[m];
            if ((member.flags & FLAGS_STATIC) != 0 && is_prop_name(member.key, KNOWN_PROTOTYPE)
                && hir.has_literal_property_name(hir.ctx, m) && !hir.is_ambient(hir.ctx, hir.node_of_member(hir.ctx, m))
                && (member.kind == .Property || member.kind == .Method || member.kind == .Getter || member.kind == .Setter))
            {
                _.report_static_property_name_conflict_early(_.ctx, file, m, KNOWN_PROTOTYPE);
            }
            if (member.kind == .Property && is_prop_name(member.key, KNOWN_CONSTRUCTOR) && hir.has_literal_property_name(hir.ctx, m)) {
                _.early_error_on_node(_.ctx, file, hir.name_of_node(hir.ctx, hir.node_of_member(hir.ctx, m)), 18006);
            }
        }
    }
}

fn is_member_of_class(owner: MemberOwner, c: ClassId): bool {
    switch (owner) { .Class cid => return cid == c, else => return false }
}
fn is_prop_name(key: PropKey, target: Atom): bool {
    switch (key) { .Name atom => return atom == target, else => return false }
}
