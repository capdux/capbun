// Source: bun-v1.5.0 src/sema/check/aot/query_writer/notation.rs | Eco: standalone

pub type Atom = u32; pub type TypeId = u32; pub type FileId = u32;
pub type MemberId = u32; pub type ParamId = u32; pub type ExprId = u32;
pub type ClassId = u32; pub type FnId = u32;

pub const PRIM_STRING: u8 = 1 << 0; pub const PRIM_NUMBER: u8 = 1 << 1;
pub const PRIM_BOOLEAN: u8 = 1 << 2; pub const PRIM_BIGINT: u8 = 1 << 3; pub const PRIM_SYMBOL: u8 = 1 << 4;

pub enum GaveUp: u8 { Unsupported, Recursive, Unresolved, Dynamic }
pub enum Trust: u8 { Trusted, Untrusted }
pub enum ClassSide: u8 { Instance, Static }
pub enum ObjectMemberKind: u8 { Property, Method, Getter, Setter }
pub enum IndexKeyKind: u8 { String, Number, Symbol }
pub enum TupleElementKind: u8 { Required, Optional, Rest }
pub enum BuiltinDenotation: u8 { Instance, Constructor, Namespace }

pub struct TypeIdentity { high: u64, low: u64 }
pub union(enum) WrittenType { Written: TypeId, Unwritten, GaveUp: GaveUp }
pub union(enum) CheckedType { Ok: TypeId, Fail: GaveUp }
pub struct PositionTypes { written: WrittenType, checked: CheckedType }
pub union(enum) MemberName { String: Atom, Symbol: u32, Private: Atom }
pub union(enum) EnumValue { String: Atom, Number: u64 }
pub struct EnumConstant { value: EnumValue, reads_other_file_or_variable: bool, rests_on_inexact_power: bool }
pub struct ObjectMember { name: MemberName, kind: ObjectMemberKind, types: PositionTypes, is_optional: bool, is_readonly: bool }
pub struct IndexSignature { key: IndexKeyKind, types: PositionTypes }
pub struct SignatureParam { types: PositionTypes, is_rest: bool, is_optional: bool }
pub struct SignatureShape { parameters: []const SignatureParam, this_type: PositionTypes, result: PositionTypes, has_type_parameters: bool }
pub struct TupleElement { kind: TupleElementKind, ty: TypeId }
pub struct BuiltinTypeClass { class_index: u32, type_name: []const u8, denotation: BuiltinDenotation }
pub struct TypeArgument { parameter: TypeId, argument: TypeId }
pub struct BigIntLiteralInfo { digits: Atom, is_negative: bool }
pub struct TemplateLiteralInfo { texts: []const Atom, types: []const TypeId }
pub struct ArrayShapeInfo { element: TypeId, is_readonly: bool }
pub struct TupleShapeInfo { elements: []const TupleElement, is_readonly: bool }
pub struct BuiltinShapeInfo { builtin_cls: BuiltinTypeClass, arguments: []const TypeId }

pub union(enum) ShapeKind {
    Anything: GaveUp, TypeVariable: TypeId?, Never, Undefined, Null,
    Boolean, BooleanLiteral: bool, Number, NumberLiteral: f64, NumericEnumMember: f64,
    BigInt, BigIntLiteral: BigIntLiteralInfo, String, StringLiteral: Atom,
    TemplateLiteral: TemplateLiteralInfo, Symbol, AnyObject, Function: usize,
    ClassConstructor: ClassId, Array: ArrayShapeInfo, Tuple: TupleShapeInfo,
    Builtin: BuiltinShapeInfo, Class: ClassId, ConstructorFunctionInstance: FnId,
    Object, Union: []const TypeId, Int32: TypeId,
}
pub struct TypeShape { kind: ShapeKind, trust: Trust }
pub union(enum) MemberLookup { Absent, Member: ObjectMember, Index: IndexSignature }
pub union(enum) ClassMemberSource {
    Member: MemberId, ParameterProperty: ParamId,
    ThisStore: ExprId, PrototypeStore: ExprId, StaticStore: ExprId,
}
pub struct ClassMember {
    name: MemberName, kind: ObjectMemberKind, source: ClassMemberSource,
    types: PositionTypes, side: ClassSide, is_optional: bool,
}

pub struct ByteBuf {
    ptr: ([*]u8)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len] }; return ""; }
    fn push(*_, b: u8) {
        if (_.len == _.cap) _.grow(_.cap + 1);
        if (_.ptr != null) { unsafe { _.ptr.?[_.len] = b; } _.len += 1; }
    }
    fn push_slice(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        if (_.len + bytes.len > _.cap) _.grow(_.len + bytes.len);
        if (p := _.ptr) { unsafe { std.mem.copyForwards(u8, p[_.len..(_.len + bytes.len)], bytes); } _.len += bytes.len; }
    }
    fn push_u64_dec(*_, val: u64) {
        let tmp: [24]u8 = undefined;
        const s = std.fmt.bufPrint(tmp[0..], "{d}", .{ val }) catch "";
        _.push_slice(s);
    }
    fn push_u64_hex16(*_, val: u64) {
        let tmp: [16]u8 = undefined;
        const s = std.fmt.bufPrint(tmp[0..], "{x:0>16}", .{ val }) catch "";
        _.push_slice(s);
    }
    fn push_f64(*_, val: f64) {
        let tmp: [32]u8 = undefined;
        const s = std.fmt.bufPrint(tmp[0..], "{d}", .{ val }) catch "";
        _.push_slice(s);
    }
    fn grow(*_, min_cap: usize) {
        let new_cap: usize = if (_.cap == 0) 32 else _.cap * 2;
        while (new_cap < min_cap) { new_cap *= 2; }
        const mem = unsafe { std.heap.page_allocator.alloc(u8, new_cap) } catch return;
        if (old := _.ptr) {
            if (_.len > 0) unsafe { std.mem.copyForwards(u8, mem[0.._.len], old[0.._.len]); }
            unsafe { std.heap.page_allocator.free(old[0.._.cap]); }
        }
        _.ptr = mem.ptr; _.cap = new_cap;
    }
    static fn from_slice(bytes: []const u8): ByteBuf {
        let out = ByteBuf{}; out.push_slice(bytes); return out;
    }
    ~init() {
        if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
    }
}

fn gave_up_name(reason: GaveUp): []const u8 {
    return switch (reason) { .Unsupported => "Unsupported", .Recursive => "Recursive", .Unresolved => "Unresolved", .Dynamic => "Dynamic" };
}
fn member_kind_name(k: ObjectMemberKind): []const u8 { return switch (k) { .Property => "Property", .Method => "Method", .Getter => "Getter", .Setter => "Setter" }; }
fn index_key_name(k: IndexKeyKind): []const u8 { return switch (k) { .String => "String", .Number => "Number", .Symbol => "Symbol" }; }
fn tuple_kind_name(k: TupleElementKind): []const u8 { return switch (k) { .Required => "Required", .Optional => "Optional", .Rest => "Rest" }; }
fn denotation_name(d: BuiltinDenotation): []const u8 { return switch (d) { .Instance => "Instance", .Constructor => "Constructor", .Namespace => "Namespace" }; }
fn string_literal_text(text: []const u8): ByteBuf { let out = ByteBuf{}; out.push('"'); out.push_slice(text); out.push('"'); return out; }
fn wrapped(name: []const u8, inner: []const u8): ByteBuf { let out = ByteBuf{}; out.push_slice(name); out.push('('); out.push_slice(inner); out.push(')'); return out; }
pub fn gave_up_text(reason: GaveUp): ByteBuf { let out = ByteBuf.from_slice("gave up: "); out.push_slice(gave_up_name(reason)); return out; }
pub fn bool_text(value: bool): ByteBuf { return ByteBuf.from_slice(if (value) "true" else "false"); }
pub fn identity_text(identity: TypeIdentity): ByteBuf { let out = ByteBuf{}; out.push_u64_hex16(identity.high); out.push_u64_hex16(identity.low); return out; }
pub fn primitives_text(kinds: u8): ByteBuf {
    let out = ByteBuf{};
    const bits: [5]u8 = [PRIM_STRING, PRIM_NUMBER, PRIM_BOOLEAN, PRIM_BIGINT, PRIM_SYMBOL];
    const labels: [5][]const u8 = ["string", "number", "boolean", "bigint", "symbol"];
    let i: usize = 0;
    while (i < 5) : (i += 1) {
        if ((kinds & bits[i]) != 0) {
            if (out.len > 0) out.push(' ');
            out.push_slice(labels[i]);
        }
    }
    if (out.len == 0) out.push_slice("none");
    return out;
}

pub struct QueriesView {
    type_texts: []const []const u8 = [],
    atoms: []const []const u8 = [],
    member_starts: []const u32 = [],
    param_positions: []const u32 = [],
    expr_starts: []const u32 = [],
    fn type_text(ty: TypeId): []const u8 { return if ((ty as usize) < _.type_texts.len) _.type_texts[ty as usize] else "?"; }
    fn atom_bytes(a: Atom): []const u8 { return if ((a as usize) < _.atoms.len) _.atoms[a as usize] else ""; }
}

pub struct Writer {
    queries: QueriesView = QueriesView{},
    class_locs: []const []const u8 = [],
    fn_locs: []const []const u8 = [],

    fn class_location(cls: ClassId): []const u8 { return if ((cls as usize) < _.class_locs.len) _.class_locs[cls as usize] else "0:0"; }
    fn function_location(f: FnId): []const u8 { return if ((f as usize) < _.fn_locs.len) _.fn_locs[f as usize] else "0:0"; }
    fn line_of(file: FileId, position: u32): u32 { * = file; return position + 1; }

    fn optional_type_text(ty: TypeId?): ByteBuf {
        if (t := ty) return ByteBuf.from_slice(_.queries.type_text(t));
        return ByteBuf.from_slice("none");
    }
    fn written_text(written: WrittenType): ByteBuf {
        return switch (written) {
            .Written ty => ByteBuf.from_slice(_.queries.type_text(ty)),
            .Unwritten => ByteBuf.from_slice("unwritten"),
            .GaveUp reason => gave_up_text(reason),
        };
    }
    fn checked_text(checked: CheckedType): ByteBuf {
        return switch (checked) {
            .Ok ty => ByteBuf.from_slice(_.queries.type_text(ty)),
            .Fail reason => gave_up_text(reason),
        };
    }
    fn position_text(types: PositionTypes): ByteBuf {
        let text = _.written_text(types.written);
        text.push_slice(" checked ");
        const chk = _.checked_text(types.checked);
        text.push_slice(chk.slice());
        return text;
    }
    fn member_name_text(name: MemberName): ByteBuf {
        return switch (name) {
            .String a => ByteBuf.from_slice(_.queries.atom_bytes(a)),
            .Symbol _ => ByteBuf.from_slice("[symbol]"),
            .Private a => ByteBuf.from_slice(_.queries.atom_bytes(a)),
        };
    }
    fn enum_value_text(value: EnumValue): ByteBuf {
        return switch (value) {
            .String a => string_literal_text(_.queries.atom_bytes(a)),
            .Number bits => { let out = ByteBuf{}; out.push_f64(@as(f64, @bitCast(bits))); return out; },
        };
    }
    fn enum_constant_text(constant: EnumConstant): ByteBuf {
        let text = _.enum_value_text(constant.value);
        if (constant.reads_other_file_or_variable) text.push_slice(" reads other file or variable");
        if (constant.rests_on_inexact_power) text.push_slice(" rests on inexact power");
        return text;
    }
    fn object_member_text(member: ObjectMember): ByteBuf {
        let text = _.member_name_text(member.name);
        text.push(' '); text.push_slice(member_kind_name(member.kind)); text.push(' ');
        const pos = _.position_text(member.types);
        text.push_slice(pos.slice());
        if (member.is_optional) text.push_slice(" optional");
        if (member.is_readonly) text.push_slice(" readonly");
        return text;
    }
    fn index_signature_text(signature: IndexSignature): ByteBuf {
        let out = ByteBuf.from_slice(index_key_name(signature.key));
        out.push(' ');
        const pos = _.position_text(signature.types);
        out.push_slice(pos.slice());
        return out;
    }
    fn signature_text(signature: SignatureShape): ByteBuf {
        let inner = ByteBuf{};
        let first = true;
        for (param of signature.parameters) {
            if (!first) inner.push_slice(", ");
            first = false;
            if (param.is_rest) inner.push_slice("...");
            const pt = _.position_text(param.types);
            inner.push_slice(pt.slice());
            if (param.is_optional) inner.push('?');
        }
        let text = wrapped("", inner.slice());
        text.push_slice(" this ");
        const tt = _.position_text(signature.this_type);
        text.push_slice(tt.slice());
        text.push_slice(" returns ");
        const rt = _.position_text(signature.result);
        text.push_slice(rt.slice());
        if (signature.has_type_parameters) text.push_slice(" generic");
        return text;
    }
    fn type_list_text(types: []const TypeId, separator: []const u8): ByteBuf {
        let out = ByteBuf{};
        let first = true;
        for (ty of types) {
            if (!first) out.push_slice(separator);
            first = false;
            out.push_slice(_.queries.type_text(ty));
        }
        return out;
    }
    fn template_literal_text(texts: []const Atom, types: []const TypeId): ByteBuf {
        let out = ByteBuf{};
        let i: usize = 0;
        while (i < texts.len) : (i += 1) {
            if (i > 0) out.push_slice(", ");
            const lit = string_literal_text(_.queries.atom_bytes(texts[i]));
            out.push_slice(lit.slice());
            if (i < types.len) { out.push_slice(", "); out.push_slice(_.queries.type_text(types[i])); }
        }
        return out;
    }
    fn tuple_text(elements: []const TupleElement, is_readonly: bool): ByteBuf {
        let out = ByteBuf{};
        if (is_readonly) out.push_slice("readonly ");
        let first = true;
        for (el of elements) {
            if (!first) out.push_slice(", ");
            first = false;
            out.push_slice(tuple_kind_name(el.kind));
            out.push(' ');
            out.push_slice(_.queries.type_text(el.ty));
        }
        return out;
    }
    fn builtin_text(builtin_cls: BuiltinTypeClass, arguments: []const TypeId): ByteBuf {
        let out = ByteBuf{};
        out.push_u64_dec(builtin_cls.class_index as u64);
        out.push('.'); out.push_slice(builtin_cls.type_name);
        out.push(' '); out.push_slice(denotation_name(builtin_cls.denotation));
        if (arguments.len > 0) {
            out.push_slice("; ");
            const args = _.type_list_text(arguments, ", ");
            out.push_slice(args.slice());
        }
        return out;
    }
    fn type_argument_text(pair: TypeArgument): ByteBuf {
        let out = ByteBuf.from_slice(_.queries.type_text(pair.parameter));
        out.push_slice(" = ");
        out.push_slice(_.queries.type_text(pair.argument));
        return out;
    }
    fn shape_text(shape: TypeShape): ByteBuf {
        let text = _.shape_kind_text(shape.kind);
        if (shape.trust == .Untrusted) text.push_slice(" untrusted");
        return text;
    }
    fn shape_kind_text(kind: ShapeKind): ByteBuf {
        return switch (kind) {
            .Anything reason => wrapped("Anything", gave_up_name(reason)),
            .TypeVariable c => { const inner = _.optional_type_text(c); return wrapped("TypeVariable", inner.slice()); },
            .Never => ByteBuf.from_slice("Never"),
            .Undefined => ByteBuf.from_slice("Undefined"),
            .Null => ByteBuf.from_slice("Null"),
            .Boolean => ByteBuf.from_slice("Boolean"),
            .BooleanLiteral v => { const inner = bool_text(v); return wrapped("BooleanLiteral", inner.slice()); },
            .Number => ByteBuf.from_slice("Number"),
            .NumberLiteral v => { let b = ByteBuf{}; b.push_f64(v); return wrapped("NumberLiteral", b.slice()); },
            .NumericEnumMember v => { let b = ByteBuf{}; b.push_f64(v); return wrapped("NumericEnumMember", b.slice()); },
            .BigInt => ByteBuf.from_slice("BigInt"),
            .BigIntLiteral info => {
                let b = ByteBuf{};
                if (info.is_negative) b.push('-');
                b.push_slice(_.queries.atom_bytes(info.digits));
                return wrapped("BigIntLiteral", b.slice());
            },
            .String => ByteBuf.from_slice("String"),
            .StringLiteral a => { const s = string_literal_text(_.queries.atom_bytes(a)); return wrapped("StringLiteral", s.slice()); },
            .TemplateLiteral info => { const s = _.template_literal_text(info.texts, info.types); return wrapped("TemplateLiteral", s.slice()); },
            .Symbol => ByteBuf.from_slice("Symbol"),
            .AnyObject => ByteBuf.from_slice("AnyObject"),
            .Function count => { let b = ByteBuf{}; b.push_u64_dec(count as u64); return wrapped("Function", b.slice()); },
            .ClassConstructor cls => wrapped("ClassConstructor", _.class_location(cls)),
            .Array info => {
                let b = ByteBuf{};
                if (info.is_readonly) b.push_slice("readonly ");
                b.push_slice(_.queries.type_text(info.element));
                return wrapped("Array", b.slice());
            },
            .Tuple info => { const s = _.tuple_text(info.elements, info.is_readonly); return wrapped("Tuple", s.slice()); },
            .Builtin info => { const s = _.builtin_text(info.builtin_cls, info.arguments); return wrapped("Builtin", s.slice()); },
            .Class cls => wrapped("Class", _.class_location(cls)),
            .ConstructorFunctionInstance f => wrapped("ConstructorFunctionInstance", _.function_location(f)),
            .Object => ByteBuf.from_slice("Object"),
            .Union types => { const s = _.type_list_text(types, " | "); return wrapped("Union", s.slice()); },
            .Int32 base => wrapped("Int32", _.queries.type_text(base)),
        };
    }
    fn member_lookup_text(lookup: MemberLookup): ByteBuf {
        return switch (lookup) {
            .Absent => ByteBuf.from_slice("absent"),
            .Member m => { let out = ByteBuf.from_slice("member "); const mt = _.object_member_text(m); out.push_slice(mt.slice()); return out; },
            .Index sig => { let out = ByteBuf.from_slice("index "); const st = _.index_signature_text(sig); out.push_slice(st.slice()); return out; },
        };
    }
    fn class_member_text(file: FileId, member: ClassMember): ByteBuf {
        let source_name: []const u8 = "";
        let position: u32 = 0;
        switch (member.source) {
            .Member id => { source_name = "Member"; position = if ((id as usize) < _.queries.member_starts.len) _.queries.member_starts[id as usize] else 0; },
            .ParameterProperty id => { source_name = "ParameterProperty"; position = if ((id as usize) < _.queries.param_positions.len) _.queries.param_positions[id as usize] else 0; },
            .ThisStore e => { source_name = "ThisStore"; position = if ((e as usize) < _.queries.expr_starts.len) _.queries.expr_starts[e as usize] else 0; },
            .PrototypeStore e => { source_name = "PrototypeStore"; position = if ((e as usize) < _.queries.expr_starts.len) _.queries.expr_starts[e as usize] else 0; },
            .StaticStore e => { source_name = "StaticStore"; position = if ((e as usize) < _.queries.expr_starts.len) _.queries.expr_starts[e as usize] else 0; },
        }
        const line = _.line_of(file, position);
        let text = _.member_name_text(member.name);
        text.push(' '); text.push_slice(member_kind_name(member.kind));
        text.push(' '); text.push_slice(source_name);
        text.push(' '); text.push_u64_dec(line as u64); text.push(' ');
        const pt = _.position_text(member.types);
        text.push_slice(pt.slice());
        if (member.side == .Static) text.push_slice(" static");
        if (member.is_optional) text.push_slice(" optional");
        return text;
    }
}
