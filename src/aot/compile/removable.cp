// Source: bun-v1.5.0 src/aot/compile/removable.rs | Eco: decouple
pub const NO_EXPR: ExprId = std.math.maxInt(u32);
pub const NO_STMT: StmtId = std.math.maxInt(u32);
pub const NO_ENUM: EnumId = std.math.maxInt(u32);
pub const NO_FN: FnId = std.math.maxInt(u32);
pub const Atom = u32;
pub const FileId = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const PatId = u32;
pub const PropId = u32;
pub const ElemId = u32;
pub const CallId = u32;
pub const ClassId = u32;
pub const MemberId = u32;
pub const EnumId = u32;
pub const EnumMemberId = u32;
pub const VarDeclId = u32;
pub const ImportEqualsId = u32;
pub const JsxId = u32;
pub const ModifierId = u32;
pub const ParamId = u32;
pub const FnId = u32;
pub const SymbolId = u32;
pub const BuiltinId = u16;
pub const NamespaceId = u32;
pub const ImportId = u32;
pub const KNOWN_PROTOTYPE: Atom = 1;
pub const KNOWN_PROTO: Atom = 2;
pub const KNOWN_UNDEFINED: Atom = 3;
pub const BUILTIN_GLOBAL_THIS: BuiltinId = 1;
pub const BUILTIN_UNDEFINED: BuiltinId = 2;
pub const BUILTIN_NAN: BuiltinId = 3;
pub const BUILTIN_INFINITY: BuiltinId = 4;
pub const BUILTIN_MAP: BuiltinId = 5;
pub const BUILTIN_SET: BuiltinId = 6;
pub const BUILTIN_WEAK_MAP: BuiltinId = 7;
pub const BUILTIN_WEAK_SET: BuiltinId = 8;
pub const BUILTIN_DATE: BuiltinId = 9;
pub const BUILTIN_IMPORT_META_MAIN: BuiltinId = 10;
pub const BUILTIN_IMPORT_META_HOT: BuiltinId = 11;
pub const FLAG_AMBIENT: u32 = 1 << 0;
pub const FLAG_TYPE_ONLY: u32 = 1 << 1;
pub const FLAG_EXPORT: u32 = 1 << 2;
pub const FLAG_STATIC: u32 = 1 << 3;
pub const BUILTIN_FLAG_IS_LAZILY_CREATED: u32 = 1 << 0;
pub enum Primitive {
    Unknown,
    Mixed,
    Null,
    Undefined,
    Boolean,
    Number,
    String,
    BigInt,
    static fn of_constant(constant: Constant): Primitive {
        return switch (constant) {
            .Undefined => .Undefined,
            .Null => .Null,
            .Boolean => .Boolean,
            .Number => .Number,
            .String => .String,
            .BigInt => .BigInt,
        };
    }
    fn merge(other: Primitive): Primitive {
        if (_ == .Unknown || other == .Unknown) return .Unknown;
        if (_ == other) return _;
        return .Mixed;
    }
    fn is_one_kind(): bool { return _ != .Unknown && _ != .Mixed; }
}
pub enum BinOp {
    Add, Sub, Mul, Div, Rem, Pow, Shl, Shr, UShr, BitAnd, BitOr, BitXor, EqEqEq, NotEqEq, EqEq, NotEq, Lt,
    Le, Gt, Ge, In, Instanceof, Comma, Nullish, Or, And, Other,
}
pub enum UnOp { Void, Not, Typeof, Plus, Minus, BitNot, Delete, PreInc, PreDec, PostInc, PostDec, }
pub enum PlaceInPath { Member, Global, }
pub enum BuiltinKind { DataProperty, Accessor, NativeBinding, Function, Object, }
pub enum Mutability { AlwaysLocked, Mutable, }
pub enum NameKind { Identifier, StringLiteral, NumericLiteral, Computed, }
pub enum Chain { No, Optional, }
pub enum VarKind { Var, Let, Const, Using, AwaitUsing, }
pub enum MemberKind {
    Property, StaticBlock, CallSignature, ConstructSignature, IndexSignature, Method, Getter, Setter,
    Constructor,
}
pub enum PropKind { Init, Shorthand, Method, Getter, Setter, Spread, }
pub enum ModifierKind { Decorator, Keyword, }
pub enum ImportPhase { Evaluation, Defer, Source, }
pub enum ModuleFormat { EsModule, CommonJs, Other, }
pub enum BindingStability { Stable, Stored, ContainerMember, Other, }
pub enum CommonJsVariable { Module, Exports, Require, Filename, Dirname, }
pub enum SourceKind { Program, Module, Other, }
pub union(enum) CodeUnit { Function: FnId, File, FieldInitializer: MemberId, }
pub union(enum) Binding { Symbol: SymbolId, Arguments: CodeUnit, CommonJs: CommonJsVariable, Free, }
pub union(enum) Constant { Undefined, Null, Boolean: bool, Number: f64, String: Atom, BigInt: u64, }
pub union(enum) FoldedValue { Constant: Constant, ConstantOutsideDeadZone: Constant, Unknown, }
pub union(enum) Decision { Constant: Constant, Data: u32, GlobalPath: u32, DeferredData, Unknown, }
pub union(enum) PropKey { None, Name: Atom, Private: u32, Computed: ExprId, }
pub union(enum) MemberKey { Name: Atom, PrivateName: u32, Computed: ExprId, }

pub struct MemberKeyInfo { object: ExprId, key: MemberKey, }

pub struct LinkInfo { object: ExprId, name: Atom, }
pub union(enum) ImportEqualsTarget { Require: Atom, Entity: []const Atom, }
pub union(enum) Decl { ImportNamespace: ImportId, Enum: EnumId, EnumMember: EnumMemberId, Other, }
pub union(enum) Parent { Expr: ExprId, Stmt: StmtId, None, }

pub struct TextRange { pos: u32, end: u32, }

pub struct BinaryData { op: BinOp, left: ExprId, right: ExprId, }

pub struct UnaryData { op: UnOp, operand: ExprId, }

pub struct CondData { test_expr: ExprId, yes: ExprId, no: ExprId, }

pub struct DotData { chain: Chain, }
pub union(enum) ExprKind {
    Ident: Atom, Null, True, False, Number: f64, BigInt: u64, String: Atom, JsxText: Atom, ImportMeta,
    Template: []const ExprId, Array: []const ExprId, Object: []const PropId, Class: ClassId, Dot: DotData,
    Index: DotData, Call: CallId, New: CallId, Unary: UnaryData, Binary: BinaryData, Cond: CondData,
    As: ExprId, Satisfies: ExprId, AsConst: ExprId, NonNull: ExprId, Instantiation: ExprId, Jsx: JsxId,
    PrivateIdentifier, Super, TaggedTemplate, Assign, Spread: ExprId, Await, Yield, ImportCall, NewTarget,
    Other,
}

pub struct IfData { test_expr: ExprId, yes: StmtId, no: StmtId, }

pub struct TryData { block: StmtId, finalizer: StmtId, }
pub union(enum) StmtKind {
    Empty, Directive, Fn: FnId, Interface, TypeAlias, ExportAsNamespace, Import, ExportNamed, Expr: ExprId,
    ExportDefault: ExprId, Var: []const VarDeclId, Class: ClassId, Enum: EnumId, Module: NamespaceId,
    ImportEquals: ImportEqualsId, If: IfData, Try: TryData, ExportStar: bool, Block: []const StmtId, Other,
}
pub union(enum) PatKind { Missing, Ident: Atom, Array: []const ElemId, Object: []const PropId, }
pub union(enum) FnBody { Block: []const StmtId, Expr: ExprId, None, }

pub struct BuiltinEntry {
    id: BuiltinId, kind: BuiltinKind, flags: u32, holder: BuiltinId?, is_added_at_first_read: bool,
    is_well_known_symbol: bool, is_left_out_by_bun_run: bool,
}

pub struct BuiltinPathStep { id: BuiltinId, mutability: Mutability, }

pub struct RemovableOptions {
    ignores_pure_annotations: bool,
    has_no_bundle: bool,
    jsx_has_side_effects: bool,
    minify_syntax: bool,
    fn minifies_syntax(): bool { return _.minify_syntax; }
}

pub struct ExprNode {
    kind: ExprKind, pos: u32, is_dead: bool, decision: Decision, reads_member: bool, folded: FoldedValue,
    has_import_site: bool, is_evaluated_ident: bool, has_dynamic_lookup: bool, binding: Binding,
    member_key: MemberKeyInfo?, builtin_id: BuiltinId?, builtin_mutability: Mutability?,
    pure_builtin: BuiltinPathStep?, global_path: []const BuiltinPathStep,
    is_constant_under_minify_syntax: bool, is_name_resolved_by_transpiler: bool,
    has_module_member_binding: bool, reads_only_initialized: bool, is_name_initialized: bool,
    is_member_initialized: bool,
}

pub struct StmtNode { kind: StmtKind, loc: TextRange, is_dead: bool, is_erased: bool, }

pub struct VarDeclNode { flags: u32, kind: VarKind, pat: PatId, init: ExprId, }

pub struct PatNode { kind: PatKind, has_dynamic_lookup: bool, }

pub struct ElemNode { pat: PatId, default_expr: ExprId, }

pub struct PropNode {
    kind: PropKind, key: PropKey, name_kind: NameKind, value: ExprId, pat_value: PatId, default_expr: ExprId,
    is_rest: bool,
}

pub struct ClassNode {
    flags: u32, modifiers: []const ModifierId, extends: ExprId, other_extends_len: usize,
    members: []const MemberId, has_valid_heritage: bool,
}

pub struct MemberNode {
    flags: u32, kind: MemberKind, key: PropKey, modifiers: []const ModifierId, init: ExprId, func: FnId,
    has_runtime_member: bool,
}

pub struct CallNode { callee: ExprId, args: []const ExprId, is_pure: bool, }

pub struct JsxNode { tag: ExprId, attrs: []const PropId, children: []const ExprId, }

pub struct EnumNode { stmt: StmtId, members: []const EnumMemberId, first_member: u32, }

pub struct EnumMemberNode { name: Atom, loc: TextRange, computed_name: ExprId, init: ExprId, owner: EnumId, }

pub struct ImportEqualsNode { flags: u32, target: ImportEqualsTarget, root_binding: Binding, }

pub struct ImportNode { phase: ImportPhase, }

pub struct FnNode { body: FnBody, params: []const ParamId, }

pub struct ParamNode { modifiers: []const ModifierId, }

pub struct SymbolNode {
    stability: BindingStability, decls: []const Decl, builtin_id: BuiltinId?, is_initialized: bool,
    has_initializer_run: bool,
}

pub struct ModuleGraphInfo { file: FileId, may_run_before_flag: bool, may_run_before_ring_flag: bool, }

pub struct HirData {
    module_format: ModuleFormat,
    source_kind: SourceKind,
    exprs: []const ExprNode,
    stmts: []const StmtNode,
    var_decls: []const VarDeclNode,
    pats: []const PatNode,
    elems: []const ElemNode,
    props: []const PropNode,
    classes: []const ClassNode,
    members: []const MemberNode,
    calls: []const CallNode,
    jsx_nodes: []const JsxNode,
    enums: []const EnumNode,
    enum_members: []const EnumMemberNode,
    import_equals: []const ImportEqualsNode,
    imports: []const ImportNode,
    fns: []const FnNode,
    params: []const ParamNode,
    modifiers: []const ModifierKind,
    symbols: []const SymbolNode,
    namespace_makes_object: []const bool,
    builtins: []const BuiltinEntry,
    atom_strings: []const []const u8,
    fn skip_type_assertions(initial: ExprId): ExprId {
        let cur = initial;
        while (cur != NO_EXPR) {
            switch (_.exprs[cur].kind) {
                .As => |inner| cur = inner,
                .Satisfies => |inner| cur = inner,
                .AsConst => |inner| cur = inner,
                .NonNull => |inner| cur = inner,
                .Instantiation => |inner| cur = inner,
                else => return cur,
            }
        }
        return cur;
    }
    fn atom_bytes(atom: Atom): []const u8 {
        if (atom < _.atom_strings.len) { return _.atom_strings[atom]; }
        return "";
    }
    fn builtin_entry(id: BuiltinId): BuiltinEntry {
        for (entry of _.builtins) { if (entry.id == id) return entry; }
        return BuiltinEntry{
            .id = id,
            .kind = .Object,
            .flags = 0,
            .holder = null,
            .is_added_at_first_read = false,
            .is_well_known_symbol = false,
            .is_left_out_by_bun_run = false,
        };
    }
}
/// `&&`, `||`, `??` or `+`, where both operands can run.
pub fn primitive_of_operator(op: BinOp, left: Primitive, right: Primitive): Primitive {
    switch (op) {
        .And, .Or => return left.merge(right),
        .Nullish => {
            if (left == .Null || left == .Undefined) return right;
            if (left == .Unknown || (left == .Mixed && right == .Unknown)) return .Unknown;
            return left;
        },
        else => {
            if (left == .String || right == .String) return .String;
            if (left == .BigInt || right == .BigInt) return .BigInt;
            if (left.is_one_kind() && right.is_one_kind()) return .Number;
            return .Mixed;
        },
    }
}

pub fn is_read_without_code(entry: BuiltinEntry, place: PlaceInPath): bool {
    const is_lazy = (entry.flags & BUILTIN_FLAG_IS_LAZILY_CREATED) != 0;
    return switch (entry.kind) {
        .DataProperty => place == .Global && is_lazy,
        .Accessor, .NativeBinding => false,
        .Function, .Object => place == .Global || !is_lazy,
    };
}

pub fn is_read_left_out_by_bun_run(entry: BuiltinEntry): bool { return entry.is_left_out_by_bun_run; }

pub fn is_name_left_out_by_bun_run(name: []const u8): bool {
    const pure_globals: [12][]const u8 = [
        "Object",
        "Array",
        "Number",
        "String",
        "Boolean",
        "Symbol",
        "BigInt",
        "Math",
        "Date",
        "RegExp",
        "Promise",
        "JSON",
    ];
    for (g of pure_globals) { if (std.mem.eql(u8, name, g)) return true; }
    return false;
}

pub fn is_arithmetic(op: BinOp): bool {
    return switch (op) {
        .Add, .Sub, .Mul, .Div, .Rem, .Pow, .Shl, .Shr, .UShr, .BitAnd, .BitOr, .BitXor => true,
        else => false,
    };
}

pub fn find_written_name(key: PropKey, name_kind: NameKind): Atom? {
    const is_written_name = name_kind == .Identifier || name_kind == .StringLiteral;
    if (!is_written_name) return null;
    return switch (key) {
        .Name => |name| name,
        .None, .Private, .Computed => null,
    };
}

pub struct ClassChecks {
    heritage: bool,
    keys: std.array_list.Managed(MemberId),
    static fn init(allocator: std.mem.Allocator): ClassChecks {
        return ClassChecks{ .heritage = false, .keys = std.array_list.Managed(MemberId).init(allocator) };
    }
    ~init() { _.keys.deinit(); }
    fn is_empty(): bool { return !_.heritage && _.keys.items.len == 0; }
}

pub struct BinaryFrame { op: BinOp, left: ExprId, right: ExprId, is_taken: bool, }

pub struct PrimFrame { op: BinOp, right: ExprId, }

pub struct Removable {
    allocator: std.mem.Allocator,
    hir: *const HirData,
    options: RemovableOptions,
    hoists_classes: bool,
    modules: ModuleGraphInfo?,
    member_constants: std.AutoHashMap(EnumMemberId, Primitive?),
    /// Every member with a lower number has an entry in `member_constants`.
    settled_members: u32,
    parents_above_long_chains: std.AutoHashMap(ExprId, Parent),
    is_value_taken: bool,
    is_below_void: bool,
    has_class_that_may_throw: bool,
    static fn of_file(allocator: std.mem.Allocator, hir: *const HirData, options: RemovableOptions): Removable {
        return Removable{
            .allocator = allocator,
            .hir = hir,
            .options = options,
            .hoists_classes = hir.source_kind == .Program,
            .modules = null,
            .member_constants = std.AutoHashMap(EnumMemberId, Primitive?).init(allocator),
            .settled_members = 0,
            .parents_above_long_chains = std.AutoHashMap(ExprId, Parent).init(allocator),
            .is_value_taken = false,
            .is_below_void = false,
            .has_class_that_may_throw = false,
        };
    }
    ~init() { _.member_constants.deinit(); _.parents_above_long_chains.deinit(); }
    fn set_modules(*_, info: ModuleGraphInfo) { _.modules = info; }
    fn may_run_before(info: ModuleGraphInfo): bool {
        if (_.is_below_void) { return info.may_run_before_ring_flag; }
        return info.may_run_before_flag;
    }
    fn stored_value(*_, value: ExprId): bool! {
        const before = _.is_value_taken;
        _.is_value_taken = true;
        const answer = _.expression(value)?;
        _.is_value_taken = before;
        return answer;
    }
    fn statement(*_, stmt_id: StmtId): bool! {
        if (_.never_runs(stmt_id) || _.hir.stmts[stmt_id].is_erased) { return true; }
        switch (_.hir.stmts[stmt_id].kind) {
            .Empty,
            .Directive,
            .Fn,
            .Interface,
            .TypeAlias,
            .ExportAsNamespace,
            .Import,
            .ExportNamed,
            => return true,
            .Expr => |expr| {
                const before = _.is_value_taken;
                _.is_value_taken = false;
                const answer = _.expression(expr)?;
                _.is_value_taken = before;
                return answer;
            },
            .ExportDefault => |expr| return _.stored_value(expr),
            .Var => |declarations| {
                for (decl of declarations) { if (!(_.declaration(decl)?)) return false; }
                return true;
            },
            .Class => |class_id| return _.class(class_id),
            .Enum => |enum_id| return _.enumeration(enum_id),
            .Module => |ns_id| return !_.hir.namespace_makes_object[ns_id],
            .ImportEquals => |alias_id| return _.import_equals(alias_id),
            .If => |d| { return (_.stored_value(d.test_expr)?) && _.never_runs(d.yes) && _.never_runs(d.no); },
            .Try => |d| { return (_.enclosed_block(d.block)?) && (_.enclosed_block(d.finalizer)?); },
            .ExportStar => |type_only| return type_only,
            .Block, .Other => return false,
        }
    }
    fn declaration(*_, decl_id: VarDeclId): bool! {
        const node = _.hir.var_decls[decl_id];
        if ((node.flags & FLAG_AMBIENT) != 0) { return true; }
        let disposes_nothing = false;
        switch (node.kind) {
            .Var, .Let, .Const => disposes_nothing = true,
            .Using => {
                if (node.init == NO_EXPR) {
                    disposes_nothing = true;
                } else {
                    const lit = _.literal(node.init)?;
                    disposes_nothing = lit != null && (lit.? == .Null || lit.? == .Undefined);
                }
            },
            .AwaitUsing => disposes_nothing = false,
        }
        if (!disposes_nothing) return false;
        const before = _.is_value_taken;
        _.is_value_taken = true;
        const pat_ok = _.pattern(node.pat, node.init)?;
        const init_ok = pat_ok && (_.expression(node.init)?);
        _.is_value_taken = before;
        return init_ok;
    }
    fn pattern(*_, pat_id: PatId, value: ExprId): bool! {
        let literal_kind: ExprKind? = null;
        if (value != NO_EXPR) { literal_kind = _.hir.exprs[_.hir.skip_type_assertions(value)].kind; }
        switch (_.hir.pats[pat_id].kind) {
            .Missing => return true,
            .Ident => return !_.hir.pats[pat_id].has_dynamic_lookup,
            .Array => |elements| {
                const is_array_lit = if (lk := literal_kind) switch (lk) {
                    .Array => true,
                    else => false,
                } else false;
                if (!is_array_lit) return false;
                for (elem_id of elements) {
                    const elem = _.hir.elems[elem_id];
                    const binds_a_name = switch (_.hir.pats[elem.pat].kind) {
                        .Missing, .Ident => true,
                        .Object, .Array => false,
                    };
                    if (!binds_a_name || !(_.expression(elem.default_expr)?)) return false;
                }
                return true;
            },
            .Object => |properties| {
                const lk = literal_kind ?? return false;
                const written: []const PropId = switch (lk) {
                    .Object => |w| w,
                    else => return false,
                };
                for (prop_id of written) { if (!_.has_plain_key(prop_id)) return false; }
                let last_written_under = std.AutoHashMap(Atom, PropId).init(_.allocator);
                defer last_written_under.deinit();
                for (prop_id of written) {
                    const node = _.hir.props[prop_id];
                    if (name := find_written_name(node.key, node.name_kind)) { last_written_under.put(name, prop_id)?; }
                }
                for (prop_id of properties) {
                    const prop = _.hir.props[prop_id];
                    if (prop.is_rest) return false;
                    if (!(_.expression(prop.default_expr)?)) return false;
                    const name = find_written_name(prop.key, prop.name_kind) ?? return false;
                    const written_prop = last_written_under.get(name) ?? return false;
                    const read = _.find_data_of_property(written_prop) ?? return false;
                    if (!(_.pattern(prop.pat_value, read)?)) return false;
                }
                return true;
            },
        }
    }
    fn class(*_, class_id: ClassId): bool! {
        let checks_opt = _.find_class_checks(class_id)?;
        if (checks_opt != null) {
            const empty = checks_opt.?.is_empty();
            checks_opt.?.~init();
            return empty;
        }
        return false;
    }
    fn find_class_of_declaration(*_, decl_id: VarDeclId): (ClassId?)! {
        const node = _.hir.var_decls[decl_id];
        if (node.init == NO_EXPR) return null;
        const is_plain = node.kind == .Var || node.kind == .Let || node.kind == .Const;
        if (!is_plain) return null;
        switch (_.hir.exprs[node.init].kind) {
            .Class => |class_id| {
                if (_.pattern(node.pat, node.init)?) { return class_id; }
                return null;
            },
            else => return null,
        }
    }
    fn find_class_checks(*_, class_id: ClassId): (ClassChecks?)! {
        const node = _.hir.classes[class_id];
        let checks = ClassChecks.init(_.allocator);
        errdefer checks.~init();
        if ((node.flags & FLAG_AMBIENT) != 0) { return checks; }
        if (node.extends != NO_EXPR) { _.has_class_that_may_throw = true; }
        if (_.has_decorator(node.modifiers) || node.other_extends_len != 0) { checks.~init(); return null; }
        const valid_heritage = node.has_valid_heritage;
        const before = _.is_value_taken;
        _.is_value_taken = valid_heritage;
        const extends_ok = _.expression(node.extends)?;
        _.is_value_taken = before;
        if (!extends_ok) { checks.~init(); return null; }
        checks.heritage = !valid_heritage;
        for (member_id of node.members) {
            const converts_opt = _.member(member_id)?;
            if (converts := converts_opt) {
                if (converts) { checks.keys.append(member_id)?; }
            } else { checks.~init(); return null; }
        }
        return checks;
    }
    fn expression(*_, expr_id: ExprId): bool! {
        if (decided := _.decided_expression(expr_id)) { return decided; }
        return _.undecided_expression(expr_id);
    }
    fn decided_expression(expr_id: ExprId): bool? {
        if (expr_id == NO_EXPR || _.hir.exprs[expr_id].is_dead) { return true; }
        const node = _.hir.exprs[expr_id];
        switch (node.decision) {
            .Constant, .Data => return true,
            .GlobalPath, .DeferredData => return false,
            .Unknown => {},
        }
        const is_constant = !node.reads_member && _.find_constant(expr_id) != null;
        if (is_constant) return true;
        return null;
    }
    fn undecided_expression(*_, expr_id: ExprId): bool! {
        const node = _.hir.exprs[expr_id];
        switch (node.kind) {
            .Ident => return _.identifier(expr_id),
            .Template => |substitutions| {
                for (sub of substitutions) { if (!(_.expression(sub)?) || (_.primitive(sub)?) == .Unknown) return false; }
                return true;
            },
            .Array => |items| {
                for (item of items) {
                    const ok = (_.expression(item)?) || (_.is_spread_of_removable_literal(item)?);
                    if (!ok) return false;
                }
                return true;
            },
            .Object => |properties| {
                for (prop_id of properties) { if (!(_.property(prop_id)?)) return false; }
                return true;
            },
            .Class => |class_id| return _.class(class_id),
            .Dot, .Index => return _.member_read(expr_id),
            .Call => |call_id| return _.call_expression(expr_id, call_id, false),
            .New => |call_id| return _.call_expression(expr_id, call_id, true),
            .Unary => |u| return _.unary(u.op, u.operand),
            .Binary => |b| return _.binary(b.op, b.left, b.right),
            .Cond => |c| {
                if (!(_.expression(c.test_expr)?)) return false;
                const arms: [2]ExprId = [c.yes, c.no];
                if (_.is_decided_by_member_read(c.test_expr, arms[0..2])) return false;
                const yes_ok = _.is_guarded_free_name(c.yes, c.test_expr, true) || (_.expression(c.yes)?);
                if (!yes_ok) return false;
                return _.is_guarded_free_name(c.no, c.test_expr, false) || (_.expression(c.no)?);
            },
            .As => |inner| return _.expression(inner),
            .Satisfies => |inner| return _.expression(inner),
            .AsConst => |inner| return _.expression(inner),
            .NonNull => |inner| return _.expression(inner),
            .Instantiation => |inner| return _.expression(inner),
            .Jsx => |element| return _.jsx(element),
            .PrivateIdentifier,
            .Super,
            .TaggedTemplate,
            .Assign,
            .Spread,
            .Await,
            .Yield,
            .ImportCall,
            .NewTarget,
            => return false,
            else => return true,
        }
    }
    fn call_expression(*_, expr_id: ExprId, call_id: CallId, is_construction: bool): bool! {
        const call = _.hir.calls[call_id];
        const is_marked = call.is_pure && !_.options.ignores_pure_annotations;
        if (!is_marked && !(is_construction && (_.constructs_without_effects(call)?))) { return false; }
        if (_.hir.exprs[expr_id].has_import_site) return false;
        if (!_.hir.exprs[call.callee].reads_only_initialized) return false;
        for (arg of call.args) { if (!(_.expression(arg)?)) return false; }
        return true;
    }
    fn is_spread_of_removable_literal(*_, item: ExprId): bool! {
        const spread_expr: ExprId = switch (_.hir.exprs[item].kind) {
            .Spread => |s| s,
            else => return false,
        };
        const clean = _.hir.skip_type_assertions(spread_expr);
        const is_array = switch (_.hir.exprs[clean].kind) {
            .Array => true,
            else => false,
        };
        return is_array && (_.expression(clean)?);
    }
    fn constructs_without_effects(*_, call: CallNode): bool! {
        const callee = _.hir.skip_type_assertions(call.callee);
        const binding = _.find_static_binding(callee) ?? return false;
        switch (binding) {
            .Free => {},
            else => return false,
        }
        const constructor = _.hir.exprs[callee].builtin_id ?? return false;
        const is_left_out = _.options.minifies_syntax()
            && (!_.is_value_taken || !_.options.has_no_bundle);
        let may_be_replaced = false;
        if (mut_val := _.hir.exprs[callee].builtin_mutability) { may_be_replaced = mut_val != .AlwaysLocked; }
        if (may_be_replaced && !is_left_out) { return false; }
        if (call.args.len != 1) {
            return call.args.len == 0
                && (constructor == BUILTIN_MAP
                    || constructor == BUILTIN_SET
                    || constructor == BUILTIN_WEAK_MAP
                    || constructor == BUILTIN_WEAK_SET
                    || constructor == BUILTIN_DATE);
        }
        const argument = _.hir.skip_type_assertions(call.args[0]);
        const lit = _.literal(argument)?;
        const is_lit_nullish = lit != null && (lit.? == .Null || lit.? == .Undefined);
        const is_null_node = switch (_.hir.exprs[argument].kind) {
            .Null => true,
            else => false,
        };
        const is_nullish = is_lit_nullish || is_null_node;
        const elements: ([]const ExprId)? = switch (_.hir.exprs[argument].kind) {
            .Array => |elems| elems,
            else => null,
        };
        if (constructor == BUILTIN_SET) { return is_nullish || elements != null; }
        if (constructor == BUILTIN_MAP) {
            if (is_nullish) return true;
            const elems = elements ?? return false;
            for (elem of elems) {
                const clean = _.hir.skip_type_assertions(elem);
                switch (_.hir.exprs[clean].kind) {
                    .Array => {},
                    else => return false,
                }
            }
            return true;
        }
        if (constructor == BUILTIN_WEAK_MAP || constructor == BUILTIN_WEAK_SET) {
            if (is_nullish) return true;
            const elems = elements ?? return false;
            return elems.len == 0;
        }
        if (constructor == BUILTIN_DATE) {
            const prim = _.primitive(argument)?;
            return switch (prim) {
                .Null, .Undefined, .Boolean, .Number, .String => true,
                .BigInt, .Unknown, .Mixed => false,
            };
        }
        return false;
    }
    fn never_runs(stmt_id: StmtId): bool { return stmt_id == NO_STMT || _.hir.stmts[stmt_id].is_dead; }
    fn enclosed_block(*_, block: StmtId): bool! {
        if (_.never_runs(block)) return true;
        const statements: []const StmtId = switch (_.hir.stmts[block].kind) {
            .Block => |stmts| stmts,
            else => return false,
        };
        for (stmt_id of statements) {
            let stays_inside = false;
            switch (_.hir.stmts[stmt_id].kind) {
                .Var => |declarations| {
                    stays_inside = true;
                    for (decl of declarations) {
                        if (_.hir.var_decls[decl].kind == .Var) { stays_inside = false; break; }
                    }
                },
                .Empty, .Expr, .Class, .Try => stays_inside = true,
                else => stays_inside = false,
            }
            if (!stays_inside || !(_.statement(stmt_id)?)) return false;
        }
        return true;
    }
    fn enumeration(*_, decl_id: EnumId): bool! {
        for (member_id of _.hir.enums[decl_id].members) {
            const node = _.hir.enum_members[member_id];
            if (node.computed_name != NO_EXPR) return false;
            const known_const = _.member_constant(member_id)?;
            const reads_mem = node.init != NO_EXPR && _.hir.exprs[node.init].reads_member;
            const is_known = known_const != null && !reads_mem;
            if (!is_known && !(_.stored_value(node.init)?)) return false;
        }
        return true;
    }
    fn import_equals(alias_id: ImportEqualsId): bool {
        const node = _.hir.import_equals[alias_id];
        if ((node.flags & (FLAG_TYPE_ONLY | FLAG_AMBIENT)) != 0) { return true; }
        return switch (node.target) {
            .Require => false,
            .Entity => |names| {
                const is_name_of_file = switch (node.root_binding) {
                    .Symbol => |sym| _.hir.symbols[sym].stability != .ContainerMember,
                    .Arguments, .CommonJs, .Free => false,
                };
                return (node.flags & FLAG_EXPORT) == 0 || (names.len == 1 && is_name_of_file);
            },
        };
    }
    fn has_decorator(modifiers: []const ModifierId): bool {
        for (mod_id of modifiers) { if (_.hir.modifiers[mod_id] == .Decorator) return true; }
        return false;
    }
    fn member_key(*_, member_id: MemberId): (bool?)! {
        const node = _.hir.members[member_id];
        const is_static = (node.flags & FLAG_STATIC) != 0;
        let key_expr: ExprId = NO_EXPR;
        switch (node.key) {
            .None, .Private => return false,
            .Name => |name| { if (!is_static || name != KNOWN_PROTOTYPE) return false; return null; },
            .Computed => |k| key_expr = _.hir.skip_type_assertions(k),
        }
        const is_reference = switch (_.hir.exprs[key_expr].kind) {
            .Ident, .Dot => true,
            else => false,
        };
        if (lit := _.literal(key_expr)?) {
            if (!_.hir.exprs[key_expr].is_constant_under_minify_syntax
                && _.find_enum_member(key_expr) == null)
            { _.has_class_that_may_throw = true; }
            let may_be_prototype = false;
            if (lit == .String) {
                if (text := _.find_string(key_expr)) {
                    may_be_prototype = text == KNOWN_PROTOTYPE;
                } else { may_be_prototype = true; }
            }
            if (!is_static || !may_be_prototype) return false;
            return null;
        }
        if (!is_reference || !(_.stored_value(key_expr)?)) { return null; }
        if (pure_b := _.hir.exprs[key_expr].pure_builtin) {
            if (pure_b.mutability == .AlwaysLocked
                && _.hir.builtin_entry(pure_b.id).is_well_known_symbol)
            { return false; }
        }
        if (!is_static) return true;
        return null;
    }
    fn member(*_, member_id: MemberId): (bool?)! {
        const node = _.hir.members[member_id];
        if (!node.has_runtime_member) return false;
        const converts_key = (_.member_key(member_id)?) ?? return null;
        if (_.has_decorator(node.modifiers)) return null;
        let is_removable = false;
        switch (node.kind) {
            .Property => { is_removable = (node.flags & FLAG_STATIC) == 0 || (_.stored_value(node.init)?); },
            .StaticBlock => {
                if (node.func != NO_FN) {
                    switch (_.hir.fns[node.func].body) {
                        .Block => |stmts| {
                            is_removable = true;
                            for (stmt_id of stmts) {
                                if (!(_.statement(stmt_id)?)) { is_removable = false; break; }
                            }
                        },
                        .None, .Expr => is_removable = false,
                    }
                }
            },
            .CallSignature, .ConstructSignature, .IndexSignature => is_removable = true,
            else => {
                is_removable = true;
                if (node.func != NO_FN) {
                    for (param_id of _.hir.fns[node.func].params) {
                        if (_.has_decorator(_.hir.params[param_id].modifiers)) { is_removable = false; break; }
                    }
                }
            },
        }
        if (is_removable) return converts_key;
        return null;
    }
    fn property(*_, prop_id: PropId): bool! {
        const node = _.hir.props[prop_id];
        const plain_key = switch (node.key) {
            .None, .Name, .Private => true,
            .Computed => |key| (_.literal(key)?) != null,
        };
        const copies_nothing = node.kind != .Spread;
        return plain_key && copies_nothing && (_.expression(node.value)?);
    }
    fn has_plain_key(prop_id: PropId): bool {
        const node = _.hir.props[prop_id];
        if (node.kind == .Spread) return false;
        if (name := find_written_name(node.key, node.name_kind)) { return name != KNOWN_PROTO; }
        return false;
    }
    fn find_data_of_property(prop_id: PropId): ExprId? {
        const node = _.hir.props[prop_id];
        return switch (node.kind) {
            .Init, .Shorthand, .Method => node.value,
            .Getter, .Setter, .Spread => null,
        };
    }
    fn jsx(*_, element: JsxId): bool! {
        if (_.options.ignores_pure_annotations || _.options.jsx_has_side_effects) { return false; }
        const node = _.hir.jsx_nodes[element];
        if (!(_.expression(node.tag)?)) return false;
        for (attr of node.attrs) { if (!(_.property(attr)?)) return false; }
        for (child of node.children) { if (!(_.expression(child)?)) return false; }
        return true;
    }
    fn unary(*_, op: UnOp, operand: ExprId): bool! {
        switch (op) {
            .Void => {
                if (_.is_below_void) {
                    const before = _.is_value_taken;
                    _.is_value_taken = false;
                    const ans = _.expression(operand)?;
                    _.is_value_taken = before;
                    return ans;
                }
                _.has_class_that_may_throw = false;
                _.is_below_void = true;
                const before1 = _.is_value_taken;
                _.is_value_taken = false;
                const first_ans = _.expression(operand)?;
                _.is_value_taken = before1;
                _.is_below_void = false;
                if (!first_ans) return false;
                if (!_.has_class_that_may_throw) return true;
                const before2 = _.is_value_taken;
                _.is_value_taken = false;
                const second_ans = _.expression(operand)?;
                _.is_value_taken = before2;
                return second_ans;
            },
            .Not => return _.expression(operand),
            .Typeof => {
                const name = _.hir.skip_type_assertions(operand);
                if (_.find_static_binding(name) != null) { return _.hir.exprs[name].is_name_initialized; }
                return _.expression(operand);
            },
            .Plus, .Minus => return _.has_folded_sign(operand),
            else => return false,
        }
    }
    fn binary(*_, op: BinOp, left: ExprId, right: ExprId): bool! {
        const saved_taken = _.is_value_taken;
        const ans = _.binary_chain(op, left, right)?;
        _.is_value_taken = saved_taken;
        return ans;
    }
    /// A chain of operators nests on the left, as deep as it is long.
    fn binary_chain(*_, init_op: BinOp, init_left: ExprId, init_right: ExprId): bool! {
        let outer = std.array_list.Managed(BinaryFrame).init(_.allocator);
        defer outer.deinit();
        let op = init_op;
        let left = init_left;
        let right = init_right;
        let is_innermost_removable = false;
        while (true) {
            if (!(_.converts_nothing(op, left, right)?)) { return false; }
            outer.append(BinaryFrame{ .op = op, .left = left, .right = right, .is_taken = _.is_value_taken })?;
            if (op == .Comma) { _.is_value_taken = false; }
            if (decided := _.decided_expression(left)) { is_innermost_removable = decided; break; }
            switch (_.hir.exprs[left].kind) {
                .Binary => |inner| {
                    op = inner.op;
                    left = inner.left;
                    right = inner.right;
                },
                else => { is_innermost_removable = _.undecided_expression(left)?; break; },
            }
        }
        if (!is_innermost_removable) return false;
        let i: usize = outer.items.len;
        while (i > 0) {
            i -= 1;
            const frame = outer.items[i];
            _.is_value_taken = frame.is_taken;
            const is_guarded = (frame.op == .Or || frame.op == .And)
                && _.is_guarded_free_name(frame.right, frame.left, frame.op == .And);
            const single: [1]ExprId = [frame.right];
            if (_.is_decided_by_member_read(frame.left, single[0..1])) return false;
            if (!is_guarded && !(_.expression(frame.right)?)) return false;
        }
        return true;
    }
    fn converts_nothing(*_, op: BinOp, left: ExprId, right: ExprId): bool! {
        switch (op) {
            .EqEqEq, .NotEqEq, .Comma, .Nullish, .Or, .And => return true,
            .EqEq, .NotEq => {
                const kind = _.primitive(left)?;
                return kind.is_one_kind() && kind == (_.primitive(right)?);
            },
            .Lt, .Le, .Gt, .Ge => {
                const kind = _.primitive(left)?;
                const is_ord = kind == .String || kind == .Number || kind == .BigInt;
                return is_ord && kind == (_.primitive(right)?);
            },
            else => return false,
        }
    }
    fn is_decided_by_member_read(test_expr: ExprId, arms: []const ExprId): bool {
        if (!_.hir.exprs[test_expr].reads_member) return false;
        for (arm of arms) { if (_.hir.exprs[arm].is_dead) return true; }
        return false;
    }
    fn identifier(*_, ident_expr: ExprId): bool! {
        if (!_.hir.exprs[ident_expr].is_evaluated_ident) { return true; }
        const binding = _.find_static_binding(ident_expr) ?? return false;
        return switch (binding) {
            .Symbol => |symbol| switch (_.hir.symbols[symbol].stability) {
                .ContainerMember => (_.inlined_member(ident_expr)?) != null,
                else => _.hir.symbols[symbol].is_initialized,
            },
            .Arguments => |unit| switch (unit) {
                .Function => true,
                .File, .FieldInitializer => false,
            },
            .CommonJs => |variable| switch (variable) {
                .Module, .Exports => _.hir.module_format == .CommonJs,
                else => false,
            },
            .Free => _.is_builtin_read(ident_expr),
        };
    }
    fn find_static_binding(name_expr: ExprId): Binding? {
        const node = _.hir.exprs[name_expr];
        const is_ident = switch (node.kind) { .Ident => true, else => false };
        if (is_ident && node.is_evaluated_ident && !node.has_dynamic_lookup) { return node.binding; }
        return null;
    }
    fn find_free_name(expr_id: ExprId): Atom? {
        const name = _.hir.skip_type_assertions(expr_id);
        const text: Atom = switch (_.hir.exprs[name].kind) {
            .Ident => |a| a,
            else => return null,
        };
        if (b := _.find_static_binding(name)) {
            switch (b) {
                .Free => return text,
                else => return null,
            }
        }
        return null;
    }
    fn find_link(expr_id: ExprId): LinkInfo? {
        const node = _.hir.exprs[expr_id];
        const chain: Chain = switch (node.kind) {
            .Dot => |d| d.chain,
            .Index => |d| d.chain,
            else => return null,
        };
        if (chain != .No) return null;
        const mk = node.member_key ?? return null;
        return switch (mk.key) {
            .Name => |name| LinkInfo{ .object = _.hir.skip_type_assertions(mk.object), .name = name },
            .PrivateName, .Computed => null,
        };
    }
    fn member_read(*_, expr_id: ExprId): bool! {
        const link = _.find_link(expr_id) ?? return false;
        switch (_.hir.exprs[link.object].kind) {
            .ImportMeta => {
                const prop = _.hir.exprs[expr_id].builtin_id;
                if (p := prop) { return p != BUILTIN_IMPORT_META_MAIN && p != BUILTIN_IMPORT_META_HOT; }
                return true;
            },
            else => {},
        }
        let is_export_of_namespace = false;
        if (b := _.find_static_binding(link.object)) {
            switch (b) {
                .Symbol => |symbol| {
                    const sym_node = _.hir.symbols[symbol];
                    if (sym_node.decls.len == 1) {
                        switch (sym_node.decls[0]) {
                            .ImportNamespace => |import_id| {
                                let is_global = false;
                                if (bid := sym_node.builtin_id) {
                                    const entry = _.hir.builtin_entry(bid);
                                    is_global = entry.holder != null && entry.holder.? == BUILTIN_GLOBAL_THIS;
                                }
                                is_export_of_namespace = _.hir.imports[import_id].phase == .Evaluation && !is_global;
                            },
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }
        if ((is_export_of_namespace || _.is_bound_to_binding(expr_id, link.object))
            && _.hir.exprs[expr_id].is_member_initialized)
        { return true; }
        if ((_.inlined_member(expr_id)?) != null) return true;
        return _.is_builtin_read(expr_id);
    }
    fn is_bound_to_binding(member_expr: ExprId, object: ExprId): bool {
        const b = _.find_static_binding(object) ?? return false;
        const symbol: SymbolId = switch (b) {
            .Symbol => |s| s,
            else => return false,
        };
        // `lib.f; var lib = require("./x.mjs");` reads a member of undefined.
        return _.hir.symbols[symbol].has_initializer_run
            && _.modules != null
            && _.hir.exprs[member_expr].has_module_member_binding;
    }
    fn is_builtin_read(expr_id: ExprId): bool {
        const steps = _.hir.exprs[expr_id].global_path;
        if (steps.len == 0) return false;
        const global = steps[steps.len - 1];
        const members = steps[0 .. steps.len - 1];
        let is_locked = true;
        for (step of steps) {
            if (step.mutability != .AlwaysLocked) { is_locked = false; break; }
        }
        const is_unused = !_.is_value_taken;
        let is_name_left_out = false;
        if (is_unused || !_.options.has_no_bundle) {
            if (name := _.find_free_name(expr_id)) {
                is_name_left_out = is_name_left_out_by_bun_run(_.hir.atom_bytes(name));
            }
        }
        if (!is_locked && !(members.len == 0 && is_name_left_out)) { return false; }
        let is_left_out = false;
        for (member_step of members) {
            const entry = _.hir.builtin_entry(member_step.id);
            if (is_unused && is_read_left_out_by_bun_run(entry)) { is_left_out = true; }
            if (!is_read_without_code(entry, .Member)) return false;
            if (!is_left_out && entry.is_added_at_first_read) return false;
        }
        return is_read_without_code(_.hir.builtin_entry(global.id), .Global);
    }
    fn is_guarded_free_name(value: ExprId, guard: ExprId, is_yes_branch: bool): bool {
        const name = _.find_free_name(value) ?? return false;
        const clean_guard = _.hir.skip_type_assertions(guard);
        const bin: BinaryData = switch (_.hir.exprs[clean_guard].kind) {
            .Binary => |b| b,
            else => return false,
        };
        let tested: ExprId = NO_EXPR;
        let text: Atom = 0;
        let is_flipped = false;
        if (left_text := _.find_string(bin.left)) {
            tested = bin.right;
            text = left_text;
            is_flipped = true;
        } else if (right_text := _.find_string(bin.right)) {
            tested = bin.left;
            text = right_text;
            is_flipped = false;
        } else { return false; }
        const clean_tested = _.hir.skip_type_assertions(tested);
        const operand: ExprId = switch (_.hir.exprs[clean_tested].kind) {
            .Unary => |u| if (u.op == .Typeof) u.operand else return false,
            else => return false,
        };
        const found_name = _.find_free_name(operand) ?? return false;
        if (found_name != name) return false;
        const is_undefined = text == KNOWN_UNDEFINED;
        const is_before_undefined = std.mem.eql(u8, _.hir.atom_bytes(text), "u");
        return switch (bin.op) {
            .EqEqEq, .EqEq => is_undefined != is_yes_branch,
            .NotEqEq, .NotEq => is_undefined == is_yes_branch,
            .Lt, .Le => is_before_undefined && (is_yes_branch != is_flipped),
            .Gt, .Ge => is_before_undefined && (is_yes_branch == is_flipped),
            else => false,
        };
    }
    fn find_string(expr_id: ExprId): Atom? {
        const c = _.find_constant(_.hir.skip_type_assertions(expr_id)) ?? return null;
        return switch (c) {
            .String => |text| text,
            else => null,
        };
    }
    fn find_constant(expr_id: ExprId): Constant? {
        const node = _.hir.exprs[expr_id];
        return switch (node.folded) {
            .Constant => |c| c,
            .ConstantOutsideDeadZone => |c| if (node.reads_only_initialized) c else null,
            .Unknown => null,
        };
    }
    fn literal(*_, raw_expr: ExprId): (Primitive?)! {
        const expr_id = _.hir.skip_type_assertions(raw_expr);
        if (constant := _.find_constant(expr_id)) { return Primitive.of_constant(constant); }
        if (b := _.find_static_binding(expr_id)) {
            switch (b) {
                .Free => {
                    const bid = _.hir.exprs[expr_id].builtin_id ?? return null;
                    if (bid == BUILTIN_UNDEFINED) return .Undefined;
                    if (bid == BUILTIN_NAN || bid == BUILTIN_INFINITY) return .Number;
                    return null;
                },
                else => {},
            }
        }
        switch (_.hir.exprs[expr_id].kind) {
            .Unary => |u| {
                if (u.op == .Plus || u.op == .Minus) { if (_.has_folded_sign(u.operand)?) return .Number; return null; }
            },
            else => {},
        }
        return _.inlined_member(expr_id);
    }
    fn has_folded_sign(*_, operand: ExprId): bool! {
        const lit = (_.literal(operand)?) ?? return false;
        return switch (lit) {
            .Null, .Undefined, .Boolean, .Number, .String => true,
            .BigInt, .Unknown, .Mixed => false,
        };
    }
    fn inlined_member(*_, reference: ExprId): (Primitive?)! {
        const member_id = _.find_enum_member(reference) ?? return null;
        const position = _.hir.exprs[reference].pos;
        let is_visited_before = _.hir.enum_members[member_id].loc.end <= position;
        if (!is_visited_before) {
            is_visited_before = true;
            for (decl of _.hir.enums) {
                const written_at = _.hir.stmts[decl.stmt].loc;
                if (position >= written_at.pos && position < written_at.end) { is_visited_before = false; break; }
            }
        }
        if (!is_visited_before) return null;
        return _.member_constant(member_id);
    }
    fn find_enum_member(reference: ExprId): EnumMemberId? {
        if (link := _.find_link(reference)) {
            if (!_.hir.exprs[reference].is_name_resolved_by_transpiler) { return null; }
            const obj_binding = _.find_static_binding(link.object) ?? return null;
            const obj_sym: SymbolId = switch (obj_binding) {
                .Symbol => |s| s,
                else => return null,
            };
            let found: EnumMemberId? = null;
            for (decl of _.hir.symbols[obj_sym].decls) {
                const enum_id: EnumId = switch (decl) {
                    .Enum => |e| e,
                    else => return null,
                };
                if (found == null) {
                    for (m_id of _.hir.enums[enum_id].members) {
                        if (_.hir.enum_members[m_id].name == link.name) { found = m_id; break; }
                    }
                }
            }
            return found;
        }
        const ref_binding = _.find_static_binding(reference) ?? return null;
        const ref_sym: SymbolId = switch (ref_binding) {
            .Symbol => |s| s,
            else => return null,
        };
        const decls = _.hir.symbols[ref_sym].decls;
        if (decls.len == 1) {
            switch (decls[0]) {
                .EnumMember => |m| return m,
                else => {},
            }
        }
        return null;
    }
    fn member_constant(*_, member_id: EnumMemberId): (Primitive?)! {
        if (cached := _.member_constants.get(member_id)) { return cached; }
        // An initializer names members that are written in front of it, which have lower numbers.
        // They are settled from the first on, so a question about one member never stands inside
        // a question about another, however long the chain.
        let earlier: u32 = _.settled_members;
        while (earlier <= member_id) : (earlier += 1) {
            if (!_.member_constants.contains(earlier)) {
                _.member_constants.put(earlier, null)?;
                const constant = _.compute_member_constant(earlier)?;
                _.member_constants.put(earlier, constant)?;
            }
            if (earlier + 1 > _.settled_members) { _.settled_members = earlier + 1; }
        }
        return _.member_constants.get(member_id) ?? null;
    }
    fn compute_member_constant(*_, member_id: EnumMemberId): (Primitive?)! {
        const decl_id = _.hir.enum_members[member_id].owner;
        if (decl_id == NO_ENUM) return null;
        const first = _.hir.enums[decl_id].first_member;
        let counted_from = member_id;
        let constant: Primitive? = null;
        while (true) {
            const node = _.hir.enum_members[counted_from];
            if (node.computed_name != NO_EXPR) { constant = null; break; }
            if (node.init != NO_EXPR) { constant = _.enum_constant(node.init)?; break; }
            if (counted_from == first) { constant = .Number; break; }
            counted_from -= 1;
            if (before := _.member_constants.get(counted_from)) { constant = before; break; }
        }
        if (counted_from == member_id) { return constant; }
        const counted: Primitive? = if (c := constant) (if (c == .Number) .Number else null) else null;
        let passed: u32 = counted_from + 1;
        while (passed < member_id) : (passed += 1) { _.member_constants.put(passed, counted)?; }
        return counted;
    }
    fn enum_constant(*_, initializer: ExprId): (Primitive?)! {
        const clean_init = _.hir.skip_type_assertions(initializer);
        let operand = clean_init;
        while (true) {
            if (lit := _.literal(operand)?) {
                const is_initializer = operand == clean_init;
                const is_constant = lit == .Number || (lit == .String && is_initializer);
                if (is_constant) return lit;
                return null;
            }
            let innermost: ExprId = NO_EXPR;
            switch (_.hir.exprs[operand].kind) {
                .Unary => |u| {
                    if (u.op == .Plus || u.op == .Minus || u.op == .BitNot) {
                        innermost = u.operand;
                    } else { return null; }
                },
                .Binary => |b| {
                    if (!is_arithmetic(b.op)) return null;
                    const right_const = _.enum_constant(b.right)?;
                    if (right_const == null || right_const.? != .Number) return null;
                    innermost = b.left;
                },
                else => return null,
            }
            operand = _.hir.skip_type_assertions(innermost);
        }
    }
    fn primitive_of_either(*_, first: ExprId, second: ExprId): Primitive! {
        const first_dead = _.hir.exprs[first].is_dead;
        const second_dead = _.hir.exprs[second].is_dead;
        if (first_dead) return _.primitive(second);
        if (second_dead) return _.primitive(first);
        const p1 = _.primitive(first)?;
        const p2 = _.primitive(second)?;
        return p1.merge(p2);
    }
    fn primitive(*_, initial_expr: ExprId): Primitive! {
        let outer = std.array_list.Managed(PrimFrame).init(_.allocator);
        defer outer.deinit();
        let expr_id = initial_expr;
        let innermost: Primitive = .Unknown;
        while (true) {
            expr_id = _.hir.skip_type_assertions(expr_id);
            if (lit := _.literal(expr_id)?) { innermost = lit; break; }
            const bin: BinaryData = switch (_.hir.exprs[expr_id].kind) {
                .Binary => |b| b,
                else => { innermost = _.primitive_of_operand(expr_id)?; break; },
            };
            switch (bin.op) {
                .Comma => expr_id = bin.right,
                .And, .Or => {
                    if (_.hir.exprs[bin.left].is_dead) {
                        expr_id = bin.right;
                    } else if (_.hir.exprs[bin.right].is_dead) {
                        expr_id = bin.left;
                    } else {
                        outer.append(PrimFrame{ .op = bin.op, .right = bin.right })?;
                        expr_id = bin.left;
                    }
                },
                .Nullish => {
                    if (_.hir.exprs[bin.right].is_dead) {
                        expr_id = bin.left;
                    } else {
                        outer.append(PrimFrame{ .op = bin.op, .right = bin.right })?;
                        expr_id = bin.left;
                    }
                },
                .Add => {
                    outer.append(PrimFrame{ .op = bin.op, .right = bin.right })?;
                    expr_id = bin.left;
                },
                .EqEqEq, .NotEqEq, .EqEq, .NotEq, .Lt, .Le, .Gt, .Ge, .In, .Instanceof => { innermost = .Boolean; break; },
                else => { innermost = .Mixed; break; },
            }
        }
        let acc = innermost;
        let i: usize = outer.items.len;
        while (i > 0) {
            i -= 1;
            const frame = outer.items[i];
            const right_prim = _.primitive(frame.right)?;
            acc = primitive_of_operator(frame.op, acc, right_prim);
        }
        return acc;
    }
    fn primitive_of_operand(*_, expr_id: ExprId): Primitive! {
        return switch (_.hir.exprs[expr_id].kind) {
            .Null => .Null,
            .True, .False => .Boolean,
            .Number => .Number,
            .BigInt => .BigInt,
            .String, .Template, .JsxText => .String,
            .Cond => |c| _.primitive_of_either(c.yes, c.no),
            .Unary => |u| switch (u.op) {
                .Void => .Undefined,
                .Typeof => .String,
                .Not, .Delete => .Boolean,
                .Plus => .Number,
                .Minus, .BitNot => {
                    const p = _.primitive(u.operand)?;
                    return switch (p) {
                        .BigInt => .BigInt,
                        .Unknown, .Mixed => .Mixed,
                        else => .Number,
                    };
                },
                .PreInc, .PreDec, .PostInc, .PostDec => .Mixed,
            },
            else => .Unknown,
        };
    }
}
