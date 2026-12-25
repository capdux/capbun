// Source: bun-v1.5.0 src/sema/check/class_members_by_name.rs | Eco: standalone
//! Resolves properties of plain classes by name without materializing full inherited member lists.

pub type Sym = u32; pub type Atom = u32; pub type TypeId = u32; pub type MapperId = u32;

pub const MAPPER_IDENTITY: MapperId = 0; pub const TYPE_UNDEFINED: TypeId = 1;
pub const TF_OBJECT: u32 = 1 << 0; pub const SYM_FLAG_CLASS: u32 = 1 << 0;
pub const PROP_FLAG_OPTIONAL: u32 = 1 << 0; pub const PROP_FLAG_WIDEN: u32 = 1 << 1; pub const PROP_FLAG_REGULAR: u32 = 1 << 2;
pub const OBJ_FLAG_COULD_CONTAIN_TYPE_VARS: u32 = 1 << 0; pub const OBJ_FLAG_HAS_OTHER_INSTANTIATION: u32 = 1 << 1;

pub enum MemberBinding: u8 { Early, Late }
pub enum MembersInPlace: u8 { All, Exports }
pub union(enum) PropSource { symbol: Sym, other: void }
pub struct Prop { name: Atom = 0, flags: u32 = 0, source: PropSource = PropSource{ other: {} } }

pub struct Resolved {
    props: []const Prop = [],
    has_distinct: bool = true,
    fn prop(name: Atom): (*const Prop!)? {
        let i: usize = 0;
        while (i < _.props.len) : (i += 1) { if (_.props[i].name == name) return unsafe { &_.props[i] }; }
        return null;
    }
    fn position(name: Atom): usize? {
        let i: usize = 0;
        while (i < _.props.len) : (i += 1) { if (_.props[i].name == name) return i; }
        return null;
    }
    fn hasDistinctNames(): bool { return _.has_distinct; }
}

pub struct Members { resolved: *const Resolved!, mapper: MapperId }
pub struct PropRef { prop: *const Prop!, mapper: MapperId }
pub struct BaseStep { sym: Sym, mapper: MapperId }
pub struct PlainClass { declared: *const Resolved!, base: BaseStep? = null, maps_only_this: bool = false }
pub struct StaticSide { exports: *const Resolved!, base: TypeId }
pub struct UnitProp { name: Atom, ty: TypeId }
pub struct DeclaredPlain { declared: *const Resolved!, base: Sym? }
pub struct PlaceInList { classes_below: u32, position: usize }
pub struct TypePair { param: TypeId, arg: TypeId }
pub union(enum) TypeDataKind { ref_ty: Sym, class_static_identity: Sym, other: void }
pub union(enum) LookupResult<T> { unhandled: void, missing: void, found: T }

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { return if (_.len == 0) [] else unsafe { _.ptr.?[0.._.len] }; }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(T, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }
    fn pop(*_): T? { if (_.len == 0) return null; _.len -= 1; return unsafe { _.ptr.?[_.len] }; }
    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

struct PlainEntry { key: Sym, val: PlainClass? }
struct InheritedEntry { cls: Sym, name: Atom, val: (*const Prop!)? }
struct DepthEntry { cls: Sym, depth: u32 }
struct LeastDepthEntry { name: Atom, depth: u32 }
struct SymPair { child_cls: Sym, ancestor_cls: Sym }
struct FirstUnitEntry { cls: Sym, val: UnitProp? }
struct StaticSideEntry { cls: Sym, val: StaticSide? }
struct AboveStep { members: *const Resolved!, to_class: MapperId }

pub struct ClassMembersByName {
    is_on: bool = false,
    classes: VecBuf<PlainEntry> = VecBuf<PlainEntry>{},
    inherited: VecBuf<InheritedEntry> = VecBuf<InheritedEntry>{},
    depths: VecBuf<DepthEntry> = VecBuf<DepthEntry>{},
    least_depth_of_name: VecBuf<LeastDepthEntry> = VecBuf<LeastDepthEntry>{},
    with_stored_ancestry: VecBuf<Sym> = VecBuf<Sym>{},
    rows_known: VecBuf<SymPair> = VecBuf<SymPair>{},
    with_only_this_all_the_way_up: VecBuf<Sym> = VecBuf<Sym>{},
    without_properties_all_the_way_up: VecBuf<Sym> = VecBuf<Sym>{},
    first_unit_properties: VecBuf<FirstUnitEntry> = VecBuf<FirstUnitEntry>{},
    static_sides: VecBuf<StaticSideEntry> = VecBuf<StaticSideEntry>{},

    fn getPlain(cls: Sym): (*const PlainEntry!)? {
        let i: usize = 0;
        while (i < _.classes.len) : (i += 1) { if (unsafe { _.classes.ptr.?[i].key } == cls) return unsafe { &_.classes.ptr.?[i] }; }
        return null;
    }
    fn setPlain(*_, cls: Sym, val: PlainClass?) {
        let i: usize = 0;
        while (i < _.classes.len) : (i += 1) {
            if (unsafe { _.classes.ptr.?[i].key } == cls) { unsafe { _.classes.ptr.?[i].val = val; } return; }
        }
        _.classes.push(PlainEntry{ key: cls, val: val });
    }
    fn getInherited(cls: Sym, name: Atom): (*const InheritedEntry!)? {
        let i: usize = 0;
        while (i < _.inherited.len) : (i += 1) {
            const e = unsafe { _.inherited.ptr.?[i] };
            if (e.cls == cls && e.name == name) return unsafe { &_.inherited.ptr.?[i] };
        }
        return null;
    }
    fn setInherited(*_, cls: Sym, name: Atom, val: (*const Prop!)?) {
        let i: usize = 0;
        while (i < _.inherited.len) : (i += 1) {
            const e = unsafe { _.inherited.ptr.?[i] };
            if (e.cls == cls && e.name == name) { unsafe { _.inherited.ptr.?[i].val = val; } return; }
        }
        _.inherited.push(InheritedEntry{ cls: cls, name: name, val: val });
    }
    fn getDepth(cls: Sym): u32? {
        for (e of _.depths.slice()) { if (e.cls == cls) return e.depth; }
        return null;
    }
    fn setDepth(*_, cls: Sym, depth: u32) {
        let i: usize = 0;
        while (i < _.depths.len) : (i += 1) {
            if (unsafe { _.depths.ptr.?[i].cls } == cls) { unsafe { _.depths.ptr.?[i].depth = depth; } return; }
        }
        _.depths.push(DepthEntry{ cls: cls, depth: depth });
    }
    fn getLeastDepth(name: Atom): u32? {
        for (e of _.least_depth_of_name.slice()) { if (e.name == name) return e.depth; }
        return null;
    }
    fn updateLeastDepth(*_, name: Atom, depth: u32) {
        let i: usize = 0;
        while (i < _.least_depth_of_name.len) : (i += 1) {
            if (unsafe { _.least_depth_of_name.ptr.?[i].name } == name) {
                if (depth < (unsafe { _.least_depth_of_name.ptr.?[i].depth })) unsafe { _.least_depth_of_name.ptr.?[i].depth = depth; }
                return;
            }
        }
        _.least_depth_of_name.push(LeastDepthEntry{ name: name, depth: depth });
    }
    fn hasSym(list: []const Sym, cls: Sym): bool {
        for (s of list) { if (s == cls) return true; }
        return false;
    }
    fn addOnlyThis(*_, cls: Sym) { if (!_.hasSym(_.with_only_this_all_the_way_up.slice(), cls)) _.with_only_this_all_the_way_up.push(cls); }
    fn addWithoutProps(*_, cls: Sym) { if (!_.hasSym(_.without_properties_all_the_way_up.slice(), cls)) _.without_properties_all_the_way_up.push(cls); }
    fn getFirstUnit(cls: Sym): (*const FirstUnitEntry!)? {
        let i: usize = 0;
        while (i < _.first_unit_properties.len) : (i += 1) {
            if (unsafe { _.first_unit_properties.ptr.?[i].cls } == cls) return unsafe { &_.first_unit_properties.ptr.?[i] };
        }
        return null;
    }
    fn setFirstUnit(*_, cls: Sym, val: UnitProp?) {
        let i: usize = 0;
        while (i < _.first_unit_properties.len) : (i += 1) {
            if (unsafe { _.first_unit_properties.ptr.?[i].cls } == cls) { unsafe { _.first_unit_properties.ptr.?[i].val = val; } return; }
        }
        _.first_unit_properties.push(FirstUnitEntry{ cls: cls, val: val });
    }
    fn getStaticSide(cls: Sym): (*const StaticSideEntry!)? {
        let i: usize = 0;
        while (i < _.static_sides.len) : (i += 1) {
            if (unsafe { _.static_sides.ptr.?[i].cls } == cls) return unsafe { &_.static_sides.ptr.?[i] };
        }
        return null;
    }
    fn setStaticSide(*_, cls: Sym, val: StaticSide?) {
        let i: usize = 0;
        while (i < _.static_sides.len) : (i += 1) {
            if (unsafe { _.static_sides.ptr.?[i].cls } == cls) { unsafe { _.static_sides.ptr.?[i].val = val; } return; }
        }
        _.static_sides.push(StaticSideEntry{ cls: cls, val: val });
    }
    ~init() {}
}

pub struct BuilderHooks {
    ctx: *!? = null,
    reserve_fn: *const fn (*!?, usize) void,
    has_fn: *const fn (*!?, Atom) bool,
    add_new_fn: *const fn (*!?, Prop) void,
}

pub struct CheckerHooks {
    ctx: *!? = null,
    type_data_fn: *const fn (*!?, TypeId) TypeDataKind,
    has_resolved_members_fn: *const fn (*!?, TypeId) bool,
    resolves_no_members_fn: *const fn (*!?) bool,
    property_in_type_fn: *const fn (*!?, TypeId, Members, Atom) PropRef?,
    type_flags_fn: *const fn (*!?, TypeId) u32,
    prop_ref_fn: *const fn (*!?, TypeId, Atom) PropRef?,
    is_static_private_name_fn: *const fn (*!?, *const Prop!) bool,
    begin_scope_fn: *const fn (*!?) u32,
    end_scope_ok_fn: *const fn (*!?, u32) bool,
    non_cacheable_mark_fn: *const fn (*!?) u64,
    build_class_exports_fn: *const fn (*!?, Sym, MemberBinding, MembersInPlace) (*const Resolved!)?,
    base_ctor_type_fn: *const fn (*!?, Sym) TypeId,
    has_property_of_type_fn: *const fn (*!?, TypeId, Atom) bool,
    has_links_of_instantiated_fn: *const fn (*!?) bool,
    type_of_symbol_fn: *const fn (*!?, Sym) TypeId,
    object_flags_fn: *const fn (*!?, TypeId) u32,
    is_unit_fn: *const fn (*!?, TypeId) bool,
    with_freshness_fn: *const fn (*!?, TypeId, bool) TypeId,
    sym_flags_fn: *const fn (*!?, Sym) u32,
    declared_type_fn: *const fn (*!?, Sym) TypeId,
    inherits_from_type_args_fn: *const fn (*!?, Sym) bool,
    is_circular_base_fn: *const fn (*!?, Sym) bool,
    resolve_declared_plain_fn: *const fn (*!?, Sym) (*const Resolved!)?,
    single_base_type_fn: *const fn (*!?, Sym) TypeId?,
    has_multiple_bases_fn: *const fn (*!?, Sym) bool,
    intern_this_param_fn: *const fn (*!?, Sym) TypeId,
    type_with_this_arg_fn: *const fn (*!?, TypeId, TypeId) TypeId,
    reduced_apparent_object_fn: *const fn (*!?, TypeId) TypeId,
    type_arguments_fn: *const fn (*!?, TypeId) []const TypeId,
    resolved_type_args_match_fn: *const fn (*!?, TypeId) bool,
    mapper_of_pairs_fn: *const fn (*!?, []const TypePair) MapperId,
    list_of_plain_class_fn: *const fn (*!?, TypeId) (*const Resolved!)?,
    map_mapper_fn: *const fn (*!?, MapperId, MapperId) MapperId,
    copy_for_heir_fn: *const fn (*!?, *const Prop!, MapperId) Prop,
    alloc_prop_fn: *const fn (*!?, Prop) *const Prop!,
}

pub struct CheckerByName {
    hooks: CheckerHooks,
    state: ClassMembersByName = ClassMembersByName{},

    fn propertyOfUnlistedClass(*_, apparent: TypeId, name: Atom, skip_augment: bool): LookupResult<PropRef> {
        const target: Sym = switch (_.hooks.type_data_fn(_.hooks.ctx, apparent)) {
            .ref_ty t => t,
            .class_static_identity cls => return _.propertyOfUnlistedStaticSide(apparent, cls, name, skip_augment),
            .other => return LookupResult<PropRef>{ unhandled: {} },
        };
        if (_.hooks.has_resolved_members_fn(_.hooks.ctx, apparent) || !_.hooks.resolves_no_members_fn(_.hooks.ctx)) {
            return LookupResult<PropRef>{ unhandled: {} };
        }
        if (_.plainClass(target) == null) return LookupResult<PropRef>{ unhandled: {} };
        const mapper_opt = _.mapperOfReference(apparent, target);
        if (mapper_opt == null) return LookupResult<PropRef>{ unhandled: {} };
        const mapper = mapper_opt.?;
        switch (_.memberOfPlainClass(target, name)) {
            .unhandled => return LookupResult<PropRef>{ unhandled: {} },
            .found p => return LookupResult<PropRef>{ found: PropRef{ prop: p, mapper: mapper } },
            .missing => {},
        }
        if (skip_augment) return LookupResult<PropRef>{ missing: {} };
        const plain_opt = _.plainClass(target);
        if (plain_opt == null) return LookupResult<PropRef>{ unhandled: {} };
        const mems = Members{ resolved: plain_opt.?.declared, mapper: mapper };
        if (pr := _.hooks.property_in_type_fn(_.hooks.ctx, apparent, mems, name)) {
            return LookupResult<PropRef>{ found: pr };
        }
        return LookupResult<PropRef>{ missing: {} };
    }

    fn propertyOfUnlistedStaticSide(*_, apparent: TypeId, cls: Sym, name: Atom, skip_augment: bool): LookupResult<PropRef> {
        if (_.hooks.has_resolved_members_fn(_.hooks.ctx, apparent) || !_.hooks.resolves_no_members_fn(_.hooks.ctx)) {
            return LookupResult<PropRef>{ unhandled: {} };
        }
        const side_opt = _.exportsOfClass(cls);
        if (side_opt == null) return LookupResult<PropRef>{ unhandled: {} };
        const side = side_opt.?;
        if (p := unsafe { side.exports.prop(name) }) {
            return LookupResult<PropRef>{ found: PropRef{ prop: p, mapper: MAPPER_IDENTITY } };
        }
        let inherited: PropRef? = null;
        if ((_.hooks.type_flags_fn(_.hooks.ctx, side.base) & TF_OBJECT) != 0) {
            inherited = _.hooks.prop_ref_fn(_.hooks.ctx, side.base, name);
        } else if (side.base != TYPE_UNDEFINED) {
            return LookupResult<PropRef>{ unhandled: {} };
        }
        if (found := inherited) {
            if (!_.hooks.is_static_private_name_fn(_.hooks.ctx, found.prop)) {
                if (found.mapper == MAPPER_IDENTITY) {
                    return LookupResult<PropRef>{ found: PropRef{ prop: found.prop, mapper: MAPPER_IDENTITY } };
                }
                return LookupResult<PropRef>{ unhandled: {} };
            }
        }
        if (skip_augment) return LookupResult<PropRef>{ missing: {} };
        return LookupResult<PropRef>{ unhandled: {} };
    }

    fn exportsOfClass(*_, cls: Sym): StaticSide? {
        if (cached := _.state.getStaticSide(cls)) return unsafe { cached.val };
        const scope = _.hooks.begin_scope_fn(_.hooks.ctx);
        const counters = _.hooks.non_cacheable_mark_fn(_.hooks.ctx);
        const exports_opt = _.hooks.build_class_exports_fn(_.hooks.ctx, cls, .Late, .Exports);
        const base = _.hooks.base_ctor_type_fn(_.hooks.ctx, cls);
        if (!_.hooks.end_scope_ok_fn(_.hooks.ctx, scope) || _.hooks.non_cacheable_mark_fn(_.hooks.ctx) != counters) return null;
        let known: StaticSide? = null;
        if (ex := exports_opt) { if (unsafe { ex.hasDistinctNames() }) known = StaticSide{ exports: ex, base: base }; }
        _.state.setStaticSide(cls, known);
        return known;
    }

    fn declaredByUnlistedClass(*_, ty: TypeId): Members? {
        const target = _.unlistedClassOf(ty); if (target == null) return null;
        const plain = _.plainClass(target.?); if (plain == null) return null;
        const mapper = _.mapperOfReference(ty, target.?); if (mapper == null) return null;
        return Members{ resolved: plain.?.declared, mapper: mapper.? };
    }

    fn hasRequiredPropertiesOfUnlistedClass(*_, source: TypeId, ty: TypeId): bool? {
        const target_opt = _.unlistedClassOf(ty); if (target_opt == null) return null;
        const target = target_opt.?;
        let at = target;
        while (true) {
            const plain_opt = _.plainClass(at); if (plain_opt == null) return null;
            const plain = plain_opt.?;
            const props = unsafe { plain.declared.props };
            let i: usize = 0;
            while (i < props.len) : (i += 1) {
                const p = props[i];
                if ((p.flags & PROP_FLAG_OPTIONAL) != 0 || _.hooks.has_property_of_type_fn(_.hooks.ctx, source, p.name)) continue;
                let listed_flags = p.flags;
                if (at != target) {
                    switch (_.memberOfPlainClass(target, p.name)) {
                        .found lp => listed_flags = unsafe { lp.flags },
                        else => return null,
                    }
                }
                if ((listed_flags & PROP_FLAG_OPTIONAL) == 0) return false;
            }
            if (b := plain.base) { at = b.sym; } else return true;
        }
    }

    fn unlistedClassOf(*_, ty: TypeId): Sym? {
        const target = switch (_.hooks.type_data_fn(_.hooks.ctx, ty)) { .ref_ty t => t, else => return null };
        if (!_.state.is_on || _.hooks.has_resolved_members_fn(_.hooks.ctx, ty)
            || !_.hooks.resolves_no_members_fn(_.hooks.ctx) || !_.hasOnlyThisAllTheWayUp(target))
        {
            return null;
        }
        return target;
    }

    fn isEmptyUnlistedClass(*_, ty: TypeId): bool? {
        const at_opt = _.unlistedClassOf(ty); if (at_opt == null) return null;
        let at = at_opt.?;
        let heirs = VecBuf<Sym>{};
        while (!_.state.hasSym(_.state.without_properties_all_the_way_up.slice(), at)) {
            const plain_opt = _.plainClass(at); if (plain_opt == null) return null;
            const plain = plain_opt.?;
            if ((unsafe { plain.declared.props.len }) > 0) return false;
            heirs.push(at);
            if (b := plain.base) { at = b.sym; } else break;
        }
        for (h of heirs.slice()) _.state.addWithoutProps(h);
        return true;
    }

    fn firstUnitPropertyOfUnlistedClass(*_, ty: TypeId): LookupResult<UnitProp> {
        const at_opt = _.unlistedClassOf(ty);
        if (at_opt == null || _.hooks.has_links_of_instantiated_fn(_.hooks.ctx)) return LookupResult<UnitProp>{ unhandled: {} };
        let at = at_opt.?;
        const before = _.hooks.non_cacheable_mark_fn(_.hooks.ctx);
        const is_changed = OBJ_FLAG_COULD_CONTAIN_TYPE_VARS | OBJ_FLAG_HAS_OTHER_INSTANTIATION;
        const is_adjusted = PROP_FLAG_OPTIONAL | PROP_FLAG_WIDEN | PROP_FLAG_REGULAR;
        let heirs = VecBuf<Sym>{};
        let found: UnitProp? = null;
        while (true) {
            if (cached := _.state.getFirstUnit(at)) { found = unsafe { cached.val }; break; }
            const plain_opt = _.plainClass(at); if (plain_opt == null) return LookupResult<UnitProp>{ unhandled: {} };
            const plain = plain_opt.?;
            const props = unsafe { plain.declared.props };
            if (b := plain.base) {
                for (p of props) {
                    switch (_.memberOfPlainClass(b.sym, p.name)) {
                        .unhandled, .found => return LookupResult<UnitProp>{ unhandled: {} },
                        .missing => {},
                    }
                }
            }
            heirs.push(at);
            let hit = false;
            for (p of props) {
                const sym = switch (p.source) { .symbol s => s, .other => return LookupResult<UnitProp>{ unhandled: {} } };
                const declared = _.hooks.type_of_symbol_fn(_.hooks.ctx, sym);
                if (before != _.hooks.non_cacheable_mark_fn(_.hooks.ctx)) return LookupResult<UnitProp>{ unhandled: {} };
                if ((_.hooks.type_flags_fn(_.hooks.ctx, declared) & TF_OBJECT) != 0) continue;
                if ((p.flags & is_adjusted) != 0 || (_.hooks.object_flags_fn(_.hooks.ctx, declared) & is_changed) != 0) {
                    return LookupResult<UnitProp>{ unhandled: {} };
                }
                if (_.hooks.is_unit_fn(_.hooks.ctx, declared)) {
                    found = UnitProp{ name: p.name, ty: _.hooks.with_freshness_fn(_.hooks.ctx, declared, false) };
                    hit = true;
                    break;
                }
            }
            if (hit) break;
            if (b := plain.base) { at = b.sym; } else break;
        }
        for (h of heirs.slice()) _.state.setFirstUnit(h, found);
        if (u := found) return LookupResult<UnitProp>{ found: u };
        return LookupResult<UnitProp>{ missing: {} };
    }

    fn plainClass(*_, cls: Sym): PlainClass? {
        if (cached := _.state.getPlain(cls)) return unsafe { cached.val };
        const scope = _.hooks.begin_scope_fn(_.hooks.ctx);
        const counters = _.hooks.non_cacheable_mark_fn(_.hooks.ctx);
        const plain = _.computePlainClass(cls);
        if (!_.hooks.end_scope_ok_fn(_.hooks.ctx, scope) || _.hooks.non_cacheable_mark_fn(_.hooks.ctx) != counters) return null;
        _.state.setPlain(cls, plain);
        return plain;
    }

    fn computePlainClass(*_, cls: Sym): PlainClass? {
        if ((_.hooks.sym_flags_fn(_.hooks.ctx, cls) & SYM_FLAG_CLASS) == 0) return null;
        const declared_ty = _.hooks.declared_type_fn(_.hooks.ctx, cls);
        const is_ref = switch (_.hooks.type_data_fn(_.hooks.ctx, declared_ty)) { .ref_ty => true, else => false };
        if (!is_ref || _.hooks.inherits_from_type_args_fn(_.hooks.ctx, cls) || _.hooks.is_circular_base_fn(_.hooks.ctx, cls)) return null;
        const decl_opt = _.hooks.resolve_declared_plain_fn(_.hooks.ctx, cls); if (decl_opt == null) return null;
        const declared = decl_opt.?;
        if (!(unsafe { declared.hasDistinctNames() }) || _.hooks.has_multiple_bases_fn(_.hooks.ctx, cls)) return null;
        let base_step: BaseStep? = null;
        if (base_raw := _.hooks.single_base_type_fn(_.hooks.ctx, cls)) {
            const this_ty = _.hooks.intern_this_param_fn(_.hooks.ctx, cls);
            const b1 = _.hooks.type_with_this_arg_fn(_.hooks.ctx, base_raw, this_ty);
            const b2 = _.hooks.reduced_apparent_object_fn(_.hooks.ctx, b1);
            const b3 = _.hooks.type_with_this_arg_fn(_.hooks.ctx, b2, this_ty);
            const target = switch (_.hooks.type_data_fn(_.hooks.ctx, b3)) { .ref_ty t => t, else => return null };
            if ((_.hooks.sym_flags_fn(_.hooks.ctx, target) & SYM_FLAG_CLASS) == 0 || target == cls) return null;
            const mapper = _.mapperOfReference(b3, target); if (mapper == null) return null;
            base_step = BaseStep{ sym: target, mapper: mapper.? };
        }
        return PlainClass{ declared: declared, base: base_step, maps_only_this: _.hooks.type_arguments_fn(_.hooks.ctx, declared_ty).len == 0 };
    }

    fn inheritFromPlainClasses(*_, b: BuilderHooks, cls: Sym): bool {
        if (!_.hasOnlyThisAllTheWayUp(cls)) return false;
        let above = VecBuf<AboveStep>{};
        let count: usize = 0;
        let at = cls;
        while (true) {
            const plain_opt = _.plainClass(at); if (plain_opt == null || !plain_opt.?.maps_only_this) return false;
            const plain = plain_opt.?;
            if (at != cls) {
                const listed = _.listOfPlainClass(at);
                const members = if (listed != null) listed.? else plain.declared;
                count += unsafe { members.props.len };
                unsafe { above.ptr.?[above.len - 1].members = members; }
                if (listed != null) break;
            }
            if (plain.base == null) break;
            const bstep = plain.base.?;
            const to_cls = if (above.len > 0)
                _.hooks.map_mapper_fn(_.hooks.ctx, bstep.mapper, unsafe { above.ptr.?[above.len - 1].to_class })
            else
                bstep.mapper;
            above.push(AboveStep{ members: plain.declared, to_class: to_cls });
            at = bstep.sym;
        }
        b.reserve_fn(b.ctx, count);
        for (step of above.slice()) {
            const props = unsafe { step.members.props };
            let i: usize = 0;
            while (i < props.len) : (i += 1) {
                if (!b.has_fn(b.ctx, props[i].name)) {
                    b.add_new_fn(b.ctx, _.hooks.copy_for_heir_fn(_.hooks.ctx, unsafe { &props[i] }, step.to_class));
                }
            }
        }
        return true;
    }

    fn hasOnlyThisAllTheWayUp(*_, cls: Sym): bool {
        let heirs = VecBuf<Sym>{};
        let at = cls;
        while (!_.state.hasSym(_.state.with_only_this_all_the_way_up.slice(), at)) {
            const plain_opt = _.plainClass(at); if (plain_opt == null || !plain_opt.?.maps_only_this) return false;
            heirs.push(at);
            if (b := plain_opt.?.base) { at = b.sym; } else break;
        }
        for (h of heirs.slice()) _.state.addOnlyThis(h);
        return true;
    }

    fn listOfPlainClass(*_, cls: Sym): (*const Resolved!)? {
        return _.hooks.list_of_plain_class_fn(_.hooks.ctx, _.hooks.declared_type_fn(_.hooks.ctx, cls));
    }

    fn declaredByPlainClass(*_, cls: Sym): DeclaredPlain? {
        const plain_opt = _.plainClass(cls); if (plain_opt == null || !plain_opt.?.maps_only_this) return null;
        const plain = plain_opt.?;
        const base_sym: Sym? = if (plain.base != null) plain.base.?.sym else null;
        return DeclaredPlain{ declared: plain.declared, base: base_sym };
    }

    fn placeInListOfPlainClass(*_, cls: Sym, name: Atom): PlaceInList? {
        let at = cls; let below: u32 = 0;
        while (true) {
            const plain_opt = _.plainClass(at); if (plain_opt == null) return null;
            const plain = plain_opt.?;
            if (pos := unsafe { plain.declared.position(name) }) return PlaceInList{ classes_below: below, position: pos };
            if (plain.base == null) return null;
            at = plain.base.?.sym; below += 1;
        }
    }

    fn mapperOfReference(*_, ty: TypeId, cls: Sym): MapperId? {
        const declared = _.hooks.declared_type_fn(_.hooks.ctx, cls);
        const is_ref = switch (_.hooks.type_data_fn(_.hooks.ctx, declared)) { .ref_ty => true, else => false };
        if (!is_ref || !_.hooks.resolved_type_args_match_fn(_.hooks.ctx, ty)) return null;
        const params = _.hooks.type_arguments_fn(_.hooks.ctx, declared);
        const args = _.hooks.type_arguments_fn(_.hooks.ctx, ty);
        const this_ty = if (params.len < args.len) args[params.len] else ty;
        const actual: usize = if (declared == ty) 0 else if (params.len < args.len) params.len else args.len;
        let pairs = VecBuf<TypePair>{};
        let i: usize = 0;
        while (i < actual) : (i += 1) pairs.push(TypePair{ param: params[i], arg: args[i] });
        pairs.push(TypePair{ param: _.hooks.intern_this_param_fn(_.hooks.ctx, cls), arg: this_ty });
        return _.hooks.mapper_of_pairs_fn(_.hooks.ctx, pairs.slice());
    }

    fn depthOfPlainClass(*_, cls: Sym): u32? {
        let heirs = VecBuf<Sym>{};
        let at = cls; let depth: u32 = 0;
        while (true) {
            if (known := _.state.getDepth(at)) { depth = known + 1; break; }
            heirs.push(at);
            const plain_opt = _.plainClass(at); if (plain_opt == null) return null;
            if (b := plain_opt.?.base) { at = b.sym; } else { depth = 0; break; }
        }
        while (heir := heirs.pop()) {
            _.state.setDepth(heir, depth);
            const pe = _.state.getPlain(heir); if (pe == null) return null;
            const pv = unsafe { pe.?.val }; if (pv == null) return null;
            for (p of unsafe { pv.?.declared.props }) _.state.updateLeastDepth(p.name, depth);
            depth += 1;
        }
        return depth - 1;
    }

    fn memberOfPlainClass(*_, cls: Sym, name: Atom): LookupResult<*const Prop!> {
        const depth_opt = _.depthOfPlainClass(cls);
        if (depth_opt == null) return LookupResult<*const Prop!>{ unhandled: {} };
        const least = _.state.getLeastDepth(name);
        if (least == null || least.? > depth_opt.?) return LookupResult<*const Prop!>{ missing: {} };
        let heirs = VecBuf<BaseStep>{};
        let at = cls; let found: (*const Prop!)? = null;
        while (true) {
            const plain_opt = _.plainClass(at); if (plain_opt == null) return LookupResult<*const Prop!>{ unhandled: {} };
            const plain = plain_opt.?;
            if (p := unsafe { plain.declared.prop(name) }) { found = p; break; }
            if (cached := _.state.getInherited(at, name)) { found = unsafe { cached.val }; break; }
            if (list := _.listOfPlainClass(at)) { found = unsafe { list.prop(name) }; break; }
            if (plain.base == null) break;
            heirs.push(BaseStep{ sym: at, mapper: plain.base.?.mapper });
            at = plain.base.?.sym;
        }
        if (found == null) {
            if (heirs.len > 0) _.state.setInherited(cls, name, null);
            return LookupResult<*const Prop!>{ missing: {} };
        }
        while (step := heirs.pop()) {
            if (p := found) found = _.hooks.alloc_prop_fn(_.hooks.ctx, _.hooks.copy_for_heir_fn(_.hooks.ctx, p, step.mapper));
            _.state.setInherited(step.sym, name, found);
        }
        if (p := found) return LookupResult<*const Prop!>{ found: p };
        return LookupResult<*const Prop!>{ missing: {} };
    }

    ~init() {}
}
