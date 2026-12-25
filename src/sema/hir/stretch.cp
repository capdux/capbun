// Source: bun-v1.5.0 src/sema/hir/stretch.rs | Eco: standalone
//! Statements of a declaration file parsed in parallel into an isolated `FileBuilder`,
//! then shifted and appended into the main `FileBuilder` with exact index relocation.

pub type Atom = u32;
pub const ATOM_NONE: Atom = 0;
pub const ID_NONE: u32 = 0xFFFF_FFFF;

pub struct TextRange { pos: u32 = 0, end: u32 = 0 }
pub const NOWHERE: TextRange = TextRange{ pos: 0, end: 0 };
pub enum IdOf: u8 { Unknown, Expr, Stmt, Type, List, Nothing }

pub struct IdSpan {
    start: u32 = 0, len: u32 = 0,
    fn moved(delta: u32): IdSpan { return if (_.start == 0) _ else IdSpan{ start: _.start +% delta, len: _.len }; }
}

pub struct IdList {
    start: u32 = 0, len: u32 = 0,
    fn moved(by: Shift): IdList { return if (_.start == 0) _ else IdList{ start: _.start +% by.ids, len: _.len }; }
}

pub struct ListAt {
    at: u32 = 0,
    fn isEmpty(): bool { return _.at == 0; }
    fn moved(by: Shift): ListAt { return if (_.at == 0) _ else ListAt{ at: _.at +% by.ids }; }
}

fn moveId(id: u32, delta: u32): u32 { return if (id == ID_NONE) id else id +% delta; }

pub struct Shift {
    ids: u32 = 0, exprs: u32 = 0, stmts: u32 = 0, types: u32 = 0, pats: u32 = 0, fns: u32 = 0,
    classes: u32 = 0, interfaces: u32 = 0, aliases: u32 = 0, enums: u32 = 0, modules: u32 = 0,
    imports: u32 = 0, import_equals: u32 = 0, exports: u32 = 0, mapped: u32 = 0,
    pat_props: u32 = 0, pat_elems: u32 = 0, params: u32 = 0, type_params: u32 = 0,
    enum_members: u32 = 0, members: u32 = 0, var_decls: u32 = 0, import_specs: u32 = 0,
    export_specs: u32 = 0, tuple_elems: u32 = 0, modifiers: u32 = 0, names: u32 = 0,
    numbers: u32 = 0, expr_flags: u32 = 0, specifier_uses: u32 = 0,
    keyword_identifier_positions: u32 = 0, bigint_names: u32 = 0, parens: u32 = 0,
    modifiers_of_stmts: u32 = 0,
}

pub const PLACEHOLDERS: Shift = Shift{
    ids: 1, pat_props: 1, pat_elems: 1, params: 1, type_params: 1, enum_members: 1,
    members: 1, var_decls: 1, import_specs: 1, export_specs: 1, tuple_elems: 1, modifiers: 1, names: 1,
};

pub enum NameKind: u8 { Identifier, StringLiteral, NumericLiteral, Computed }
pub enum MemberKind: u8 { Property, Method, Getter, Setter, Constructor, CallSignature, ConstructSignature, IndexSignature, StaticBlock }
pub enum VarKind: u8 { Var, Let, Const }
pub enum TupleMemberType: u8 { Plain, Optional, Rest }
pub enum TupleElemForm: u8 { Required, Optional, Rest }
pub enum FnBody: u8 { None, Expr, Block }

pub union(enum) PropKey {
    None, Name: Atom, Private: Atom, Computed: u32,
    fn moved(by: Shift): PropKey {
        return switch (_) { .None => .None, .Name a => .Name(a), .Private a => .Private(a), .Computed e => .Computed(moveId(e, by.exprs)) };
    }
}

pub union(enum) ModifierKind {
    Keyword: u32, Decorator: u32,
    fn moved(by: Shift): ModifierKind {
        return switch (_) { .Keyword k => .Keyword(k), .Decorator e => .Decorator(moveId(e, by.exprs)) };
    }
}

pub union(enum) PatKind {
    Missing, Ident: Atom, Object: IdSpan, Array: IdSpan,
    fn moved(by: Shift): PatKind {
        return switch (_) {
            .Missing => .Missing, .Ident a => .Ident(a),
            .Object props => .Object(props.moved(by.pat_props)),
            .Array elems => .Array(elems.moved(by.pat_elems)),
        };
    }
}

pub union(enum) ImportEqualsTarget {
    Require: Atom, Entity: IdSpan,
    fn moved(by: Shift): ImportEqualsTarget {
        return switch (_) { .Require a => .Require(a), .Entity names => .Entity(names.moved(by.names)) };
    }
}

pub struct BigIntLitData { text: Atom = 0, negative: bool = false }
pub struct HeritageType { expr: u32 = ID_NONE, args: IdList = IdList{} }
pub struct RefType { name: IdSpan = IdSpan{}, args: IdList = IdList{} }
pub struct TemplateType { types: IdList = IdList{}, texts: IdList = IdList{} }
pub struct CondType { check: u32 = ID_NONE, ext: u32 = ID_NONE, yes: u32 = ID_NONE, no: u32 = ID_NONE }
pub struct IndexedAccessType { obj: u32 = ID_NONE, index: u32 = ID_NONE }
pub struct JsDocType { ty: u32 = ID_NONE, kind: u8 = 0, fixity: u8 = 0 }
pub struct TypeofType { name: IdSpan = IdSpan{}, args: IdList = IdList{}, has_type_arguments: bool = false, expr: u32 = ID_NONE }
pub struct ImportType { spec: Atom = 0, name: IdSpan = IdSpan{}, args: IdList = IdList{}, is_typeof: bool = false, mode: u8 = 0, attributes: u32 = ID_NONE }
pub struct PredicateType { param: Atom = 0, ty: u32 = ID_NONE, asserts: bool = false }

pub union(enum) TypeNodeKind {
    Error, Keyword: u8, StringLit: Atom, BigIntLit: BigIntLitData, BoolLit: bool, UniqueSymbol,
    Heritage: HeritageType, Ref: RefType, NumberLit: u32, Template: TemplateType,
    Array: u32, Tuple: IdSpan, Union: IdList, Intersection: IdList, Fn: u32, Object: IdSpan,
    Cond: CondType, Infer: u32, Mapped: u32, IndexedAccess: IndexedAccessType,
    Keyof: u32, Readonly: u32, Unique: u32, JSDoc: JsDocType, Typeof: TypeofType,
    Import: ImportType, Predicate: PredicateType,

    fn moved(by: Shift): TypeNodeKind {
        return switch (_) {
            .Error, .Keyword, .StringLit, .BigIntLit, .BoolLit, .UniqueSymbol => _,
            .Heritage h => .Heritage(HeritageType{ expr: moveId(h.expr, by.exprs), args: h.args.moved(by) }),
            .Ref r => .Ref(RefType{ name: r.name.moved(by.names), args: r.args.moved(by) }),
            .NumberLit n => .NumberLit(n +% by.numbers),
            .Template t => .Template(TemplateType{ types: t.types.moved(by), texts: t.texts.moved(by) }),
            .Array ty => .Array(moveId(ty, by.types)),
            .Tuple elems => .Tuple(elems.moved(by.tuple_elems)),
            .Union ts => .Union(ts.moved(by)),
            .Intersection ts => .Intersection(ts.moved(by)),
            .Fn f => .Fn(moveId(f, by.fns)),
            .Object m => .Object(m.moved(by.members)),
            .Cond c => .Cond(CondType{ check: moveId(c.check, by.types), ext: moveId(c.ext, by.types), yes: moveId(c.yes, by.types), no: moveId(c.no, by.types) }),
            .Infer p => .Infer(moveId(p, by.type_params)),
            .Mapped m => .Mapped(moveId(m, by.mapped)),
            .IndexedAccess ia => .IndexedAccess(IndexedAccessType{ obj: moveId(ia.obj, by.types), index: moveId(ia.index, by.types) }),
            .Keyof ty => .Keyof(moveId(ty, by.types)),
            .Readonly ty => .Readonly(moveId(ty, by.types)),
            .Unique ty => .Unique(moveId(ty, by.types)),
            .JSDoc j => .JSDoc(JsDocType{ ty: moveId(j.ty, by.types), kind: j.kind, fixity: j.fixity }),
            .Typeof tf => .Typeof(TypeofType{ name: tf.name.moved(by.names), args: tf.args.moved(by), has_type_arguments: tf.has_type_arguments, expr: moveId(tf.expr, by.exprs) }),
            .Import imp => .Import(ImportType{ spec: imp.spec, name: imp.name.moved(by.names), args: imp.args.moved(by), is_typeof: imp.is_typeof, mode: imp.mode, attributes: imp.attributes }),
            .Predicate pr => .Predicate(PredicateType{ param: pr.param, ty: moveId(pr.ty, by.types), asserts: pr.asserts }),
        };
    }
}

pub struct DotExpr { obj: u32 = ID_NONE, name: Atom = 0, chain: bool = false, name_before_end: bool = false }
pub struct IndexExpr { obj: u32 = ID_NONE, index: u32 = ID_NONE, chain: bool = false }
pub struct UnaryExpr { op: u8 = 0, operand: u32 = ID_NONE }
pub struct BinaryExpr { op: u8 = 0, left: u32 = ID_NONE, right: u32 = ID_NONE }
pub struct InstantiationExpr { expr: u32 = ID_NONE, type_args: ListAt = ListAt{} }

pub union(enum) ExprKind {
    Missing, Ident: Atom, PrivateIdentifier: Atom, This, Null, True, False,
    String: Atom, BigInt: Atom, Number: u32,
    Dot: DotExpr, Index: IndexExpr, Unary: UnaryExpr, Binary: BinaryExpr, Instantiation: InstantiationExpr, Other,

    fn tryMoved(by: Shift): ExprKind? {
        return switch (_) {
            .Missing, .Ident, .PrivateIdentifier, .This, .Null, .True, .False, .String, .BigInt => _,
            .Number n => .Number(n +% by.numbers),
            .Dot d => .Dot(DotExpr{ obj: moveId(d.obj, by.exprs), name: d.name, chain: d.chain, name_before_end: d.name_before_end }),
            .Index idx => .Index(IndexExpr{ obj: moveId(idx.obj, by.exprs), index: moveId(idx.index, by.exprs), chain: idx.chain }),
            .Unary u => .Unary(UnaryExpr{ op: u.op, operand: moveId(u.operand, by.exprs) }),
            .Binary b => .Binary(BinaryExpr{ op: b.op, left: moveId(b.left, by.exprs), right: moveId(b.right, by.exprs) }),
            .Instantiation inst => .Instantiation(InstantiationExpr{ expr: moveId(inst.expr, by.exprs), type_args: inst.type_args.moved(by) }),
            .Other => null,
        };
    }

    fn moved(by: Shift): ExprKind { return _.tryMoved(by) orelse @panic("Stretch.create has validated ExprKind"); }
}

pub struct ExportStarStmt { spec: Atom = 0, alias: Atom = 0, type_only: bool = false, mode: u8 = 0, star_pos: u32 = 0, alias_pos: u32 = 0 }

pub union(enum) StmtKind {
    Empty, ExportAsNamespace: Atom, ExportStar: ExportStarStmt, Var: IdSpan,
    Fn: u32, Class: u32, Interface: u32, TypeAlias: u32, Enum: u32, Module: u32,
    Import: u32, ImportEquals: u32, ExportNamed: u32, ExportDefault: u32, ExportAssign: u32, Other,

    fn tryMoved(by: Shift): StmtKind? {
        return switch (_) {
            .Empty, .ExportAsNamespace, .ExportStar => _,
            .Var v => .Var(v.moved(by.var_decls)),
            .Fn it => .Fn(moveId(it, by.fns)),
            .Class it => .Class(moveId(it, by.classes)),
            .Interface it => .Interface(moveId(it, by.interfaces)),
            .TypeAlias it => .TypeAlias(moveId(it, by.aliases)),
            .Enum it => .Enum(moveId(it, by.enums)),
            .Module it => .Module(moveId(it, by.modules)),
            .Import it => .Import(moveId(it, by.imports)),
            .ImportEquals it => .ImportEquals(moveId(it, by.import_equals)),
            .ExportNamed it => .ExportNamed(moveId(it, by.exports)),
            .ExportDefault e => .ExportDefault(moveId(e, by.exprs)),
            .ExportAssign e => .ExportAssign(moveId(e, by.exprs)),
            .Other => null,
        };
    }

    fn moved(by: Shift): StmtKind { return _.tryMoved(by) orelse @panic("Stretch.create has validated StmtKind"); }
}

pub struct Expr {
    kind: ExprKind = .Missing, pos: u32 = 0, end: u32 = 0,
    fn moved(by: Shift): Expr { return Expr{ kind: _.kind.moved(by), pos: _.pos, end: _.end }; }
}
pub struct Stmt {
    kind: StmtKind = .Empty, start: u32 = 0, loc: TextRange = NOWHERE,
    fn moved(by: Shift): Stmt { return Stmt{ kind: _.kind.moved(by), start: _.start, loc: _.loc }; }
}
pub struct TypeNode {
    kind: TypeNodeKind = .Error, pos: u32 = 0, end: u32 = 0,
    fn moved(by: Shift): TypeNode { return TypeNode{ kind: _.kind.moved(by), pos: _.pos, end: _.end }; }
}
pub struct Pat {
    kind: PatKind = .Missing, pos: u32 = 0, end: u32 = 0,
    fn moved(by: Shift): Pat { return Pat{ kind: _.kind.moved(by), pos: _.pos, end: _.end }; }
}

pub struct Func {
    type_params: IdSpan = IdSpan{}, params: IdSpan = IdSpan{}, this_param: u32 = ID_NONE, ret: u32 = ID_NONE,
    body: FnBody = .None, kind: u8 = 0, flags: u32 = 0, name: Atom = ATOM_NONE, name_pos: u32 = 0,
    anchor: u32 = 0, start: u32 = 0, text_start: u32 = 0, strictness: u8 = 0,

    fn moved(by: Shift): Func {
        let out = _;
        out.type_params = _.type_params.moved(by.type_params);
        out.params = _.params.moved(by.params);
        out.this_param = moveId(_.this_param, by.types);
        out.ret = moveId(_.ret, by.types);
        return out;
    }
}

pub struct ClassDecl {
    type_params: IdSpan = IdSpan{}, ext: u32 = ID_NONE, extends_args: IdList = IdList{},
    other_extends: IdList = IdList{}, implements: IdList = IdList{}, other_implements: IdList = IdList{},
    members: IdSpan = IdSpan{}, modifiers: IdSpan = IdSpan{}, name: Atom = ATOM_NONE,
    name_pos: u32 = 0, flags: u32 = 0, start: u32 = 0, text_start: u32 = 0,

    fn moved(by: Shift): ClassDecl {
        let out = _;
        out.type_params = _.type_params.moved(by.type_params);
        out.ext = moveId(_.ext, by.exprs);
        out.extends_args = _.extends_args.moved(by);
        out.other_extends = _.other_extends.moved(by);
        out.implements = _.implements.moved(by);
        out.other_implements = _.other_implements.moved(by);
        out.members = _.members.moved(by.members);
        out.modifiers = _.modifiers.moved(by.modifiers);
        return out;
    }
}

pub struct InterfaceDecl {
    type_params: IdSpan = IdSpan{}, ext: IdList = IdList{}, other_heritage: IdList = IdList{},
    members: IdSpan = IdSpan{}, stmt: u32 = ID_NONE, name: Atom = ATOM_NONE, name_pos: u32 = 0, flags: u32 = 0,

    fn moved(by: Shift): InterfaceDecl {
        let out = _;
        out.type_params = _.type_params.moved(by.type_params);
        out.ext = _.ext.moved(by);
        out.other_heritage = _.other_heritage.moved(by);
        out.members = _.members.moved(by.members);
        out.stmt = moveId(_.stmt, by.stmts);
        return out;
    }
}

pub struct AliasDecl {
    type_params: IdSpan = IdSpan{}, ty: u32 = ID_NONE, stmt: u32 = ID_NONE,
    name: Atom = ATOM_NONE, name_pos: u32 = 0, flags: u32 = 0,

    fn moved(by: Shift): AliasDecl {
        let out = _;
        out.type_params = _.type_params.moved(by.type_params);
        out.ty = moveId(_.ty, by.types);
        out.stmt = moveId(_.stmt, by.stmts);
        return out;
    }
}

pub struct EnumDecl {
    members: IdSpan = IdSpan{}, stmt: u32 = ID_NONE, name: Atom = ATOM_NONE, name_pos: u32 = 0, flags: u32 = 0,
    fn moved(by: Shift): EnumDecl {
        let out = _;
        out.members = _.members.moved(by.enum_members);
        out.stmt = moveId(_.stmt, by.stmts);
        return out;
    }
}

pub struct ModuleDecl {
    attributes: u32 = ID_NONE, body: IdList = IdList{}, stmt: u32 = ID_NONE,
    name: Atom = ATOM_NONE, name_pos: u32 = 0, flags: u32 = 0,
    has_body: bool = false, specifies_module: bool = false, is_erased: bool = false,

    fn moved(by: Shift): ModuleDecl {
        let out = _;
        out.body = _.body.moved(by);
        out.stmt = moveId(_.stmt, by.stmts);
        return out;
    }
}

pub struct ImportDecl {
    named: IdSpan = IdSpan{}, stmt: u32 = ID_NONE, attributes: u32 = ID_NONE,
    spec: Atom = ATOM_NONE, default_name: Atom = ATOM_NONE, default_pos: u32 = 0,
    namespace: Atom = ATOM_NONE, namespace_pos: u32 = 0, clause_start: u32 = 0, clause_end: u32 = 0,
    namespace_start: u32 = 0, has_named_imports: bool = false, type_only: bool = false,
    phase: u8 = 0, mode: u8 = 0, loaded_as: u8 = 0,

    fn moved(by: Shift): ImportDecl {
        let out = _;
        out.named = _.named.moved(by.import_specs);
        out.stmt = moveId(_.stmt, by.stmts);
        return out;
    }
}

pub struct ImportEqualsDecl {
    target: ImportEqualsTarget = .Require(0), expression: u32 = ID_NONE, stmt: u32 = ID_NONE,
    name: Atom = ATOM_NONE, name_pos: u32 = 0, flags: u32 = 0,

    fn moved(by: Shift): ImportEqualsDecl {
        let out = _;
        out.target = _.target.moved(by);
        out.expression = moveId(_.expression, by.exprs);
        out.stmt = moveId(_.stmt, by.stmts);
        return out;
    }
}

pub struct ExportDecl {
    items: IdSpan = IdSpan{}, stmt: u32 = ID_NONE, attributes: u32 = ID_NONE,
    spec: Atom = ATOM_NONE, has_module_specifier: bool = false, type_only: bool = false, mode: u8 = 0,

    fn moved(by: Shift): ExportDecl {
        let out = _;
        out.items = _.items.moved(by.export_specs);
        out.stmt = moveId(_.stmt, by.stmts);
        return out;
    }
}

pub struct MappedNode {
    param: u32 = ID_NONE, name_ty: u32 = ID_NONE, ty: u32 = ID_NONE,
    members: IdSpan = IdSpan{}, readonly_token: u8 = 0, question_token: u8 = 0,

    fn moved(by: Shift): MappedNode {
        let out = _;
        out.param = moveId(_.param, by.type_params);
        out.name_ty = moveId(_.name_ty, by.types);
        out.ty = moveId(_.ty, by.types);
        out.members = _.members.moved(by.members);
        return out;
    }
}

pub struct PatProp {
    key: PropKey = .None, name_kind: NameKind = .Identifier, value: u32 = ID_NONE,
    default_expr: u32 = ID_NONE, is_rest: bool = false, pos: u32 = 0, key_pos: u32 = 0, end: u32 = 0,

    fn moved(by: Shift): PatProp {
        let out = _;
        out.key = _.key.moved(by);
        out.value = moveId(_.value, by.pats);
        out.default_expr = moveId(_.default_expr, by.exprs);
        return out;
    }
}

pub struct PatElem {
    pat: u32 = ID_NONE, default_expr: u32 = ID_NONE, is_rest: bool = false, start: u32 = 0, end: u32 = 0,
    fn moved(by: Shift): PatElem {
        let out = _;
        out.pat = moveId(_.pat, by.pats);
        out.default_expr = moveId(_.default_expr, by.exprs);
        return out;
    }
}

pub struct Param {
    pat: u32 = ID_NONE, ty: u32 = ID_NONE, default_expr: u32 = ID_NONE, flags: u32 = 0, pos: u32 = 0, loc: TextRange = NOWHERE,
    fn moved(by: Shift): Param {
        let out = _;
        out.pat = moveId(_.pat, by.pats);
        out.ty = moveId(_.ty, by.types);
        out.default_expr = moveId(_.default_expr, by.exprs);
        return out;
    }
}

pub struct TypeParam {
    name: Atom = ATOM_NONE, pos: u32 = 0, start: u32 = 0, end: u32 = 0,
    constraint: u32 = ID_NONE, default_ty: u32 = ID_NONE, flags: u32 = 0, modifiers: IdSpan = IdSpan{},

    fn moved(by: Shift): TypeParam {
        let out = _;
        out.constraint = moveId(_.constraint, by.types);
        out.default_ty = moveId(_.default_ty, by.types);
        out.modifiers = _.modifiers.moved(by.modifiers);
        return out;
    }
}

pub struct EnumMember {
    name: Atom = ATOM_NONE, name_kind: NameKind = .Identifier, computed_name: u32 = ID_NONE,
    init_expr: u32 = ID_NONE, pos: u32 = 0, loc: TextRange = NOWHERE,

    fn moved(by: Shift): EnumMember {
        let out = _;
        out.computed_name = moveId(_.computed_name, by.exprs);
        out.init_expr = moveId(_.init_expr, by.exprs);
        return out;
    }
}

pub struct Member {
    kind: MemberKind = .Property, key: PropKey = .None, flags: u32 = 0, ty: u32 = ID_NONE,
    init_expr: u32 = ID_NONE, func: u32 = ID_NONE, name_pos: u32 = 0, start: u32 = 0,
    loc: TextRange = NOWHERE, modifiers: IdSpan = IdSpan{},

    fn moved(by: Shift): Member {
        let out = _;
        out.key = _.key.moved(by);
        out.ty = moveId(_.ty, by.types);
        out.init_expr = moveId(_.init_expr, by.exprs);
        out.func = moveId(_.func, by.fns);
        out.modifiers = _.modifiers.moved(by.modifiers);
        return out;
    }
}

pub struct VarDecl {
    pat: u32 = ID_NONE, ty: u32 = ID_NONE, init_expr: u32 = ID_NONE, kind: VarKind = .Var, flags: u32 = 0, loc: TextRange = NOWHERE,
    fn moved(by: Shift): VarDecl {
        let out = _;
        out.pat = moveId(_.pat, by.pats);
        out.ty = moveId(_.ty, by.types);
        out.init_expr = moveId(_.init_expr, by.exprs);
        return out;
    }
}

pub struct ImportSpec {
    start: u32 = 0, imported: Atom = ATOM_NONE, local: Atom = ATOM_NONE, pos: u32 = 0,
    type_only: bool = false, imported_pos: u32 = 0, end: u32 = 0, import_id: u32 = ID_NONE,
    fn moved(by: Shift): ImportSpec { let out = _; out.import_id = moveId(_.import_id, by.imports); return out; }
}

pub struct ExportSpec {
    start: u32 = 0, local: Atom = ATOM_NONE, exported: Atom = ATOM_NONE, pos: u32 = 0,
    type_only: bool = false, local_pos: u32 = 0, end: u32 = 0, export_id: u32 = ID_NONE,
    fn moved(by: Shift): ExportSpec { let out = _; out.export_id = moveId(_.export_id, by.exports); return out; }
}

pub struct TupleElem {
    ty: u32 = ID_NONE, written: u32 = ID_NONE, member_type: TupleMemberType = .Plain,
    name: Atom = ATOM_NONE, form: TupleElemForm = .Required, start: u32 = 0, end: u32 = 0,
    fn moved(by: Shift): TupleElem {
        let out = _;
        out.ty = moveId(_.ty, by.types);
        out.written = moveId(_.written, by.types);
        return out;
    }
}

pub struct Modifier {
    kind: ModifierKind = .Keyword(0), pos: u32 = 0,
    fn moved(by: Shift): Modifier { return Modifier{ kind: _.kind.moved(by), pos: _.pos }; }
}
pub struct NameNode {
    text: Atom = ATOM_NONE, packed_pos: u32 = 0,
    fn moved(by: Shift): NameNode { * = by; return _; }
}
pub struct SpecifierUse {
    spec: Atom = ATOM_NONE, pos: u32 = 0, kind: u8 = 0, mode: u8 = 0,
    fn moved(by: Shift): SpecifierUse { * = by; return _; }
}
pub struct BigIntName { pos: u32 = 0, atom: Atom = 0 }
pub struct ParenEntry {
    expr: u32 = ID_NONE, start: u32 = 0, end: u32 = 0,
    fn moved(by: Shift): ParenEntry { return ParenEntry{ expr: moveId(_.expr, by.exprs), start: _.start, end: _.end }; }
}
pub struct StmtModifierEntry {
    stmt: u32 = ID_NONE, modifiers: IdSpan = IdSpan{},
    fn moved(by: Shift): StmtModifierEntry { return StmtModifierEntry{ stmt: moveId(_.stmt, by.stmts), modifiers: _.modifiers.moved(by.modifiers) }; }
}

pub struct VecBuf<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        const empty: [0]T = undefined;
        return empty[0..0];
    }
    fn get(index: usize): T { return unsafe { _.ptr.?[index] }; }
    fn set(*_, index: usize, value: T) { unsafe { _.ptr.?[index] = value; } }

    fn push(*_, item: T) {
        if (_.len_val >= _.cap_val) _.grow(if (_.cap_val == 0) 8 else _.cap_val * 2);
        unsafe { _.ptr.?[_.len_val] = item; }
        _.len_val += 1;
    }

    fn reserveTo(*_, end_len: usize) {
        if (_.cap_val < end_len) {
            const doubled = _.cap_val * 2;
            const nc = if (end_len > doubled) end_len else doubled;
            _.grow(if (nc == 0) 8 else nc);
        }
    }

    fn grow(*_, new_cap: usize) {
        unsafe {
            const mem = std.heap.c_allocator.alloc(T, new_cap) catch @panic("OOM");
            if (p := _.ptr) {
                if (_.len_val > 0) std.mem.copyForwards(T, mem[0.._.len_val], p[0.._.len_val]);
                if (_.cap_val > 0) std.heap.c_allocator.free(p[0.._.cap_val]);
            }
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }

    fn setLen(*_, new_len: usize) { _.len_val = new_len; }

    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct FileBuilder {
    ids: VecBuf<u32> = VecBuf<u32>{}, exprs: VecBuf<Expr> = VecBuf<Expr>{},
    stmts: VecBuf<Stmt> = VecBuf<Stmt>{}, types: VecBuf<TypeNode> = VecBuf<TypeNode>{},
    pats: VecBuf<Pat> = VecBuf<Pat>{}, fns: VecBuf<Func> = VecBuf<Func>{},
    classes: VecBuf<ClassDecl> = VecBuf<ClassDecl>{}, interfaces: VecBuf<InterfaceDecl> = VecBuf<InterfaceDecl>{},
    aliases: VecBuf<AliasDecl> = VecBuf<AliasDecl>{}, enums: VecBuf<EnumDecl> = VecBuf<EnumDecl>{},
    modules: VecBuf<ModuleDecl> = VecBuf<ModuleDecl>{}, imports: VecBuf<ImportDecl> = VecBuf<ImportDecl>{},
    import_equals: VecBuf<ImportEqualsDecl> = VecBuf<ImportEqualsDecl>{}, exports: VecBuf<ExportDecl> = VecBuf<ExportDecl>{},
    mapped: VecBuf<MappedNode> = VecBuf<MappedNode>{}, pat_props: VecBuf<PatProp> = VecBuf<PatProp>{},
    pat_elems: VecBuf<PatElem> = VecBuf<PatElem>{}, params: VecBuf<Param> = VecBuf<Param>{},
    type_params: VecBuf<TypeParam> = VecBuf<TypeParam>{}, enum_members: VecBuf<EnumMember> = VecBuf<EnumMember>{},
    members: VecBuf<Member> = VecBuf<Member>{}, var_decls: VecBuf<VarDecl> = VecBuf<VarDecl>{},
    import_specs: VecBuf<ImportSpec> = VecBuf<ImportSpec>{}, export_specs: VecBuf<ExportSpec> = VecBuf<ExportSpec>{},
    tuple_elems: VecBuf<TupleElem> = VecBuf<TupleElem>{}, modifiers: VecBuf<Modifier> = VecBuf<Modifier>{},
    names: VecBuf<NameNode> = VecBuf<NameNode>{}, numbers: VecBuf<f64> = VecBuf<f64>{},
    expr_flags: VecBuf<u32> = VecBuf<u32>{}, specifier_uses: VecBuf<SpecifierUse> = VecBuf<SpecifierUse>{},
    keyword_identifier_positions: VecBuf<u32> = VecBuf<u32>{}, bigint_names: VecBuf<BigIntName> = VecBuf<BigIntName>{},
    parens: VecBuf<ParenEntry> = VecBuf<ParenEntry>{}, modifiers_of_stmts: VecBuf<StmtModifierEntry> = VecBuf<StmtModifierEntry>{},
    modifiers_of_params: VecBuf<IdSpan> = VecBuf<IdSpan>{},
    may_bind_a_parameter_twice: bool = false, rare_syntax: u32 = 0,
    has_module_syntax: bool = false, has_errors: bool = false, ran_out_of_stack: bool = false,
    has_parse_diagnostics: bool = false, syntax_errors: u32 = 0, error_pos: u32 = 0,
    has_non_plain_tables: bool = false,

    fn listAt(list_at: ListAt): IdList {
        if (list_at.isEmpty()) return IdList{};
        const at = usize(list_at.at);
        if (at + 1 >= _.ids.len()) return IdList{};
        return IdList{ start: _.ids.get(at), len: _.ids.get(at + 1) };
    }

    fn setParamModifiers(*_, param_id: u32, span: IdSpan) {
        if (span.len == 0) return;
        const idx = usize(param_id);
        while (_.modifiers_of_params.len() <= idx) _.modifiers_of_params.push(IdSpan{});
        _.modifiers_of_params.set(idx, span);
    }

    fn currentLengths(): Shift {
        return Shift{
            ids: u32(_.ids.len()), exprs: u32(_.exprs.len()), stmts: u32(_.stmts.len()),
            types: u32(_.types.len()), pats: u32(_.pats.len()), fns: u32(_.fns.len()),
            classes: u32(_.classes.len()), interfaces: u32(_.interfaces.len()),
            aliases: u32(_.aliases.len()), enums: u32(_.enums.len()), modules: u32(_.modules.len()),
            imports: u32(_.imports.len()), import_equals: u32(_.import_equals.len()),
            exports: u32(_.exports.len()), mapped: u32(_.mapped.len()),
            pat_props: u32(_.pat_props.len()), pat_elems: u32(_.pat_elems.len()),
            params: u32(_.params.len()), type_params: u32(_.type_params.len()),
            enum_members: u32(_.enum_members.len()), members: u32(_.members.len()),
            var_decls: u32(_.var_decls.len()), import_specs: u32(_.import_specs.len()),
            export_specs: u32(_.export_specs.len()), tuple_elems: u32(_.tuple_elems.len()),
            modifiers: u32(_.modifiers.len()), names: u32(_.names.len()),
            numbers: u32(_.numbers.len()), expr_flags: u32(_.expr_flags.len()),
            specifier_uses: u32(_.specifier_uses.len()),
            keyword_identifier_positions: u32(_.keyword_identifier_positions.len()),
            bigint_names: u32(_.bigint_names.len()), parens: u32(_.parens.len()),
            modifiers_of_stmts: u32(_.modifiers_of_stmts.len()),
        };
    }

    fn appendLists(*_, stretches: []const Stretch): VecBuf<Shift> {
        let end = _.currentLengths();
        let shifts = VecBuf<Shift>{};
        for (st of stretches) {
            const sh = subShift(end, PLACEHOLDERS);
            end = addShift(sh, st.nodes.currentLengths());
            shifts.push(sh);
        }
        _.reserveAll(end);
        let idx: usize = 0;
        while (idx < stretches.len) : (idx += 1) stretches[idx].moveInto(_, shifts.get(idx));
        _.setAllLens(end);
        return move shifts;
    }

    fn reserveAll(*_, end: Shift) {
        _.ids.reserveTo(usize(end.ids)); _.exprs.reserveTo(usize(end.exprs)); _.stmts.reserveTo(usize(end.stmts));
        _.types.reserveTo(usize(end.types)); _.pats.reserveTo(usize(end.pats)); _.fns.reserveTo(usize(end.fns));
        _.classes.reserveTo(usize(end.classes)); _.interfaces.reserveTo(usize(end.interfaces));
        _.aliases.reserveTo(usize(end.aliases)); _.enums.reserveTo(usize(end.enums)); _.modules.reserveTo(usize(end.modules));
        _.imports.reserveTo(usize(end.imports)); _.import_equals.reserveTo(usize(end.import_equals));
        _.exports.reserveTo(usize(end.exports)); _.mapped.reserveTo(usize(end.mapped));
        _.pat_props.reserveTo(usize(end.pat_props)); _.pat_elems.reserveTo(usize(end.pat_elems));
        _.params.reserveTo(usize(end.params)); _.type_params.reserveTo(usize(end.type_params));
        _.enum_members.reserveTo(usize(end.enum_members)); _.members.reserveTo(usize(end.members));
        _.var_decls.reserveTo(usize(end.var_decls)); _.import_specs.reserveTo(usize(end.import_specs));
        _.export_specs.reserveTo(usize(end.export_specs)); _.tuple_elems.reserveTo(usize(end.tuple_elems));
        _.modifiers.reserveTo(usize(end.modifiers)); _.names.reserveTo(usize(end.names));
        _.numbers.reserveTo(usize(end.numbers)); _.expr_flags.reserveTo(usize(end.expr_flags));
        _.specifier_uses.reserveTo(usize(end.specifier_uses));
        _.keyword_identifier_positions.reserveTo(usize(end.keyword_identifier_positions));
        _.bigint_names.reserveTo(usize(end.bigint_names)); _.parens.reserveTo(usize(end.parens));
        _.modifiers_of_stmts.reserveTo(usize(end.modifiers_of_stmts));
    }

    fn setAllLens(*_, end: Shift) {
        _.ids.setLen(usize(end.ids)); _.exprs.setLen(usize(end.exprs)); _.stmts.setLen(usize(end.stmts));
        _.types.setLen(usize(end.types)); _.pats.setLen(usize(end.pats)); _.fns.setLen(usize(end.fns));
        _.classes.setLen(usize(end.classes)); _.interfaces.setLen(usize(end.interfaces));
        _.aliases.setLen(usize(end.aliases)); _.enums.setLen(usize(end.enums)); _.modules.setLen(usize(end.modules));
        _.imports.setLen(usize(end.imports)); _.import_equals.setLen(usize(end.import_equals));
        _.exports.setLen(usize(end.exports)); _.mapped.setLen(usize(end.mapped));
        _.pat_props.setLen(usize(end.pat_props)); _.pat_elems.setLen(usize(end.pat_elems));
        _.params.setLen(usize(end.params)); _.type_params.setLen(usize(end.type_params));
        _.enum_members.setLen(usize(end.enum_members)); _.members.setLen(usize(end.members));
        _.var_decls.setLen(usize(end.var_decls)); _.import_specs.setLen(usize(end.import_specs));
        _.export_specs.setLen(usize(end.export_specs)); _.tuple_elems.setLen(usize(end.tuple_elems));
        _.modifiers.setLen(usize(end.modifiers)); _.names.setLen(usize(end.names));
        _.numbers.setLen(usize(end.numbers)); _.expr_flags.setLen(usize(end.expr_flags));
        _.specifier_uses.setLen(usize(end.specifier_uses));
        _.keyword_identifier_positions.setLen(usize(end.keyword_identifier_positions));
        _.bigint_names.setLen(usize(end.bigint_names)); _.parens.setLen(usize(end.parens));
        _.modifiers_of_stmts.setLen(usize(end.modifiers_of_stmts));
    }

    fn appendStretches(*_, stretches: []const Stretch): VecBuf<u32> {
        const shifts = _.appendLists(stretches);
        let statements = VecBuf<u32>{};
        let i: usize = 0;
        while (i < stretches.len) : (i += 1) {
            const by = shifts.get(i);
            for (s of stretches[i].statements.slice()) statements.push(moveId(s, by.stmts));
            let param: u32 = 0;
            for (list of stretches[i].nodes.modifiers_of_params.slice()) {
                _.setParamModifiers(moveId(param, by.params), list.moved(by.modifiers));
                param += 1;
            }
            _.may_bind_a_parameter_twice = _.may_bind_a_parameter_twice || stretches[i].nodes.may_bind_a_parameter_twice;
            _.rare_syntax = _.rare_syntax | stretches[i].nodes.rare_syntax;
        }
        return move statements;
    }

    ~init() {
        _.ids.~init(); _.exprs.~init(); _.stmts.~init(); _.types.~init(); _.pats.~init(); _.fns.~init();
        _.classes.~init(); _.interfaces.~init(); _.aliases.~init(); _.enums.~init(); _.modules.~init();
        _.imports.~init(); _.import_equals.~init(); _.exports.~init(); _.mapped.~init();
        _.pat_props.~init(); _.pat_elems.~init(); _.params.~init(); _.type_params.~init();
        _.enum_members.~init(); _.members.~init(); _.var_decls.~init(); _.import_specs.~init();
        _.export_specs.~init(); _.tuple_elems.~init(); _.modifiers.~init(); _.names.~init();
        _.numbers.~init(); _.expr_flags.~init(); _.specifier_uses.~init();
        _.keyword_identifier_positions.~init(); _.bigint_names.~init(); _.parens.~init();
        _.modifiers_of_stmts.~init(); _.modifiers_of_params.~init();
    }
}

pub struct Stretch {
    nodes: FileBuilder = FileBuilder{},
    statements: VecBuf<u32> = VecBuf<u32>{},
    ids: VecBuf<IdOf> = VecBuf<IdOf>{},

    static fn begin(file: *FileBuilder) {
        file.ids.push(0); file.pat_props.push(PatProp{}); file.pat_elems.push(PatElem{});
        file.params.push(Param{}); file.type_params.push(TypeParam{}); file.enum_members.push(EnumMember{});
        file.members.push(Member{}); file.var_decls.push(VarDecl{}); file.import_specs.push(ImportSpec{});
        file.export_specs.push(ExportSpec{}); file.tuple_elems.push(TupleElem{});
        file.modifiers.push(Modifier{}); file.names.push(NameNode{});
    }

    static fn create(move nodes: FileBuilder, move statements: VecBuf<u32>): Stretch? {
        const no_flags = !nodes.has_module_syntax && !nodes.has_errors && !nodes.ran_out_of_stack && !nodes.has_parse_diagnostics;
        let is_plain = !nodes.has_non_plain_tables && no_flags && nodes.syntax_errors == 0 && nodes.error_pos == 0;
        if (is_plain) { for (f of nodes.fns.slice()) { if (f.body != .None) { is_plain = false; break; } } }
        if (is_plain) { for (e of nodes.exprs.slice()) { if (e.kind.tryMoved(PLACEHOLDERS) == null) { is_plain = false; break; } } }
        if (is_plain) { for (s of nodes.stmts.slice()) { if (s.kind.tryMoved(PLACEHOLDERS) == null) { is_plain = false; break; } } }
        if (!is_plain) return null;
        const id_kinds = kindsOfIds(nodes) orelse return null;
        return Stretch{ nodes: move nodes, statements: move statements, ids: move id_kinds };
    }

    fn moveInto(dst: *FileBuilder, by: Shift) {
        const src_ids = _.nodes.ids.slice();
        const id_kinds = _.ids.slice();
        let i: usize = 1;
        while (i < src_ids.len) : (i += 1) {
            const id = src_ids[i];
            const moved_id = switch (id_kinds[i]) {
                .Expr => moveId(id, by.exprs), .Stmt => moveId(id, by.stmts),
                .Type => moveId(id, by.types), .List => id +% by.ids, .Nothing, .Unknown => id,
            };
            dst.ids.set(usize(by.ids) + i, moved_id);
        }
        copyMovedExprs(_.nodes.exprs.slice(), *dst.exprs, by);
        copyMovedStmts(_.nodes.stmts.slice(), *dst.stmts, by);
        copyMovedTypes(_.nodes.types.slice(), *dst.types, by);
        copyMovedPats(_.nodes.pats.slice(), *dst.pats, by);
        copyMovedFuncs(_.nodes.fns.slice(), *dst.fns, by);
        copyMovedClasses(_.nodes.classes.slice(), *dst.classes, by);
        copyMovedInterfaces(_.nodes.interfaces.slice(), *dst.interfaces, by);
        copyMovedAliases(_.nodes.aliases.slice(), *dst.aliases, by);
        copyMovedEnums(_.nodes.enums.slice(), *dst.enums, by);
        copyMovedModules(_.nodes.modules.slice(), *dst.modules, by);
        copyMovedImports(_.nodes.imports.slice(), *dst.imports, by);
        copyMovedImportEquals(_.nodes.import_equals.slice(), *dst.import_equals, by);
        copyMovedExports(_.nodes.exports.slice(), *dst.exports, by);
        copyMovedMapped(_.nodes.mapped.slice(), *dst.mapped, by);
        copyMovedPatProps(_.nodes.pat_props.slice(), *dst.pat_props, by);
        copyMovedPatElems(_.nodes.pat_elems.slice(), *dst.pat_elems, by);
        copyMovedParams(_.nodes.params.slice(), *dst.params, by);
        copyMovedTypeParams(_.nodes.type_params.slice(), *dst.type_params, by);
        copyMovedEnumMembers(_.nodes.enum_members.slice(), *dst.enum_members, by);
        copyMovedMembers(_.nodes.members.slice(), *dst.members, by);
        copyMovedVarDecls(_.nodes.var_decls.slice(), *dst.var_decls, by);
        copyMovedImportSpecs(_.nodes.import_specs.slice(), *dst.import_specs, by);
        copyMovedExportSpecs(_.nodes.export_specs.slice(), *dst.export_specs, by);
        copyMovedTupleElems(_.nodes.tuple_elems.slice(), *dst.tuple_elems, by);
        copyMovedModifiers(_.nodes.modifiers.slice(), *dst.modifiers, by);
        copyMovedNames(_.nodes.names.slice(), *dst.names, by);
        copyPlainF64(_.nodes.numbers.slice(), *dst.numbers, usize(by.numbers));
        copyPlainU32(_.nodes.expr_flags.slice(), *dst.expr_flags, usize(by.expr_flags));
        copyPlainSpecUses(_.nodes.specifier_uses.slice(), *dst.specifier_uses, usize(by.specifier_uses));
        copyPlainU32(_.nodes.keyword_identifier_positions.slice(), *dst.keyword_identifier_positions, usize(by.keyword_identifier_positions));
        copyPlainBigInt(_.nodes.bigint_names.slice(), *dst.bigint_names, usize(by.bigint_names));
        copyMovedParens(_.nodes.parens.slice(), *dst.parens, by);
        copyMovedStmtMods(_.nodes.modifiers_of_stmts.slice(), *dst.modifiers_of_stmts, by);
    }

    ~init() { _.nodes.~init(); _.statements.~init(); _.ids.~init(); }
}

fn markIdRange(kinds: *VecBuf<IdOf>, start: usize, len: usize, kind: IdOf, is_sound: *bool) {
    if (len == 0) return;
    if (start + len > kinds.len()) { is_sound.* = false; return; }
    let i: usize = start;
    while (i < start + len) : (i += 1) {
        if (kinds.get(i) != .Unknown) is_sound.* = false;
        kinds.set(i, kind);
    }
}

pub fn kindsOfIds(file: FileBuilder): VecBuf<IdOf>? {
    let kinds = VecBuf<IdOf>{};
    let n: usize = 0;
    while (n < file.ids.len()) : (n += 1) kinds.push(.Unknown);
    let is_sound = true;
    markIdRange(*kinds, 0, 1, .Nothing, *is_sound);
    for (ty of file.types.slice()) {
        switch (ty.kind) {
            .Heritage h => markIdRange(*kinds, usize(h.args.start), usize(h.args.len), .Type, *is_sound),
            .Ref r => markIdRange(*kinds, usize(r.args.start), usize(r.args.len), .Type, *is_sound),
            .Typeof tf => markIdRange(*kinds, usize(tf.args.start), usize(tf.args.len), .Type, *is_sound),
            .Import imp => markIdRange(*kinds, usize(imp.args.start), usize(imp.args.len), .Type, *is_sound),
            .Union args => markIdRange(*kinds, usize(args.start), usize(args.len), .Type, *is_sound),
            .Intersection args => markIdRange(*kinds, usize(args.start), usize(args.len), .Type, *is_sound),
            .Template t => {
                markIdRange(*kinds, usize(t.types.start), usize(t.types.len), .Type, *is_sound);
                markIdRange(*kinds, usize(t.texts.start), usize(t.texts.len), .Nothing, *is_sound);
            },
            else => {},
        }
    }
    for (it of file.interfaces.slice()) {
        markIdRange(*kinds, usize(it.ext.start), usize(it.ext.len), .Type, *is_sound);
        markIdRange(*kinds, usize(it.other_heritage.start), usize(it.other_heritage.len), .Type, *is_sound);
    }
    for (it of file.modules.slice()) markIdRange(*kinds, usize(it.body.start), usize(it.body.len), .Stmt, *is_sound);
    for (it of file.classes.slice()) {
        markIdRange(*kinds, usize(it.extends_args.start), usize(it.extends_args.len), .Type, *is_sound);
        markIdRange(*kinds, usize(it.other_extends.start), usize(it.other_extends.len), .Expr, *is_sound);
        markIdRange(*kinds, usize(it.implements.start), usize(it.implements.len), .Type, *is_sound);
        markIdRange(*kinds, usize(it.other_implements.start), usize(it.other_implements.len), .Type, *is_sound);
    }
    for (it of file.exprs.slice()) {
        switch (it.kind) {
            .Instantiation inst => {
                if (!inst.type_args.isEmpty()) {
                    const at = usize(inst.type_args.at);
                    const list = file.listAt(inst.type_args);
                    markIdRange(*kinds, usize(list.start), usize(list.len), .Type, *is_sound);
                    markIdRange(*kinds, at, 1, .List, *is_sound);
                    markIdRange(*kinds, at + 1, 1, .Nothing, *is_sound);
                }
            },
            else => {},
        }
    }
    for (it of file.classes.slice()) {
        const start = it.extends_args.start;
        const len = it.extends_args.len;
        const at = usize(start +% len);
        if (len > 0 && at + 1 < file.ids.len() && file.ids.get(at) == start && file.ids.get(at + 1) == len) {
            if (kinds.get(at) == .Unknown && kinds.get(at + 1) == .Unknown) {
                kinds.set(at, .List); kinds.set(at + 1, .Nothing);
            }
        }
    }
    if (!is_sound) return null;
    let idx: usize = 0;
    while (idx < kinds.len()) : (idx += 1) { if (kinds.get(idx) == .Unknown) return null; }
    return move kinds;
}

fn subShift(a: Shift, b: Shift): Shift {
    return Shift{
        ids: a.ids -% b.ids, exprs: a.exprs -% b.exprs, stmts: a.stmts -% b.stmts,
        types: a.types -% b.types, pats: a.pats -% b.pats, fns: a.fns -% b.fns,
        classes: a.classes -% b.classes, interfaces: a.interfaces -% b.interfaces,
        aliases: a.aliases -% b.aliases, enums: a.enums -% b.enums, modules: a.modules -% b.modules,
        imports: a.imports -% b.imports, import_equals: a.import_equals -% b.import_equals,
        exports: a.exports -% b.exports, mapped: a.mapped -% b.mapped,
        pat_props: a.pat_props -% b.pat_props, pat_elems: a.pat_elems -% b.pat_elems,
        params: a.params -% b.params, type_params: a.type_params -% b.type_params,
        enum_members: a.enum_members -% b.enum_members, members: a.members -% b.members,
        var_decls: a.var_decls -% b.var_decls, import_specs: a.import_specs -% b.import_specs,
        export_specs: a.export_specs -% b.export_specs, tuple_elems: a.tuple_elems -% b.tuple_elems,
        modifiers: a.modifiers -% b.modifiers, names: a.names -% b.names,
        numbers: a.numbers -% b.numbers, expr_flags: a.expr_flags -% b.expr_flags,
        specifier_uses: a.specifier_uses -% b.specifier_uses,
        keyword_identifier_positions: a.keyword_identifier_positions -% b.keyword_identifier_positions,
        bigint_names: a.bigint_names -% b.bigint_names, parens: a.parens -% b.parens,
        modifiers_of_stmts: a.modifiers_of_stmts -% b.modifiers_of_stmts,
    };
}

fn addShift(a: Shift, b: Shift): Shift {
    return Shift{
        ids: a.ids +% b.ids, exprs: a.exprs +% b.exprs, stmts: a.stmts +% b.stmts,
        types: a.types +% b.types, pats: a.pats +% b.pats, fns: a.fns +% b.fns,
        classes: a.classes +% b.classes, interfaces: a.interfaces +% b.interfaces,
        aliases: a.aliases +% b.aliases, enums: a.enums +% b.enums, modules: a.modules +% b.modules,
        imports: a.imports +% b.imports, import_equals: a.import_equals +% b.import_equals,
        exports: a.exports +% b.exports, mapped: a.mapped +% b.mapped,
        pat_props: a.pat_props +% b.pat_props, pat_elems: a.pat_elems +% b.pat_elems,
        params: a.params +% b.params, type_params: a.type_params +% b.type_params,
        enum_members: a.enum_members +% b.enum_members, members: a.members +% b.members,
        var_decls: a.var_decls +% b.var_decls, import_specs: a.import_specs +% b.import_specs,
        export_specs: a.export_specs +% b.export_specs, tuple_elems: a.tuple_elems +% b.tuple_elems,
        modifiers: a.modifiers +% b.modifiers, names: a.names +% b.names,
        numbers: a.numbers +% b.numbers, expr_flags: a.expr_flags +% b.expr_flags,
        specifier_uses: a.specifier_uses +% b.specifier_uses,
        keyword_identifier_positions: a.keyword_identifier_positions +% b.keyword_identifier_positions,
        bigint_names: a.bigint_names +% b.bigint_names, parens: a.parens +% b.parens,
        modifiers_of_stmts: a.modifiers_of_stmts +% b.modifiers_of_stmts,
    };
}

// ── Per-Table Relocation Loops ──────────────────────────────────────────────

fn copyMovedExprs(src: []const Expr, dst: *VecBuf<Expr>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.exprs) + i, src[i].moved(by)); }
fn copyMovedStmts(src: []const Stmt, dst: *VecBuf<Stmt>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.stmts) + i, src[i].moved(by)); }
fn copyMovedTypes(src: []const TypeNode, dst: *VecBuf<TypeNode>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.types) + i, src[i].moved(by)); }
fn copyMovedPats(src: []const Pat, dst: *VecBuf<Pat>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.pats) + i, src[i].moved(by)); }
fn copyMovedFuncs(src: []const Func, dst: *VecBuf<Func>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.fns) + i, src[i].moved(by)); }
fn copyMovedClasses(src: []const ClassDecl, dst: *VecBuf<ClassDecl>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.classes) + i, src[i].moved(by)); }
fn copyMovedInterfaces(src: []const InterfaceDecl, dst: *VecBuf<InterfaceDecl>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.interfaces) + i, src[i].moved(by)); }
fn copyMovedAliases(src: []const AliasDecl, dst: *VecBuf<AliasDecl>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.aliases) + i, src[i].moved(by)); }
fn copyMovedEnums(src: []const EnumDecl, dst: *VecBuf<EnumDecl>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.enums) + i, src[i].moved(by)); }
fn copyMovedModules(src: []const ModuleDecl, dst: *VecBuf<ModuleDecl>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.modules) + i, src[i].moved(by)); }
fn copyMovedImports(src: []const ImportDecl, dst: *VecBuf<ImportDecl>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.imports) + i, src[i].moved(by)); }
fn copyMovedImportEquals(src: []const ImportEqualsDecl, dst: *VecBuf<ImportEqualsDecl>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.import_equals) + i, src[i].moved(by)); }
fn copyMovedExports(src: []const ExportDecl, dst: *VecBuf<ExportDecl>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.exports) + i, src[i].moved(by)); }
fn copyMovedMapped(src: []const MappedNode, dst: *VecBuf<MappedNode>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.mapped) + i, src[i].moved(by)); }
fn copyMovedPatProps(src: []const PatProp, dst: *VecBuf<PatProp>, by: Shift) { let i: usize = 1; while (i < src.len) : (i += 1) dst.set(usize(by.pat_props) + i, src[i].moved(by)); }
fn copyMovedPatElems(src: []const PatElem, dst: *VecBuf<PatElem>, by: Shift) { let i: usize = 1; while (i < src.len) : (i += 1) dst.set(usize(by.pat_elems) + i, src[i].moved(by)); }
fn copyMovedParams(src: []const Param, dst: *VecBuf<Param>, by: Shift) { let i: usize = 1; while (i < src.len) : (i += 1) dst.set(usize(by.params) + i, src[i].moved(by)); }
fn copyMovedTypeParams(src: []const TypeParam, dst: *VecBuf<TypeParam>, by: Shift) { let i: usize = 1; while (i < src.len) : (i += 1) dst.set(usize(by.type_params) + i, src[i].moved(by)); }
fn copyMovedEnumMembers(src: []const EnumMember, dst: *VecBuf<EnumMember>, by: Shift) { let i: usize = 1; while (i < src.len) : (i += 1) dst.set(usize(by.enum_members) + i, src[i].moved(by)); }
fn copyMovedMembers(src: []const Member, dst: *VecBuf<Member>, by: Shift) { let i: usize = 1; while (i < src.len) : (i += 1) dst.set(usize(by.members) + i, src[i].moved(by)); }
fn copyMovedVarDecls(src: []const VarDecl, dst: *VecBuf<VarDecl>, by: Shift) { let i: usize = 1; while (i < src.len) : (i += 1) dst.set(usize(by.var_decls) + i, src[i].moved(by)); }
fn copyMovedImportSpecs(src: []const ImportSpec, dst: *VecBuf<ImportSpec>, by: Shift) { let i: usize = 1; while (i < src.len) : (i += 1) dst.set(usize(by.import_specs) + i, src[i].moved(by)); }
fn copyMovedExportSpecs(src: []const ExportSpec, dst: *VecBuf<ExportSpec>, by: Shift) { let i: usize = 1; while (i < src.len) : (i += 1) dst.set(usize(by.export_specs) + i, src[i].moved(by)); }
fn copyMovedTupleElems(src: []const TupleElem, dst: *VecBuf<TupleElem>, by: Shift) { let i: usize = 1; while (i < src.len) : (i += 1) dst.set(usize(by.tuple_elems) + i, src[i].moved(by)); }
fn copyMovedModifiers(src: []const Modifier, dst: *VecBuf<Modifier>, by: Shift) { let i: usize = 1; while (i < src.len) : (i += 1) dst.set(usize(by.modifiers) + i, src[i].moved(by)); }
fn copyMovedNames(src: []const NameNode, dst: *VecBuf<NameNode>, by: Shift) { let i: usize = 1; while (i < src.len) : (i += 1) dst.set(usize(by.names) + i, src[i].moved(by)); }
fn copyPlainF64(src: []const f64, dst: *VecBuf<f64>, offset: usize) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(offset + i, src[i]); }
fn copyPlainU32(src: []const u32, dst: *VecBuf<u32>, offset: usize) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(offset + i, src[i]); }
fn copyPlainSpecUses(src: []const SpecifierUse, dst: *VecBuf<SpecifierUse>, offset: usize) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(offset + i, src[i]); }
fn copyPlainBigInt(src: []const BigIntName, dst: *VecBuf<BigIntName>, offset: usize) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(offset + i, src[i]); }
fn copyMovedParens(src: []const ParenEntry, dst: *VecBuf<ParenEntry>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.parens) + i, src[i].moved(by)); }
fn copyMovedStmtMods(src: []const StmtModifierEntry, dst: *VecBuf<StmtModifierEntry>, by: Shift) { let i: usize = 0; while (i < src.len) : (i += 1) dst.set(usize(by.modifiers_of_stmts) + i, src[i].moved(by)); }
