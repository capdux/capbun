// Source: bun-v1.5.0 src/sema/check/aot/member_types.rs | Eco: standalone
//! Resolves AOT object member types, written vs checked property annotations, and symbol member metadata.

pub type FileId = u32;
pub type Atom = u32;
pub type ExprId = u32;
pub type CallId = u32;
pub type FnId = u32;
pub type PatId = u32;
pub type VarDeclId = u32;
pub type MemberId = u32;
pub type ParamId = u32;
pub type TypeNodeId = u32;
pub type TypeId = u32;
pub type MapperId = u32;
pub type ComponentsId = u32;
pub type SymbolId = u32;

pub const TYPE_NODE_NONE: TypeNodeId = 0xFFFF_FFFF;
pub const COMPONENTS_NONE: ComponentsId = 0xFFFF_FFFF;
pub const MAPPER_IDENTITY: MapperId = 0;
pub const TYPE_STRING: TypeId = 1;
pub const TYPE_NUMBER: TypeId = 2;
pub const TYPE_SYMBOL: TypeId = 3;
pub const TYPE_UNDEFINED: TypeId = 4;
pub const TYPE_NEVER: TypeId = 5;
pub const TYPE_UNKNOWN: TypeId = 6;

pub const PROP_OPTIONAL: u32 = 1 << 0;
pub const PROP_READONLY: u32 = 1 << 1;
pub const PROP_METHOD: u32 = 1 << 2;
pub const PROP_ACCESSOR: u32 = 1 << 3;
pub const PROP_WRITE_ONLY: u32 = 1 << 4;

pub struct Sym {
    file: FileId = 0,
    id: SymbolId = 0,
    fn eql(other: Sym): bool { return _.file == other.file && _.id == other.id; }
}

pub enum SymbolNameKind: u8 { Symbol, Private }
pub enum VarKind: u8 { Var, Let, Const }
pub enum MemberKind: u8 { Property, Method, Getter, Setter, Other }
pub enum IndexKey: u8 { String, Number, Symbol, Pattern }
pub enum ObjectMemberKind: u8 { Field, Method, Getter, Setter, GetterAndSetter }
pub enum GaveUp: u8 { Unresolved, ErrorType, FlowAnalysisDisabled, UnreachedNode, OutOfStack }
pub enum FileTrust: u8 { Untrusted, Trusted }

pub union(enum) MemberName { String: Atom, Symbol: Atom, Private: Atom }
pub union(enum) CheckedType { Ok: TypeId, Err: GaveUp }

pub union(enum) WrittenType {
    Written: TypeId,
    Unwritten: void,
    GaveUp: GaveUp,

    static fn fromResult(res: CheckedType): WrittenType {
        return switch (res) { .Ok ty => WrittenType{ Written: ty }, .Err reason => WrittenType{ GaveUp: reason } };
    }
    fn eql(other: WrittenType): bool {
        return switch (_) {
            .Written a => switch (other) { .Written b => a == b, else => false },
            .Unwritten => switch (other) { .Unwritten => true, else => false },
            .GaveUp a => switch (other) { .GaveUp b => a == b, else => false },
        };
    }
}

pub struct PositionTypes { written: WrittenType = WrittenType{ Unwritten: {} }, checked: CheckedType = CheckedType{ Ok: TYPE_UNKNOWN } }
pub struct ListedMember { name: MemberName = MemberName{ String: 0 }, kind: ObjectMemberKind = .Field, is_optional: bool = false, property_index: u32 = 0 }
pub struct ObjectMember { name: MemberName = MemberName{ String: 0 }, kind: ObjectMemberKind = .Field, types: PositionTypes = PositionTypes{}, is_optional: bool = false, is_readonly: bool = false }
pub struct CheckedMember { name: MemberName = MemberName{ String: 0 }, kind: ObjectMemberKind = .Field, checked: CheckedType = CheckedType{ Ok: TYPE_UNKNOWN }, is_optional: bool = false, is_readonly: bool = false }
pub struct IndexSignature { key: IndexKey = .Pattern, types: PositionTypes = PositionTypes{}, is_readonly: bool = false }
pub struct UniqueSymbolCreation { file: FileId = 0, call_number: u32 = 0, description: Atom? = null }
pub union(enum) SymbolCreation { Unique: UniqueSymbolCreation, Registered: Atom }
pub union(enum) UniqueSymbolDecl { Variable: Sym, SymbolConstructor: void }
pub struct UniqueSymbolData { symbol: UniqueSymbolDecl = UniqueSymbolDecl{ SymbolConstructor: {} }, name: Atom = 0 }
pub union(enum) TypeData { UniqueSymbol: UniqueSymbolData, Other: void }
pub union(enum) Decl { Var: PatId, Member: MemberId, ParameterProperty: ParamId, Other: void }
pub union(enum) PatParent { Var: VarDeclId, Other: void }
pub union(enum) MemberOwner { Class: u32, Other: void }
pub union(enum) ExprKind { Ident: Atom, Call: CallId, String: Atom, Other: void }
pub struct VarDeclInfo { kind: VarKind = .Var, has_ty: bool = false, init: ExprId? = null }
pub struct MemberInfo { kind: MemberKind = .Other, ty: TypeNodeId = TYPE_NODE_NONE, func: FnId = 0 }
pub struct FileDecl { file: FileId = 0, decl: Decl = Decl{ Other: {} } }
pub struct FileMember { file: FileId = 0, member: MemberId = 0 }
pub struct IndexInfo { key: TypeId = TYPE_UNKNOWN, value: TypeId = TYPE_UNKNOWN, readonly: bool = false, declaration: FileMember? = null, components: ComponentsId = COMPONENTS_NONE }
pub struct IntersectedSource { whole: TypeId = TYPE_UNKNOWN, parts: []const Prop = [] }
pub struct CopySource { declared: []const Prop = [] }
pub union(enum) PropSource { Type: TypeId, Literal: void, ReverseMapped: void, Symbol: Sym, Intersected: IntersectedSource, Mapped: TypeId, Copy: CopySource }
pub struct Prop { name: Atom = 0, flags: u32 = 0, mapper: MapperId = MAPPER_IDENTITY, source: PropSource = PropSource{ Literal: {} } }
pub struct MappedOrigin { file: FileId = 0, node: u32 = 0 }
pub union(enum) Annotation { Node: TypeNodeId, Signature: void, Missing: void }
pub struct AnnotatedDeclaration { file: FileId = 0, decl: Decl = Decl{ Other: {} }, node: TypeNodeId = TYPE_NODE_NONE }
pub union(enum) Annotations { NoneYet: void, Signatures: void, Nodes: AnnotatedDeclaration, Mixed: void, Missing: void }
pub union(enum) OptAnnotatedResult { Ok: AnnotatedDeclaration?, Err: GaveUp }

pub struct TypeIdList {
    ptr: ([*]TypeId!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn slice(): []const TypeId { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]TypeId = undefined; return e[0..0]; }
    fn push(*_, ty: TypeId) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(TypeId, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = ty; } }
        _.len_val += 1;
    }
    ~init() {
        unsafe { if (p := _.ptr) { std.heap.c_allocator.free(p[0.._.cap_val]); _.ptr = null; _.len_val = 0; _.cap_val = 0; } }
    }
}

pub struct WrittenParts {
    types: TypeIdList = TypeIdList{},
    gave_up: GaveUp? = null,
    has_unwritten: bool = false,

    fn add(*_, part: WrittenType) {
        switch (part) {
            .Written ty => _.types.push(ty),
            .Unwritten => _.has_unwritten = true,
            .GaveUp reason => { if (_.gave_up == null) _.gave_up = reason; },
        }
    }
    fn isEveryPartWritten(): bool { return _.types.len_val != 0 && !_.has_unwritten && _.gave_up == null; }
    fn stateWithoutType(): WrittenType {
        if (reason := _.gave_up) return WrittenType{ GaveUp: reason };
        return WrittenType{ Unwritten: {} };
    }
    ~init() { _.types.~init(); }
}

pub fn writtenAsChecked(written: WrittenType, checked: CheckedType): WrittenType {
    return switch (written) {
        .Written form => switch (checked) {
            .Ok ty => if (form != ty) WrittenType{ Unwritten: {} } else written,
            .Err reason => WrittenType{ GaveUp: reason },
        },
        .Unwritten => written,
        .GaveUp _ => written,
    };
}

pub fn memberKind(flags: u32): ObjectMemberKind {
    if ((flags & PROP_METHOD) != 0) return .Method;
    if ((flags & PROP_ACCESSOR) == 0) return .Field;
    if ((flags & PROP_WRITE_ONLY) != 0) return .Setter;
    if ((flags & PROP_READONLY) != 0) return .Getter;
    return .GetterAndSetter;
}

pub fn indexKey(key: TypeId): IndexKey {
    if (key == TYPE_STRING) return .String;
    if (key == TYPE_NUMBER) return .Number;
    if (key == TYPE_SYMBOL) return .Symbol;
    return .Pattern;
}

pub struct QueriesHost {
    ctx: *!? = null,
    symbol_name_kind: *const fn (*!?, Atom) SymbolNameKind?,
    expr_kind: *const fn (*!?, FileId, ExprId) ExprKind,
    symbol_of_identifier: *const fn (*!?, FileId, ExprId, Atom) Sym?,
    resolve_alias_if_needed: *const fn (*!?, Sym) Sym?,
    type_of_symbol: *const fn (*!?, Sym) TypeId,
    type_data: *const fn (*!?, TypeId) TypeData,
    canonical_symbol: *const fn (*!?, FileId, SymbolId) Sym,
    property_name_of_type: *const fn (*!?, TypeId) Atom?,
    symbol_decls: *const fn (*!?, FileId, SymbolId) []const Decl,
    pat_parent: *const fn (*!?, FileId, PatId) PatParent,
    var_decl: *const fn (*!?, FileId, VarDeclId) VarDeclInfo,
    is_js: *const fn (*!?, FileId) bool,
    key_type_of_name: *const fn (*!?, Atom) TypeId?,
    call_callee: *const fn (*!?, FileId, CallId) ExprId,
    call_args: *const fn (*!?, FileId, CallId) []const ExprId,
    is_symbol_or_symbol_for_call: *const fn (*!?, FileId, ExprId) bool,
    is_stack_low: *const fn (*!?) bool,
    member_info: *const fn (*!?, FileId, MemberId) MemberInfo,
    param_ty: *const fn (*!?, FileId, ParamId) TypeNodeId,
    fn_ret: *const fn (*!?, FileId, FnId) TypeNodeId,
    fn_effective_setter_ty: *const fn (*!?, FileId, FnId) TypeNodeId,
    member_owner: *const fn (*!?, FileId, MemberId) MemberOwner,
    file_trust: *const fn (*!?, FileId) FileTrust,
    member_trust: *const fn (*!?, []const FileDecl) FileTrust,
    written_form: *const fn (*!?, FileId, TypeNodeId) CheckedType,
    type_from_node: *const fn (*!?, FileId, TypeNodeId) TypeId,
    instantiate: *const fn (*!?, TypeId, MapperId) TypeId,
    resolved: *const fn (*!?, TypeId) CheckedType,
    applicable_index_info: *const fn (*!?, TypeId, TypeId) IndexInfo?,
    mapped_origin: *const fn (*!?, TypeId) MappedOrigin?,
    mapped_decl_ty: *const fn (*!?, FileId, u32) TypeNodeId,
    is_type_function_file: *const fn (*!?, FileId) bool,
    mentions_untrusted_alias: *const fn (*!?, FileId, TypeNodeId) bool,
    mapped_modifiers_type: *const fn (*!?, TypeId) TypeId?,
    mapped_name_type: *const fn (*!?, TypeId) TypeId?,
    mapped_type_param: *const fn (*!?, TypeId) TypeId,
    is_assignable: *const fn (*!?, TypeId, TypeId) bool,
    synthetic_origin: *const fn (*!?, TypeId, *const Prop!) (*const Prop!)?,
    note_inferred_member: *const fn (*!?),
    declarations_of_property: *const fn (*!?, Sym) []const FileDecl,
    type_of_prop: *const fn (*!?, *const Prop!, MapperId) TypeId,
    is_union: *const fn (*!?, TypeId) bool,
    make_union: *const fn (*!?, []const TypeId) TypeId,
    make_intersection: *const fn (*!?, []const TypeId) TypeId,
    type_parts: *const fn (*!?, TypeId) []const TypeId,
    filter_out_undefined: *const fn (*!?, TypeId) TypeId,
}

pub struct Queries {
    host: QueriesHost,

    fn memberName(name: Atom): MemberName {
        if (k := _.host.symbol_name_kind(_.host.ctx, name)) {
            return switch (k) { .Symbol => MemberName{ Symbol: name }, .Private => MemberName{ Private: name } };
        }
        return MemberName{ String: name };
    }

    fn symbolMemberName(*_, file: FileId, key: ExprId): Atom? {
        const name = switch (_.host.expr_kind(_.host.ctx, file, key)) { .Ident n => n, else => return null };
        const raw_opt = _.host.symbol_of_identifier(_.host.ctx, file, key, name);
        if (raw_opt == null) return null;
        const named_opt = _.host.resolve_alias_if_needed(_.host.ctx, raw_opt.?);
        if (named_opt == null) return null;
        const named = named_opt.?;
        const ty = _.host.type_of_symbol(_.host.ctx, named);
        const variable = switch (_.host.type_data(_.host.ctx, ty)) {
            .UniqueSymbol us => switch (us.symbol) { .Variable v => v, else => return null },
            else => return null,
        };
        const c1 = _.host.canonical_symbol(_.host.ctx, named.file, named.id);
        const c2 = _.host.canonical_symbol(_.host.ctx, variable.file, variable.id);
        if (c1.eql(c2) || _.isConstantWithWrittenType(named)) {
            return _.host.property_name_of_type(_.host.ctx, ty);
        }
        return null;
    }

    fn isConstantWithWrittenType(named: Sym): bool {
        const decls = _.host.symbol_decls(_.host.ctx, named.file, named.id);
        if (decls.len != 1) return false;
        const pattern = switch (decls[0]) { .Var p => p, else => return false };
        const decl_id = switch (_.host.pat_parent(_.host.ctx, named.file, pattern)) { .Var d => d, else => return false };
        const decl = _.host.var_decl(_.host.ctx, named.file, decl_id);
        return !_.host.is_js(_.host.ctx, named.file) && decl.kind == .Const && decl.has_ty;
    }

    fn memberOfSymbolConstructor(*_, name: Atom): Atom? {
        const key_opt = _.host.key_type_of_name(_.host.ctx, name);
        if (key_opt == null) return null;
        return switch (_.host.type_data(_.host.ctx, key_opt.?)) {
            .UniqueSymbol us => switch (us.symbol) { .SymbolConstructor => us.name, else => null },
            else => null,
        };
    }

    fn symbolCreation(*_, name: Atom): SymbolCreation? {
        const key_opt = _.host.key_type_of_name(_.host.ctx, name);
        if (key_opt == null) return null;
        const variable = switch (_.host.type_data(_.host.ctx, key_opt.?)) {
            .UniqueSymbol us => switch (us.symbol) { .Variable v => v, else => return null },
            else => return null,
        };
        const decls = _.host.symbol_decls(_.host.ctx, variable.file, variable.id);
        if (decls.len != 1) return null;
        const pattern = switch (decls[0]) { .Var p => p, else => return null };
        const decl_id = switch (_.host.pat_parent(_.host.ctx, variable.file, pattern)) { .Var d => d, else => return null };
        const init_opt = _.host.var_decl(_.host.ctx, variable.file, decl_id).init;
        if (init_opt == null) return null;
        const initializer = init_opt.?;
        const call = switch (_.host.expr_kind(_.host.ctx, variable.file, initializer)) { .Call c => c, else => return null };
        const callee = _.host.call_callee(_.host.ctx, variable.file, call);
        if (!_.host.is_symbol_or_symbol_for_call(_.host.ctx, variable.file, initializer)) return null;
        const args = _.host.call_args(_.host.ctx, variable.file, call);
        let description: Atom? = null;
        if (args.len == 1) {
            description = switch (_.host.expr_kind(_.host.ctx, variable.file, args[0])) { .String text => text, else => return null };
        } else if (args.len > 1) {
            return null;
        }
        return switch (_.host.expr_kind(_.host.ctx, variable.file, callee)) {
            .Ident _ => SymbolCreation{ Unique: UniqueSymbolCreation{ file: variable.file, call_number: call, description: description } },
            else => if (description != null) SymbolCreation{ Registered: description.? } else null,
        };
    }

    fn listedMemberOfProp(prop: Prop, property_index: u32): ListedMember {
        const is_copied = switch (prop.source) { .Copy _ => true, else => false };
        const raw_kind = memberKind(prop.flags);
        const kind: ObjectMemberKind = if (is_copied && (raw_kind == .Getter || raw_kind == .Setter || raw_kind == .GetterAndSetter)) .Field else raw_kind;
        return ListedMember{
            name: _.memberName(prop.name),
            kind: kind,
            is_optional: (prop.flags & PROP_OPTIONAL) != 0,
            property_index: property_index,
        };
    }

    fn memberOfProp(*_, prop: *const Prop!, written_outer: MapperId, checked_outer: MapperId): ObjectMember {
        const p = unsafe { prop.* };
        return ObjectMember{
            name: _.memberName(p.name),
            kind: memberKind(p.flags),
            types: _.typesOfProp(prop, written_outer, checked_outer),
            is_optional: (p.flags & PROP_OPTIONAL) != 0,
            is_readonly: (p.flags & PROP_READONLY) != 0,
        };
    }

    fn typesOfProp(*_, prop: *const Prop!, written_outer: MapperId, checked_outer: MapperId): PositionTypes {
        return PositionTypes{
            written: _.writtenOfProp(prop, written_outer),
            checked: _.typeWithoutOptionalUndefined(prop, checked_outer),
        };
    }

    fn checkedMemberOfProp(*_, prop: *const Prop!, outer: MapperId): CheckedMember {
        const p = unsafe { prop.* };
        return CheckedMember{
            name: _.memberName(p.name),
            kind: memberKind(p.flags),
            checked: _.typeWithoutOptionalUndefined(prop, outer),
            is_optional: (p.flags & PROP_OPTIONAL) != 0,
            is_readonly: (p.flags & PROP_READONLY) != 0,
        };
    }

    fn indexSignature(*_, owner: TypeId, info: IndexInfo, written_mapper: MapperId, checked_mapper: MapperId): IndexSignature {
        return IndexSignature{
            key: indexKey(info.key),
            types: PositionTypes{
                written: _.writtenOfIndexInfo(owner, info, written_mapper),
                checked: _.indexValueType(info, checked_mapper),
            },
            is_readonly: info.readonly,
        };
    }

    fn writtenOfIndexInfo(*_, owner: TypeId, info: IndexInfo, mapper: MapperId): WrittenType {
        if (_.host.is_stack_low(_.host.ctx)) return WrittenType{ GaveUp: .Unresolved };
        if (info.declaration == null) {
            if (info.components != COMPONENTS_NONE) return WrittenType{ Unwritten: {} };
            return _.writtenOfMappedIndex(owner, info, mapper);
        }
        const decl = info.declaration.?;
        const node = _.host.member_info(_.host.ctx, decl.file, decl.member).ty;
        if (_.host.file_trust(_.host.ctx, decl.file) != .Trusted || node == TYPE_NODE_NONE) return WrittenType{ Unwritten: {} };
        const form = switch (_.host.written_form(_.host.ctx, decl.file, node)) {
            .Ok f => f,
            .Err reason => return WrittenType{ GaveUp: reason },
        };
        if (form == _.host.type_from_node(_.host.ctx, decl.file, node)) {
            return WrittenType.fromResult(_.indexValueType(info, mapper));
        }
        const ty = _.host.instantiate(_.host.ctx, form, mapper);
        return WrittenType.fromResult(_.host.resolved(_.host.ctx, ty));
    }

    fn writtenOfIndexKey(*_, owner: TypeId, key: TypeId): WrittenType {
        const info_opt = _.host.applicable_index_info(_.host.ctx, owner, key);
        if (info_opt == null) return WrittenType{ Unwritten: {} };
        const info = info_opt.?;
        const written = _.writtenOfIndexInfo(owner, info, MAPPER_IDENTITY);
        return writtenAsChecked(written, _.indexValueType(info, MAPPER_IDENTITY));
    }

    fn indexValueType(*_, info: IndexInfo, mapper: MapperId): CheckedType {
        const ty = _.host.instantiate(_.host.ctx, info.value, mapper);
        return _.host.resolved(_.host.ctx, ty);
    }

    fn checkMappedTemplate(*_, mapped: TypeId): bool {
        const origin_opt = _.host.mapped_origin(_.host.ctx, mapped);
        if (origin_opt == null) return false;
        const origin = origin_opt.?;
        const template = _.host.mapped_decl_ty(_.host.ctx, origin.file, origin.node);
        return _.host.is_type_function_file(_.host.ctx, origin.file)
            && (template == TYPE_NODE_NONE || !_.host.mentions_untrusted_alias(_.host.ctx, origin.file, template));
    }

    fn hasRemappingNameType(*_, mapped: TypeId): bool {
        const nt_opt = _.host.mapped_name_type(_.host.ctx, mapped);
        if (nt_opt == null) return false;
        const key = _.host.mapped_type_param(_.host.ctx, mapped);
        return !_.host.is_assignable(_.host.ctx, nt_opt.?, key);
    }

    fn writtenOfMappedIndex(*_, mapped: TypeId, info: IndexInfo, mapper: MapperId): WrittenType {
        if (!_.checkMappedTemplate(mapped)) return WrittenType{ Unwritten: {} };
        const mt_opt = _.host.mapped_modifiers_type(_.host.ctx, mapped);
        if (mt_opt == null) return WrittenType.fromResult(_.indexValueType(info, mapper));
        if (_.hasRemappingNameType(mapped)) return WrittenType{ Unwritten: {} };
        const origin_written = _.writtenOfIndexKey(mt_opt.?, info.key);
        return switch (origin_written) {
            .Written _ => WrittenType.fromResult(_.indexValueType(info, mapper)),
            .Unwritten => WrittenType{ Unwritten: {} },
            .GaveUp reason => WrittenType{ GaveUp: reason },
        };
    }

    fn writtenOfMappedProp(*_, mapped: TypeId, prop: *const Prop!, outer: MapperId): WrittenType {
        if (!_.checkMappedTemplate(mapped)) return WrittenType{ Unwritten: {} };
        if (_.host.mapped_modifiers_type(_.host.ctx, mapped) == null) {
            return WrittenType.fromResult(_.typeWithoutOptionalUndefined(prop, outer));
        }
        if (_.hasRemappingNameType(mapped)) return WrittenType{ Unwritten: {} };
        const origin_opt = _.host.synthetic_origin(_.host.ctx, mapped, prop);
        const origin_written = if (origin_opt != null) _.writtenOfSource(origin_opt.?) else WrittenType{ Unwritten: {} };
        return switch (origin_written) {
            .Written _ => WrittenType.fromResult(_.typeWithoutOptionalUndefined(prop, outer)),
            .Unwritten => WrittenType{ Unwritten: {} },
            .GaveUp reason => WrittenType{ GaveUp: reason },
        };
    }

    fn writtenOfProp(*_, prop: *const Prop!, outer: MapperId): WrittenType {
        if (_.host.is_stack_low(_.host.ctx)) return WrittenType{ GaveUp: .Unresolved };
        const src = unsafe { prop.source };
        return switch (src) {
            .Type _ => WrittenType{ Unwritten: {} },
            .Literal => { _.host.note_inferred_member(_.host.ctx); return WrittenType{ Unwritten: {} }; },
            .ReverseMapped => { _.host.note_inferred_member(_.host.ctx); return WrittenType{ Unwritten: {} }; },
            .Symbol sym => _.writtenOfSymbol(prop, sym, outer),
            .Intersected inter => _.writtenOfParts(prop, inter.whole, inter.parts, outer),
            .Mapped mapped => _.writtenOfMappedProp(mapped, prop, outer),
            .Copy cp => _.writtenOfCopy(prop, cp.declared, outer),
        };
    }

    fn writtenOfSource(*_, source: *const Prop!): WrittenType {
        const w = _.writtenOfProp(source, MAPPER_IDENTITY);
        const written = switch (w) {
            .Written form => _.instantiateForm(source, form, MAPPER_IDENTITY),
            .Unwritten => return w,
            .GaveUp _ => return w,
        };
        return writtenAsChecked(written, _.typeWithoutOptionalUndefined(source, MAPPER_IDENTITY));
    }

    fn writtenOfCopy(*_, prop: *const Prop!, declared: []const Prop, outer: MapperId): WrittenType {
        let sources = WrittenParts{};
        let i: usize = 0;
        while (i < declared.len) : (i += 1) {
            const p_ptr: *const Prop! = unsafe { &declared[i] };
            sources.add(_.writtenOfSource(p_ptr));
        }
        if (!sources.isEveryPartWritten()) return sources.stateWithoutType();
        const checked = switch (_.typeWithoutOptionalUndefined(prop, outer)) {
            .Ok ty => ty,
            .Err reason => return WrittenType{ GaveUp: reason },
        };
        if (_.host.make_union(_.host.ctx, sources.types.slice()) == checked) return WrittenType{ Written: checked };
        return WrittenType{ Unwritten: {} };
    }

    fn writtenOfParts(*_, prop: *const Prop!, whole: TypeId, parts: []const Prop, outer: MapperId): WrittenType {
        let written = WrittenParts{};
        let i: usize = 0;
        while (i < parts.len) : (i += 1) {
            const p_ptr: *const Prop! = unsafe { &parts[i] };
            written.add(_.writtenOfProp(p_ptr, MAPPER_IDENTITY));
        }
        if (!written.isEveryPartWritten()) return written.stateWithoutType();
        if (_.host.is_union(_.host.ctx, whole)) {
            return WrittenType{ Written: _.host.make_union(_.host.ctx, written.types.slice()) };
        }
        const inter = WrittenType{ Written: _.host.make_intersection(_.host.ctx, written.types.slice()) };
        return writtenAsChecked(inter, _.typeWithoutOptionalUndefined(prop, outer));
    }

    fn writtenOfSymbol(*_, prop: *const Prop!, symbol: Sym, outer: MapperId): WrittenType {
        const declarations = _.host.declarations_of_property(_.host.ctx, symbol);
        let annotations = Annotations{ NoneYet: {} };
        for (fd of declarations) {
            switch (_.annotationOf(fd.file, fd.decl)) {
                .Missing => { annotations = Annotations{ Missing: {} }; break; },
                .Node node => switch (annotations) {
                    .NoneYet => annotations = Annotations{ Nodes: AnnotatedDeclaration{ file: fd.file, decl: fd.decl, node: node } },
                    .Nodes _ => {},
                    else => annotations = Annotations{ Mixed: {} },
                },
                .Signature => switch (annotations) {
                    .NoneYet => annotations = Annotations{ Signatures: {} },
                    .Signatures => {},
                    else => annotations = Annotations{ Mixed: {} },
                },
            }
        }
        switch (annotations) { .Missing => _.host.note_inferred_member(_.host.ctx), else => {} }
        if (_.host.member_trust(_.host.ctx, declarations) != .Trusted) return WrittenType{ Unwritten: {} };
        const first_of_only_nodes: AnnotatedDeclaration? = switch (annotations) {
            .NoneYet => {
                const ty = _.host.type_of_prop(_.host.ctx, prop, outer);
                return WrittenType.fromResult(_.host.resolved(_.host.ctx, ty));
            },
            .Signatures => {
                const ty = _.host.type_of_prop(_.host.ctx, prop, outer);
                return WrittenType.fromResult(_.host.resolved(_.host.ctx, ty));
            },
            .Nodes first => first,
            .Mixed => null,
            .Missing => null,
        };
        const flags = unsafe { prop.flags };
        const kind = memberKind(flags);
        const ann_res: OptAnnotatedResult = if (kind == .Field || kind == .Method)
            OptAnnotatedResult{ Ok: first_of_only_nodes }
        else
            _.accessorAnnotation(declarations);
        const annotated = switch (ann_res) {
            .Ok opt => if (opt != null) opt.? else return WrittenType{ Unwritten: {} },
            .Err reason => return WrittenType{ GaveUp: reason },
        };
        const form = switch (_.host.written_form(_.host.ctx, annotated.file, annotated.node)) {
            .Ok f => f,
            .Err reason => return WrittenType{ GaveUp: reason },
        };
        if (_.isClassDeclaration(annotated.file, annotated.decl)) return WrittenType{ Written: form };
        if (form == _.host.type_from_node(_.host.ctx, annotated.file, annotated.node)) {
            return WrittenType.fromResult(_.typeWithoutOptionalUndefined(prop, outer));
        }
        return _.instantiateForm(prop, form, outer);
    }

    fn instantiateForm(*_, prop: *const Prop!, form: TypeId, outer: MapperId): WrittenType {
        const mapper = unsafe { prop.mapper };
        const ty1 = _.host.instantiate(_.host.ctx, form, mapper);
        const ty2 = _.host.instantiate(_.host.ctx, ty1, outer);
        return switch (_.host.resolved(_.host.ctx, ty2)) {
            .Ok ty => WrittenType{ Written: _.withoutOptionalUndefined(prop, ty) },
            .Err reason => WrittenType{ GaveUp: reason },
        };
    }

    fn accessorAnnotation(*_, declarations: []const FileDecl): OptAnnotatedResult {
        let getter: AnnotatedDeclaration? = null;
        let setter: AnnotatedDeclaration? = null;
        for (fd of declarations) {
            const node = switch (_.annotationOf(fd.file, fd.decl)) { .Node n => n, else => continue };
            const annotated = AnnotatedDeclaration{ file: fd.file, decl: fd.decl, node: node };
            const is_getter = switch (fd.decl) { .Member m => _.host.member_info(_.host.ctx, fd.file, m).kind == .Getter, else => false };
            if (is_getter) { if (getter == null) getter = annotated; }
            else { if (setter == null) setter = annotated; }
        }
        if (read := getter) {
            if (write := setter) {
                const read_type = switch (_.host.written_form(_.host.ctx, read.file, read.node)) { .Ok ty => ty, .Err reason => return OptAnnotatedResult{ Err: reason } };
                const write_type = switch (_.host.written_form(_.host.ctx, write.file, write.node)) { .Ok ty => ty, .Err reason => return OptAnnotatedResult{ Err: reason } };
                return OptAnnotatedResult{ Ok: if (read_type == write_type) read else null };
            }
            return OptAnnotatedResult{ Ok: read };
        }
        return OptAnnotatedResult{ Ok: setter };
    }

    fn isClassDeclaration(file: FileId, decl: Decl): bool {
        return switch (decl) {
            .ParameterProperty _ => true,
            .Member m => switch (_.host.member_owner(_.host.ctx, file, m)) { .Class _ => true, else => false },
            else => false,
        };
    }

    fn annotationOf(file: FileId, decl: Decl): Annotation {
        const node: TypeNodeId = switch (decl) {
            .Member m => {
                const info = _.host.member_info(_.host.ctx, file, m);
                return switch (info.kind) {
                    .Property => if (info.ty != TYPE_NODE_NONE) Annotation{ Node: info.ty } else Annotation{ Missing: {} },
                    .Method => Annotation{ Signature: {} },
                    .Getter => {
                        const ret = _.host.fn_ret(_.host.ctx, file, info.func);
                        return if (ret != TYPE_NODE_NONE) Annotation{ Node: ret } else Annotation{ Missing: {} };
                    },
                    .Setter => {
                        const sty = _.host.fn_effective_setter_ty(_.host.ctx, file, info.func);
                        return if (sty != TYPE_NODE_NONE) Annotation{ Node: sty } else Annotation{ Missing: {} };
                    },
                    .Other => Annotation{ Missing: {} },
                };
            },
            .ParameterProperty p => _.host.param_ty(_.host.ctx, file, p),
            else => TYPE_NODE_NONE,
        };
        return if (node != TYPE_NODE_NONE) Annotation{ Node: node } else Annotation{ Missing: {} };
    }

    fn typeWithoutOptionalUndefined(*_, prop: *const Prop!, outer: MapperId): CheckedType {
        const ty = _.host.type_of_prop(_.host.ctx, prop, outer);
        const res = switch (_.host.resolved(_.host.ctx, ty)) { .Ok t => t, .Err reason => return CheckedType{ Err: reason } };
        return CheckedType{ Ok: _.withoutOptionalUndefined(prop, res) };
    }

    fn withoutOptionalUndefined(*_, prop: *const Prop!, ty: TypeId): TypeId {
        const flags = unsafe { prop.flags };
        if ((flags & PROP_OPTIONAL) == 0) return ty;
        const parts = _.host.type_parts(_.host.ctx, ty);
        let defined: TypeId = ty;
        if (parts.len == 2) {
            const first_u = parts[0] == TYPE_UNDEFINED;
            const second_u = parts[1] == TYPE_UNDEFINED;
            if (!first_u && !second_u) defined = ty
            else if (first_u && !second_u) defined = parts[1]
            else if (!first_u && second_u) defined = parts[0]
            else defined = TYPE_NEVER;
        } else {
            defined = _.host.filter_out_undefined(_.host.ctx, ty);
        }
        return if (defined == TYPE_NEVER) TYPE_UNDEFINED else defined;
    }
}
