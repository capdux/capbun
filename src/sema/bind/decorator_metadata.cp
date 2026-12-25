// Source: bun-v1.5.0 src/sema/bind/decorator_metadata.rs | Eco: standalone
//! Collects and serializes TypeScript `emitDecoratorMetadata` (`design:type`, `design:paramtypes`, `design:returntype`).

pub type Atom = u32; pub type TypeNodeId = u32; pub type ClassId = u32; pub type MemberId = u32;
pub type FnId = u32; pub type ParamId = u32; pub type ModifierId = u32; pub type NameId = u32;

pub const TYPE_NONE: TypeNodeId = 0xFFFF_FFFF; pub const FN_NONE: FnId = 0xFFFF_FFFF;
pub const KNOWN_OBJECT: Atom = 1; pub const KNOWN_STRING: Atom = 2; pub const KNOWN_NUMBER: Atom = 3;
pub const KNOWN_FUNCTION: Atom = 4; pub const KNOWN_BOOLEAN: Atom = 5; pub const KNOWN_ARRAY: Atom = 6;
pub const KNOWN_BIGINT: Atom = 7; pub const KNOWN_SYMBOL: Atom = 8; pub const KNOWN_PROMISE: Atom = 9;
pub const FLAG_ACCESSOR: u32 = 1 << 0; pub const FLAG_AMBIENT: u32 = 1 << 1;
pub const FLAG_REST: u32 = 1 << 2; pub const FLAG_ASYNC: u32 = 1 << 3;

pub struct Span { start: u32 = 0, len: u32 = 0 }
pub struct IdList { start: u32 = 0, len: u32 = 0 }

pub enum Binding: u8 { Free, Bound }
pub enum MemberKind: u8 { Property, Method, Getter, Setter, Constructor, StaticBlock, IndexSig }
pub enum PropKeyKind: u8 { Name, Private, Computed }
pub enum ModifierKind: u8 { Decorator, Keyword }
pub enum DesignKey: u8 { Type, ParameterTypes, ReturnType }
pub enum MergeKind: u8 { Union, Intersection }
pub enum Keyword: u8 {
    Any, Unknown, Never, Void, Undefined, Null,
    String, Number, Boolean, BigInt, Symbol, Object, ThisKw, Intrinsic,
}

pub enum MetadataGlobal: u8 {
    Object, String, Number, Function, Boolean, Array, BigInt, Symbol, Promise,

    fn name(): Atom {
        return switch (_) {
            .Object => KNOWN_OBJECT, .String => KNOWN_STRING, .Number => KNOWN_NUMBER,
            .Function => KNOWN_FUNCTION, .Boolean => KNOWN_BOOLEAN, .Array => KNOWN_ARRAY,
            .BigInt => KNOWN_BIGINT, .Symbol => KNOWN_SYMBOL, .Promise => KNOWN_PROMISE,
        };
    }
}

pub struct GlobalRef { cls: ClassId, global: MetadataGlobal }
pub union(enum) MetadataReference {
    type_name: TypeNodeId,
    global: GlobalRef,
    fn sortKey(): u64 {
        return switch (_) {
            .type_name id => id as u64,
            .global g => ((1 as u64) << 40) | ((g.cls as u64) << 8) | (@intFromEnum(g.global) as u64),
        };
    }
    fn eql(other: MetadataReference): bool { return _.sortKey() == other.sortKey(); }
}

pub union(enum) ImplicitReferenceKind { decorator_metadata: MetadataReference, jsx_factory: void, jsx_fragment: void, defined_path: void }
pub struct ImplicitReference { kind: ImplicitReferenceKind, binding: Binding }
pub union(enum) NodeData { member: MemberId, param: ParamId }

pub union(enum) Metadata {
    none: void, never: void, unknown: void, any_ty: void, void_ty: void, null_ty: void,
    undef: void, function: void, array: void, boolean: void, str: void, object: void,
    number: void, bigint: void, symbol: void, promise: void, name: TypeNodeId, qualified_name: TypeNodeId,

    fn tagId(): u8 {
        return switch (_) {
            .none => 0, .never => 1, .unknown => 2, .any_ty => 3, .void_ty => 4, .null_ty => 5,
            .undef => 6, .function => 7, .array => 8, .boolean => 9, .str => 10, .object => 11,
            .number => 12, .bigint => 13, .symbol => 14, .promise => 15, .name => 16, .qualified_name => 17,
        };
    }
    fn isNone(): bool { return _.tagId() == 0; }
    fn isUnknown(): bool { return _.tagId() == 2; }
    fn serialized(): SerializedMetadata {
        return switch (_) {
            .none, .any_ty, .unknown, .object => SerializedMetadata{ global: .Object },
            .never, .undef, .null_ty, .void_ty => SerializedMetadata{ undef: {} },
            .str => SerializedMetadata{ global: .String },
            .number => SerializedMetadata{ global: .Number },
            .function => SerializedMetadata{ global: .Function },
            .boolean => SerializedMetadata{ global: .Boolean },
            .array => SerializedMetadata{ global: .Array },
            .promise => SerializedMetadata{ global: .Promise },
            .bigint => SerializedMetadata{ guarded_global: .BigInt },
            .symbol => SerializedMetadata{ guarded_global: .Symbol },
            .name node => SerializedMetadata{ guarded_name: node },
            .qualified_name node => SerializedMetadata{ guarded_qualified_name: node },
        };
    }
}

pub union(enum) SerializedMetadata {
    undef: void, global: MetadataGlobal, guarded_global: MetadataGlobal,
    guarded_name: TypeNodeId, guarded_qualified_name: TypeNodeId,

    fn globals(): [2]MetadataGlobal? {
        let out: [2]MetadataGlobal? = [null, null];
        switch (_) {
            .undef => {},
            .global g => { out[0] = g; },
            .guarded_global g => { out[0] = g; out[1] = .Object; },
            .guarded_name, .guarded_qualified_name => { out[0] = .Object; },
        }
        return out;
    }
}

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

pub union(enum) DesignValue { single: Metadata, types: VecBuf<Metadata>, ~init() {} }
pub struct DesignEntry { key: DesignKey, value: DesignValue, ~init() {} }
pub struct VisitedTypeName { annotated: NodeData, node: TypeNodeId }
pub struct CollectPartStep { kind: MergeKind, part: TypeNodeId }
pub struct MergeStep { kind: MergeKind, left: Metadata }

union(enum) Step {
    collect: TypeNodeId, collect_part: CollectPartStep, merge_step: MergeStep,
    set_array: void, set_indexed_access: void, save_result: void, reset_result: void, finish_conditional: TypeNodeId,
}

pub struct MemberInfo {
    kind: MemberKind = .Property, key_kind: PropKeyKind = .Name, modifiers: Span = Span{},
    flags: u32 = 0, ty: TypeNodeId = TYPE_NONE, func: FnId = FN_NONE, has_runtime: bool = true,
}
pub struct FnInfo { params: Span = Span{}, ret: TypeNodeId = TYPE_NONE, flags: u32 = 0 }
pub struct ParamInfo { flags: u32 = 0, ty: TypeNodeId = TYPE_NONE, modifiers: Span = Span{} }
pub struct CondTypeData { check: TypeNodeId, ext_ty: TypeNodeId, yes: TypeNodeId, no: TypeNodeId }
pub struct ImportTypeData { is_typeof: bool, has_name: bool }

pub union(enum) TypeNodeKind {
    keyword: Keyword, str_lit: void, template_lit: void, num_lit: void, bigint_lit: void, bool_lit: void,
    ref_ty: Span, array: TypeNodeId, tuple: void, readonly: void, fn_ty: void, object: void,
    mapped: void, keyof: void, typeof_ty: void, import_ty: ImportTypeData, indexed_access: TypeNodeId,
    jsdoc: TypeNodeId, union_ty: IdList, intersection: IdList, cond: CondTypeData, other: void,
}

pub struct HirView {
    ctx: *!? = null,
    type_node_kind_fn: *const fn (*!?, TypeNodeId) TypeNodeKind,
    member_info_fn: *const fn (*!?, MemberId) MemberInfo,
    fn_info_fn: *const fn (*!?, FnId) FnInfo,
    param_info_fn: *const fn (*!?, ParamId) ParamInfo,
    class_modifiers_fn: *const fn (*!?, ClassId) Span,
    modifier_kind_fn: *const fn (*!?, ModifierId) ModifierKind,
    first_name_text_fn: *const fn (*!?, Span) Atom?,
    id_list_slice_fn: *const fn (*!?, IdList) []const TypeNodeId,
}

pub fn entityNames(hir: HirView, node: TypeNodeId): Span {
    return switch (hir.type_node_kind_fn(hir.ctx, node)) { .ref_ty span => span, else => Span{} };
}

pub fn findMetadataBinding(references: []const ImplicitReference, reference: MetadataReference): Binding? {
    if (found := findMetadataReference(references, reference)) return found.binding;
    return null;
}

pub fn findMetadataReference(references: []const ImplicitReference, reference: MetadataReference): ImplicitReference? {
    const target_key = reference.sortKey();
    let lo: usize = 0; let hi: usize = references.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const entry = references[mid];
        const entry_opt: u64? = switch (entry.kind) { .decorator_metadata rec => rec.sortKey(), else => null };
        if (ek := entry_opt) {
            if (ek < target_key) { lo = mid + 1; } else if (ek > target_key) { hi = mid; } else return entry;
        } else {
            lo = mid + 1;
        }
    }
    return null;
}

pub fn isLegacyDecoratedMember(hir: HirView, member: MemberId): bool {
    if (!isDecoratableMember(hir, member)) return false;
    const info = hir.member_info_fn(hir.ctx, member);
    return hasDecorators(hir, info.modifiers) || hasParameterDecorator(hir, member);
}

pub fn isFieldMovedByLegacyDecorators(hir: HirView, member: MemberId): bool {
    const info = hir.member_info_fn(hir.ctx, member);
    return info.kind == .Property && (info.flags & FLAG_ACCESSOR) == 0 && isLegacyDecoratedMember(hir, member);
}

pub fn hasDecorators(hir: HirView, modifiers: Span): bool {
    let i: u32 = 0;
    while (i < modifiers.len) : (i += 1) {
        if (hir.modifier_kind_fn(hir.ctx, modifiers.start + i) == .Decorator) return true;
    }
    return false;
}

pub fn isDecoratableMember(hir: HirView, member: MemberId): bool {
    const info = hir.member_info_fn(hir.ctx, member);
    return info.key_kind != .Private && info.kind != .StaticBlock && info.has_runtime;
}

pub fn hasParameterDecorator(hir: HirView, member: MemberId): bool {
    const info = hir.member_info_fn(hir.ctx, member);
    switch (info.kind) {
        .Method, .Getter, .Setter, .Constructor => {
            if (info.func == FN_NONE) return false;
            const fn_info = hir.fn_info_fn(hir.ctx, info.func);
            let i: u32 = 0;
            while (i < fn_info.params.len) : (i += 1) {
                if (hasDecorators(hir, hir.param_info_fn(hir.ctx, fn_info.params.start + i).modifiers)) return true;
            }
            return false;
        },
        else => return false,
    }
}

pub fn firstName(hir: HirView, node: TypeNodeId): Atom? {
    return hir.first_name_text_fn(hir.ctx, entityNames(hir, node));
}

fn isSameVariant(a: Metadata, b: Metadata): bool { return a.tagId() == b.tagId(); }

fn finishMerge(hir: HirView, kind: MergeKind, current: *Metadata): Metadata? {
    switch (current.*) {
        .name node => {
            if (n := firstName(hir, node)) { if (n == KNOWN_OBJECT) return Metadata{ object: {} }; }
            return null;
        },
        .any_ty, .object => return Metadata{ object: {} },
        .unknown => {
            if (kind == .Union) return Metadata{ object: {} };
            current.* = Metadata{ none: {} };
            return null;
        },
        .never => {
            if (kind == .Intersection) return Metadata{ never: {} };
            current.* = Metadata{ none: {} };
            return null;
        },
        .null_ty, .undef => { current.* = Metadata{ none: {} }; return null; },
        else => return null,
    }
}

fn mergeMetadata(hir: HirView, kind: MergeKind, result: *Metadata, left: Metadata) {
    if (left.isNone()) {
        if (kind == .Intersection && result.*.isUnknown()) result.* = Metadata{ undef: {} };
        return;
    }
    if (!isSameVariant(result.*, left)) {
        result.* = switch (result.*) {
            .undef, .null_ty => left,
            .never => if (kind == .Union) left else Metadata{ never: {} },
            .unknown => if (kind == .Union) Metadata{ object: {} } else left,
            else => Metadata{ object: {} },
        };
        return;
    }
    switch (result.*) {
        .name cur => {
            switch (left) {
                .name prev => {
                    const a = firstName(hir, cur);
                    const b = firstName(hir, prev);
                    const same = if (a == null && b == null) true else if (a != null && b != null) a.? == b.? else false;
                    if (!same) result.* = Metadata{ object: {} };
                },
                else => {},
            }
        },
        else => {},
    }
}

fn keywordMetadata(kw: Keyword, current: Metadata): Metadata {
    return switch (kw) {
        .Any => Metadata{ any_ty: {} }, .Unknown => Metadata{ unknown: {} },
        .Never => Metadata{ never: {} }, .Void => Metadata{ void_ty: {} },
        .Undefined => Metadata{ undef: {} }, .Null => Metadata{ null_ty: {} },
        .String => Metadata{ str: {} }, .Number => Metadata{ number: {} },
        .Boolean => Metadata{ boolean: {} }, .BigInt => Metadata{ bigint: {} },
        .Symbol => Metadata{ symbol: {} }, .Object, .ThisKw => Metadata{ object: {} },
        .Intrinsic => current,
    };
}

fn pushMergedParts(hir: HirView, kind: MergeKind, parts_list: IdList, steps: *VecBuf<Step>) {
    const parts = hir.id_list_slice_fn(hir.ctx, parts_list);
    if (parts.len == 0) return;
    let i = parts.len;
    while (i > 1) { i -= 1; steps.push(Step{ collect_part: CollectPartStep{ kind: kind, part: parts[i] } }); }
    steps.push(Step{ collect: parts[0] });
}

pub struct MetadataCollector {
    hir: HirView,
    visited_list: VecBuf<VisitedTypeName> = VecBuf<VisitedTypeName>{},

    static fn init(hir: HirView): MetadataCollector { return MetadataCollector{ hir: hir }; }
    fn visited(): []const VisitedTypeName { return _.visited_list.slice(); }

    fn collectMember(*_, member: MemberId): VecBuf<DesignEntry> {
        let out = VecBuf<DesignEntry>{};
        const data = _.hir.member_info_fn(_.hir.ctx, member);
        const is_decorated = hasDecorators(_.hir, data.modifiers);
        switch (data.kind) {
            .Property => {
                if (!is_decorated) return out;
                const meta = _.collectAnnotation(NodeData{ member: member }, data.ty);
                if ((data.flags & FLAG_AMBIENT) != 0) return out;
                out.push(DesignEntry{ key: .Type, value: DesignValue{ single: meta } });
                return out;
            },
            .Method => {
                if (data.func == FN_NONE) return out;
                let params = _.collectParameters(data.func, is_decorated);
                const ret = _.collectResult(member, is_decorated);
                out.push(DesignEntry{ key: .Type, value: DesignValue{ single: Metadata{ function: {} } } });
                out.push(DesignEntry{ key: .ParameterTypes, value: DesignValue{ types: move params } });
                out.push(DesignEntry{ key: .ReturnType, value: DesignValue{ single: ret } });
                return out;
            },
            .Getter => {
                if (data.func == FN_NONE) return out;
                const ret = _.collectResult(member, is_decorated);
                out.push(DesignEntry{ key: .Type, value: DesignValue{ single: ret } });
                out.push(DesignEntry{ key: .ParameterTypes, value: DesignValue{ types: VecBuf<Metadata>{} } });
                return out;
            },
            .Setter => {
                if (data.func == FN_NONE) return out;
                let params = _.collectParameters(data.func, is_decorated);
                const first_opt: Metadata? = if (params.len > 0) unsafe { params.ptr.?[0] } else null;
                out.push(DesignEntry{ key: .ParameterTypes, value: DesignValue{ types: move params } });
                if (first := first_opt) out.push(DesignEntry{ key: .Type, value: DesignValue{ single: first } });
                return out;
            },
            else => return out,
        }
    }

    fn collectConstructor(*_, cls: ClassId, ctor: FnId): VecBuf<Metadata> {
        return _.collectParameters(ctor, hasDecorators(_.hir, _.hir.class_modifiers_fn(_.hir.ctx, cls)));
    }

    fn collectParameters(*_, func: FnId, is_owner_decorated: bool): VecBuf<Metadata> {
        const fn_info = _.hir.fn_info_fn(_.hir.ctx, func);
        let is_read = is_owner_decorated;
        let out = VecBuf<Metadata>{};
        let i: u32 = 0;
        while (i < fn_info.params.len) : (i += 1) {
            const pid = fn_info.params.start + i;
            const pdata = _.hir.param_info_fn(_.hir.ctx, pid);
            if (hasDecorators(_.hir, pdata.modifiers)) is_read = true;
            if (is_read && (pdata.flags & FLAG_REST) == 0) {
                out.push(_.collectAnnotation(NodeData{ param: pid }, pdata.ty));
            } else {
                out.push(Metadata{ none: {} });
            }
        }
        return out;
    }

    fn collectResult(*_, member: MemberId, is_owner_decorated: bool): Metadata {
        if (!is_owner_decorated) return Metadata{ none: {} };
        const finfo = _.hir.fn_info_fn(_.hir.ctx, _.hir.member_info_fn(_.hir.ctx, member).func);
        if (finfo.ret != TYPE_NONE) return _.collectAnnotation(NodeData{ member: member }, finfo.ret);
        if ((finfo.flags & FLAG_ASYNC) != 0) return Metadata{ promise: {} };
        return Metadata{ undef: {} };
    }

    fn collectAnnotation(*_, annotated: NodeData, annotation: TypeNodeId): Metadata {
        if (annotation == TYPE_NONE) return Metadata{ none: {} };
        let result = Metadata{ none: {} };
        let saved = VecBuf<Metadata>{};
        let steps = VecBuf<Step>{};
        steps.push(Step{ collect: annotation });
        while (step_opt := steps.pop()) {
            switch (step_opt) {
                .collect node => _.collectNode(annotated, node, *result, *steps),
                .collect_part cp => {
                    let left = result;
                    if (fin := finishMerge(_.hir, cp.kind, *left)) {
                        result = fin;
                    } else {
                        steps.push(Step{ merge_step: MergeStep{ kind: cp.kind, left: left } });
                        steps.push(Step{ collect: cp.part });
                    }
                },
                .merge_step ms => mergeMetadata(_.hir, ms.kind, *result, ms.left),
                .set_array => result = Metadata{ array: {} },
                .set_indexed_access => result = if (result.isNone()) Metadata{ array: {} } else Metadata{ object: {} },
                .save_result => { saved.push(result); result = Metadata{ none: {} }; },
                .reset_result => result = Metadata{ none: {} },
                .finish_conditional no => {
                    let left = result;
                    result = saved.pop().?;
                    if (fin := finishMerge(_.hir, .Intersection, *left)) {
                        result = fin;
                    } else {
                        steps.push(Step{ merge_step: MergeStep{ kind: .Intersection, left: left } });
                        steps.push(Step{ collect: no });
                    }
                },
            }
        }
        return result;
    }

    fn collectNode(*_, annotated: NodeData, node: TypeNodeId, result: *Metadata, steps: *VecBuf<Step>) {
        switch (_.hir.type_node_kind_fn(_.hir.ctx, node)) {
            .keyword kw => result.* = keywordMetadata(kw, result.*),
            .str_lit, .template_lit => result.* = Metadata{ str: {} },
            .num_lit => result.* = Metadata{ number: {} },
            .bigint_lit => result.* = Metadata{ bigint: {} },
            .bool_lit => result.* = Metadata{ boolean: {} },
            .ref_ty name_span => {
                _.visited_list.push(VisitedTypeName{ annotated: annotated, node: node });
                result.* = if (name_span.len == 1) Metadata{ name: node } else Metadata{ qualified_name: node };
            },
            .array elem => { steps.push(Step{ set_array: {} }); steps.push(Step{ collect: elem }); },
            .tuple, .readonly => result.* = Metadata{ array: {} },
            .fn_ty => result.* = Metadata{ function: {} },
            .object, .mapped, .keyof, .typeof_ty => result.* = Metadata{ object: {} },
            .import_ty imp => {
                if (imp.is_typeof) {
                    result.* = Metadata{ object: {} };
                } else {
                    const is_name = switch (result.*) { .name, .qualified_name => true, else => false };
                    if (is_name && imp.has_name) result.* = Metadata{ object: {} };
                }
            },
            .indexed_access obj => { steps.push(Step{ set_indexed_access: {} }); steps.push(Step{ collect: obj }); },
            .jsdoc inner => steps.push(Step{ collect: inner }),
            .union_ty parts => pushMergedParts(_.hir, .Union, parts, steps),
            .intersection parts => pushMergedParts(_.hir, .Intersection, parts, steps),
            .cond c => {
                steps.push(Step{ finish_conditional: c.no });
                steps.push(Step{ collect: c.yes });
                steps.push(Step{ reset_result: {} });
                steps.push(Step{ collect: c.ext_ty });
                steps.push(Step{ save_result: {} });
                steps.push(Step{ collect: c.check });
            },
            .other => {},
        }
    }

    ~init() {}
}
