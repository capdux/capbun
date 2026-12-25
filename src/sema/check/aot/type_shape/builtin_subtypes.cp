// Source: bun-v1.5.0 src/sema/check/aot/type_shape/builtin_subtypes.rs | Eco: standalone
//! Builtin base-type discovery, accepted builtin subtype matching, and constructor acceptance for AOT shapes.

pub type TypeId = u32;
pub type Atom = u32;
pub type Sym = u64;
pub type ClassRef = u64;
pub type BuiltinClassIndex = u16;
pub type MapperId = u32;
pub const EMPTY_OBJECT_TYPE: TypeId = 1;
pub const IDENTITY_MAPPER: MapperId = 0;
pub const PROP_OPTIONAL: u16 = 1 << 0;

pub err GaveUp { Unresolved, ErrorType }
pub enum Denotation: u8 { Exact, View }
pub enum Relation: u8 { Assignable }
pub enum Trust: u8 { Unchecked, Declared, Exact }

pub struct BuiltinClassShape { class_idx: BuiltinClassIndex, denotation: Denotation }
pub struct PropInfo { name: Atom, flags: u16 }
pub struct MemberShape { props: []const PropInfo = [] }
pub struct PropMaskEntry { name: Atom, mask: u64 }
pub union(enum) MemberName { String: Atom, Symbol: Atom }
pub union(enum) TypeData { Ref: Sym, Intersection: []const TypeId, Other }

pub union(enum) BuiltinShape {
    Array, Class: BuiltinClassShape,
    fn eql(other: BuiltinShape): bool {
        return switch (_) {
            .Array => switch (other) { .Array => true, .Class => false },
            .Class a => switch (other) { .Array => false, .Class b => a.class_idx == b.class_idx && a.denotation == b.denotation },
        };
    }
}

pub union(enum) ShapeKind {
    Anything: u8, AnyObject, TypeVariable: TypeId?, Union: []const TypeId,
    Builtin: BuiltinClassShape, Array, Class: ClassRef, Object, Other,
}

pub struct TypeShape {
    kind: ShapeKind, trust: Trust = .Declared,
    static fn declared(kind: ShapeKind, trust: Trust): TypeShape { return TypeShape{ kind: kind, trust: trust }; }
    fn builtinDenotation(): Denotation? { return switch (_.kind) { .Builtin b => b.denotation, .Array => .Exact, else => null }; }
    fn builtinShape(): BuiltinShape? { return switch (_.kind) { .Builtin b => BuiltinShape{ Class: b }, .Array => BuiltinShape.Array, else => null }; }
}

fn weakestTrust(a: Trust, b: Trust): Trust { return if (@intFromEnum(a) <= @intFromEnum(b)) a else b; }

struct FoundBases {
    exact: TypeShape? = null, view: TypeShape? = null,

    fn add(*_, base: TypeShape?) {
        const b = base ?? return;
        if (d := b.builtinDenotation()) {
            if (d == .Exact) { if (_.exact == null) _.exact = b; return; }
        }
        if (_.view == null) _.view = b;
    }

    fn best(move _): TypeShape? { if (ex := _.exact) return ex; return _.view; }
}

pub struct SmallList<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,

    fn asSlice(): []const T {
        if (_.len == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return [];
    }

    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const next_cap: usize = if (_.cap == 0) 4 else _.cap * 2;
            const buf = unsafe { std.heap.page_allocator.alloc(T, next_cap) catch unreachable };
            if (_.len > 0) {
                if (old := _.ptr) {
                    unsafe { @memcpy(buf[0.._.len], old[0.._.len]); std.heap.page_allocator.free(old[0.._.cap]); }
                }
            }
            _.ptr = buf.ptr; _.cap = next_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = item; }
            _.len += 1;
        }
    }

    fn clear(*_) { _.len = 0; }

    ~init() {
        if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub struct BuiltinTypes {
    subtypes: []const Sym = [], static_classes: []const Sym = [], exact_mask: u64 = 0,

    fn programSubtypes(): []const Sym { return _.subtypes; }
    fn typesOf(class_idx: BuiltinClassIndex): []const Sym { * = class_idx; return _.subtypes; }
    fn classesWithStaticMember(name: Atom): []const Sym { * = name; return _.static_classes; }
    fn hasExactType(class_idx: BuiltinClassIndex): bool {
        return class_idx < 64 && (_.exact_mask & (@as(u64, 1) << @intCast(class_idx))) != 0;
    }
}

pub struct Checker {
    fn data(ty: TypeId): TypeData { * = ty; return .Other; }
    fn baseTypes(target: Sym): []const TypeId { * = target; return []; }
    fn allTypeParamsOfSymbol(target: Sym): []const TypeId { * = target; return []; }
    fn typeArguments(ty: TypeId): []const TypeId { * = ty; return []; }
    fn mapperFrom(params: []const TypeId, args: []const TypeId): MapperId { * = params; * = args; return IDENTITY_MAPPER; }
    fn instantiate(ty: TypeId, mapper: MapperId): TypeId { * = mapper; return ty; }
    fn members(ty: TypeId): MemberShape? { * = ty; return null; }
    fn declaredType(sym: Sym): TypeId { return u32(sym); }
    fn typeOfSymbol(sym: Sym): TypeId { return u32(sym); }
    fn permissiveInstantiation(ty: TypeId): TypeId { return ty; }
    fn getPropertyOfType(ty: TypeId, name: Atom): TypeId? { * = ty; * = name; return null; }
}

pub struct Queries {
    c: Checker = Checker{},
    builtin_types: BuiltinTypes = BuiltinTypes{},
    known_subtypes_ptr: usize = 0,
    subtypes_prop_cache: SmallList<PropMaskEntry> = SmallList<PropMaskEntry>{},
    accepted_builtins_buf: SmallList<BuiltinShape> = SmallList<BuiltinShape>{},
    accepted_classes_buf: SmallList<ClassRef> = SmallList<ClassRef>{},

    fn typeShape(*_, ty: TypeId): TypeShape!GaveUp { * = ty; return TypeShape.declared(.Other, .Declared); }
    fn builtinBase(*_, ty: TypeId): TypeShape?!GaveUp { return _.computeBuiltinBase(ty); }
    fn resolveObjectType(*_, ty: TypeId): TypeId { return ty; }
    fn resolved(*_, ty: TypeId): TypeId!GaveUp { return ty; }
    fn symbolTrust(target: Sym): Trust { * = target; return .Declared; }
    fn memberName(name: Atom): MemberName { return MemberName{ String: name }; }
    fn compiledClass(sym: Sym): ClassRef? { return sym; }
    fn isRelated(*_, source: TypeId, target: TypeId, rel: Relation): bool!GaveUp { * = source; * = target; * = rel; return false; }

    fn hasRequiredProperties(*_, ty: TypeId, shape: MemberShape): bool {
        for (prop of shape.props) {
            if ((prop.flags & PROP_OPTIONAL) != 0) continue;
            if (_.c.getPropertyOfType(ty, prop.name) == null) return false;
        }
        return true;
    }

    fn computeBuiltinBase(*_, ty: TypeId): TypeShape?!GaveUp {
        switch (_.c.data(ty)) {
            .Ref target => return _.builtinBaseOfReference(ty, target),
            .Intersection parts => {
                let found = FoundBases{};
                for (part of parts) found.add(_.builtinTypeOrBase(part)?);
                return found.best();
            },
            .Other => return null,
        }
    }

    fn builtinTypeOrBase(*_, ty: TypeId): TypeShape?!GaveUp {
        const shape = _.typeShape(ty)?;
        if (shape.builtinShape() != null) return shape;
        return _.builtinBase(ty);
    }

    fn builtinBaseOfReference(*_, ty: TypeId, target: Sym): TypeShape?!GaveUp {
        const bases = _.c.baseTypes(target);
        if (bases.len == 0) return null;
        const parameters = _.c.allTypeParamsOfSymbol(target);
        const type_args = _.c.typeArguments(ty);
        let mapper: MapperId = IDENTITY_MAPPER;
        if (parameters.len > 0 && type_args.len >= parameters.len) {
            mapper = _.c.mapperFrom(parameters, type_args[0..parameters.len]);
        }
        const trust = _.symbolTrust(target);
        let found = FoundBases{};
        for (base_ty of bases) {
            const inst = _.c.instantiate(base_ty, mapper);
            const resolved_base = _.builtinTypeOrBase(inst)?;
            if (b := resolved_base) found.add(TypeShape.declared(b.kind, weakestTrust(trust, b.trust)));
        }
        return found.best();
    }

    fn computeAcceptedBuiltins(*_, ty: TypeId): ([]const BuiltinShape)!GaveUp {
        const obj_ty = _.resolveObjectType(ty);
        const shape = _.typeShape(obj_ty)?;
        switch (shape.kind) { .Object => {}, else => return [] }
        _.accepted_builtins_buf.clear();
        const own_base = _.builtinBase(obj_ty)?;
        if (ob := own_base) { if (bs := ob.builtinShape()) _.accepted_builtins_buf.push(bs); }
        const subtypes = _.builtin_types.programSubtypes();
        if (subtypes.len == 0) return _.accepted_builtins_buf.asSlice();
        const members = _.c.members(obj_ty) ?? return _.accepted_builtins_buf.asSlice();
        const has_bits = subtypes.len <= 64;
        let possible: u64 = std.math.maxInt(u64);
        for (prop of members.props) {
            if (!has_bits || (prop.flags & PROP_OPTIONAL) != 0) continue;
            possible &= _.subtypesWithProperty(subtypes, prop.name);
            if (possible == 0) return _.accepted_builtins_buf.asSlice();
        }
        const target = _.c.permissiveInstantiation(obj_ty);
        let index: usize = 0;
        while (index < subtypes.len) : (index += 1) {
            if (has_bits && ((possible >> @intCast(index)) & 1) == 0) continue;
            const declared = _.c.declaredType(subtypes[index]);
            if (!has_bits && !_.hasRequiredProperties(declared, members)) continue;
            const base = _.builtinTypeOrBase(declared)?;
            const b_shape = base ?? continue;
            const builtin = b_shape.builtinShape() ?? continue;
            let already = false;
            for (ex of _.accepted_builtins_buf.asSlice()) { if (ex.eql(builtin)) { already = true; break; } }
            if (already || !_.hasExactType(builtin)) continue;
            const source = _.c.permissiveInstantiation(declared);
            if (_.isRelated(source, target, .Assignable)?) _.accepted_builtins_buf.push(builtin);
        }
        return _.accepted_builtins_buf.asSlice();
    }

    fn subtypesWithProperty(*_, subtypes: []const Sym, name: Atom): u64 {
        const list_ptr = if (subtypes.len == 0) 0 else unsafe { @intFromPtr(subtypes.ptr) };
        if (_.known_subtypes_ptr != list_ptr) { _.known_subtypes_ptr = list_ptr; _.subtypes_prop_cache.clear(); }
        for (entry of _.subtypes_prop_cache.asSlice()) { if (entry.name == name) return entry.mask; }
        let found: u64 = 0;
        let index: usize = 0;
        while (index < subtypes.len) : (index += 1) {
            const declared = _.c.declaredType(subtypes[index]);
            if (_.c.getPropertyOfType(declared, name) != null) found |= @as(u64, 1) << @intCast(index);
        }
        if ((name & 0x8000_0000) == 0) _.subtypes_prop_cache.push(PropMaskEntry{ name: name, mask: found });
        return found;
    }

    fn isTypeOfBuiltin(*_, ty: TypeId, class_idx: BuiltinClassIndex): bool!GaveUp {
        const shape = _.typeShape(ty)?;
        switch (shape.kind) {
            .TypeVariable constraint => { if (c := constraint) return _.isTypeOfBuiltin(c, class_idx); return false; },
            .Union members => { for (m of members) { if (_.isTypeOfBuiltin(m, class_idx)?) return true; } return false; },
            .Builtin found => return found.class_idx == class_idx,
            .Class, .Object => {
                const members = _.c.members(ty) ?? return false;
                if (_.requiresOnlyWhatEveryObjectHas(ty)) return false;
                for (symbol of _.builtin_types.typesOf(class_idx)) {
                    const instance = _.c.declaredType(symbol);
                    const instance_members = _.c.members(instance) ?? continue;
                    const fits = _.hasRequiredProperties(instance, members);
                    const ext = _.hasRequiredProperties(ty, instance_members);
                    if (!fits && !ext) continue;
                    const declared = _.c.permissiveInstantiation(ty);
                    const inst_p = _.c.permissiveInstantiation(instance);
                    if ((fits && _.isRelated(inst_p, declared, .Assignable)?)
                        || (ext && _.isRelated(declared, inst_p, .Assignable)?)) return true;
                }
                return false;
            },
            else => return false,
        }
    }

    fn requiresOnlyWhatEveryObjectHas(*_, ty: TypeId): bool {
        const members = _.c.members(ty) ?? return true;
        for (prop of members.props) {
            if ((prop.flags & PROP_OPTIONAL) != 0) continue;
            if (_.c.getPropertyOfType(EMPTY_OBJECT_TYPE, prop.name) == null) return false;
        }
        return true;
    }

    fn isTypeOfEveryObject(*_, ty: TypeId): bool!GaveUp {
        const shape = _.typeShape(ty)?;
        switch (shape.kind) {
            .Anything, .AnyObject => return true,
            .TypeVariable constraint => { if (c := constraint) return _.isTypeOfEveryObject(c); return true; },
            .Union members => { for (m of members) { if (_.isTypeOfEveryObject(m)?) return true; } return false; },
            .Class, .Object => return _.requiresOnlyWhatEveryObjectHas(ty),
            else => return false,
        }
    }

    fn computeAcceptedClassConstructors(*_, ty: TypeId): ([]const ClassRef)!GaveUp {
        const obj_ty = _.resolveObjectType(ty);
        const shape = _.typeShape(obj_ty)?;
        switch (shape.kind) { .Object => {}, else => return [] }
        const members = _.c.members(obj_ty) ?? return [];
        let req_name: Atom? = null;
        for (prop of members.props) {
            if ((prop.flags & PROP_OPTIONAL) == 0) { req_name = prop.name; break; }
        }
        const first_req = req_name ?? return [];
        const name: Atom = switch (_.memberName(first_req)) { .String s => s, .Symbol => return [] };
        _.accepted_classes_buf.clear();
        for (symbol of _.builtin_types.classesWithStaticMember(name)) {
            const cls = _.compiledClass(symbol) ?? continue;
            const ctor_raw = _.c.typeOfSymbol(symbol);
            const ctor = _.resolved(ctor_raw)?;
            if (_.hasRequiredProperties(ctor, members) && _.isRelated(ctor, obj_ty, .Assignable)?) {
                _.accepted_classes_buf.push(cls);
            }
        }
        return _.accepted_classes_buf.asSlice();
    }

    fn hasExactType(builtin: BuiltinShape): bool {
        return switch (builtin) { .Array => true, .Class cls => _.builtin_types.hasExactType(cls.class_idx) };
    }
}
