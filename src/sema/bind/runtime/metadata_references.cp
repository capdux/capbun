// Source: bun-v1.5.0 src/sema/bind/runtime/metadata_references.rs | Eco: standalone
//! Collects implicit runtime references required by legacy TypeScript decorator metadata.

pub type Atom = u32; pub type ClassId = u32; pub type MemberId = u32; pub type ScopeId = u32; pub type TypeNodeId = u32;

pub enum MemberKind: u8 { Constructor, Other }
pub enum Binding: u8 { free, bound }
pub enum MetadataGlobal: u8 { Object, Function, Array, String, Number, Boolean, Symbol, BigInt, Undefined }

pub struct GlobalRef { cls: ClassId, global: MetadataGlobal }
pub union(enum) NodeData { member: MemberId, annotated: u32 }
pub union(enum) ClassOwner { stmt: u32, expr: u32 }
pub union(enum) DesignValue { single: Metadata, list: []const Metadata }
pub struct Metadata { globals: [2]MetadataGlobal? = [null, null] }
pub struct DesignEntry { value: DesignValue }
pub struct VisitedType { node: TypeNodeId, annotated: NodeData }
pub struct ClassMember { id: MemberId, kind: MemberKind, func: u32? = null }
pub struct GlobalMember { global: MetadataGlobal, member: MemberId }

pub union(enum) MetadataReference {
    type_name: TypeNodeId,
    global: GlobalRef,
    fn sortKey(): u64 {
        return switch (_) {
            .type_name id => id as u64,
            .global g => ((1 as u64) << 40) | ((g.cls as u64) << 8) | (@intFromEnum(g.global) as u64),
        };
    }
}

pub union(enum) ImplicitReferenceKind { decorator_metadata: MetadataReference }
pub struct PendingReference { reference: MetadataReference, scope: ScopeId, name: Atom, node: NodeData }

pub struct SerializedGlobals {
    first_members: [9]GlobalMember = undefined,
    len: usize = 0,

    fn add(*_, member: MemberId, metadata: Metadata) {
        for (opt_g of metadata.globals) {
            if (g := opt_g) {
                let exists = false; let i: usize = 0;
                while (i < _.len) : (i += 1) { if (_.first_members[i].global == g) { exists = true; break; } }
                if (!exists && _.len < 9) { _.first_members[_.len] = GlobalMember{ global: g, member: member }; _.len += 1; }
            }
        }
    }
    fn addList(*_, member: MemberId, list: []const Metadata) { for (m of list) _.add(member, m); }
    fn addEntries(*_, member: MemberId, entries: []const DesignEntry) {
        for (entry of entries) switch (entry.value) { .single m => _.add(member, m), .list xs => _.addList(member, xs) }
    }
}

pub struct PendingVec {
    ptr: ([*]PendingReference)? = null, len: usize = 0, cap: usize = 0,

    fn push(*_, item: PendingReference) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(PendingReference, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }

    fn sortByReference(*_) {
        let i: usize = 1;
        while (i < _.len) : (i += 1) {
            const key_item = unsafe { _.ptr.?[i] };
            const key_val = key_item.reference.sortKey();
            let j: usize = i;
            while (j > 0 && (unsafe { _.ptr.?[j - 1] }).reference.sortKey() > key_val) : (j -= 1) unsafe { _.ptr.?[j] = _.ptr.?[j - 1]; }
            unsafe { _.ptr.?[j] = key_item; }
        }
    }

    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub struct MetadataCollector {
    ctx: *!? = null,
    class_members_fn: *const fn (*!?, ClassId) []const ClassMember, class_modifiers_fn: *const fn (*!?, ClassId) u32,
    collect_member_fn: *const fn (*!?, MemberId) []const DesignEntry, collect_constructor_fn: *const fn (*!?, ClassId, u32) []const Metadata,
    is_legacy_decorated_fn: *const fn (*!?, MemberId) bool, is_decoratable_fn: *const fn (*!?, MemberId) bool,
    has_decorators_fn: *const fn (*!?, u32) bool, has_param_decorator_fn: *const fn (*!?, MemberId) bool,
    visited_fn: *const fn (*!?) []const VisitedType,
}

fn collectClass(collector: *MetadataCollector, cls: ClassId): SerializedGlobals {
    let serialized = SerializedGlobals{};
    let has_ctor_impl = false;
    for (node of collector.class_members_fn(collector.ctx, cls)) {
        if (node.kind != .Constructor) {
            const entries = collector.collect_member_fn(collector.ctx, node.id);
            if (collector.is_legacy_decorated_fn(collector.ctx, node.id)) serialized.addEntries(node.id, entries);
            continue;
        }
        if (node.func == null) continue;
        const params = collector.collect_constructor_fn(collector.ctx, cls, node.func.?);
        if (has_ctor_impl || !collector.is_decoratable_fn(collector.ctx, node.id)) continue;
        has_ctor_impl = true;
        const mods = collector.class_modifiers_fn(collector.ctx, cls);
        if (collector.has_decorators_fn(collector.ctx, mods) || collector.has_param_decorator_fn(collector.ctx, node.id)) {
            serialized.addList(node.id, params);
        }
    }
    return serialized;
}

pub struct ReferencePass {
    ctx: *!? = null, emits_decorator_metadata: bool = false, has_ts_semantics: bool = false, legacy_decorators: bool = false, class_count: u32 = 0,
    class_scope_fn: *const fn (*!?, ClassId) ScopeId?, type_only_has_scope_fn: *const fn (*!?, ScopeId) bool,
    new_collector_fn: *const fn (*!?) MetadataCollector, first_name_fn: *const fn (*!?, TypeNodeId) Atom?,
    class_owner_fn: *const fn (*!?, ClassId) ClassOwner, scope_parent_fn: *const fn (*!?, ScopeId) ScopeId,
    global_name_fn: *const fn (*!?, MetadataGlobal) Atom, find_binding_fn: *const fn (*!?, ScopeId, Atom) Binding,
    add_implicit_ref_fn: *const fn (*!?, ScopeId, Atom, NodeData, ImplicitReferenceKind),

    fn resolveDecoratorMetadata(*_) {
        if (!_.emits_decorator_metadata || !(_.has_ts_semantics && _.legacy_decorators)) return;
        let pending = PendingVec{};
        let idx: u32 = 0;
        while (idx < _.class_count) : (idx += 1) _.collectClassReferences(idx, *pending);
        pending.sortByReference();
        let i: usize = 0;
        while (i < pending.len) : (i += 1) {
            const e = unsafe { pending.ptr.?[i] };
            _.add_implicit_ref_fn(_.ctx, e.scope, e.name, e.node, ImplicitReferenceKind{ decorator_metadata: e.reference });
        }
    }

    fn collectClassReferences(cls: ClassId, pending: *PendingVec) {
        const opt_scope = _.class_scope_fn(_.ctx, cls);
        if (opt_scope == null) return;
        const class_scope = opt_scope.?;
        if (_.type_only_has_scope_fn(_.ctx, class_scope)) return;
        let collector = _.new_collector_fn(_.ctx);
        const serialized = collectClass(*collector, cls);
        for (v of collector.visited_fn(collector.ctx)) {
            if (name := _.first_name_fn(_.ctx, v.node)) pending.push(PendingReference{ reference: MetadataReference{ type_name: v.node }, scope: class_scope, name: name, node: v.annotated });
        }
        if (_.class_owner_fn(_.ctx, cls) == .expr) return;
        const enclosing = _.scope_parent_fn(_.ctx, class_scope);
        let i: usize = 0;
        while (i < serialized.len) : (i += 1) {
            const gm = serialized.first_members[i];
            const name = _.global_name_fn(_.ctx, gm.global);
            if (_.find_binding_fn(_.ctx, enclosing, name) != .free) pending.push(PendingReference{ reference: MetadataReference{ global: GlobalRef{ cls: cls, global: gm.global } }, scope: enclosing, name: name, node: NodeData{ member: gm.member } });
        }
    }
}
