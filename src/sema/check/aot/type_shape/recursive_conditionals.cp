// Source: bun-v1.5.0 src/sema/check/aot/type_shape/recursive_conditionals.rs | Eco: standalone

pub type FileId = u32;
pub type TypeNodeId = u32;
pub type TypeId = u32;
pub type MapperId = u32;
pub type AliasId = u32;
pub type ScopeId = u32;
pub type Atom = u32;
pub type SymFlags = u32;
pub type TypeIdOpt = TypeId?;
pub type SymOpt = Sym?;

pub const MAX_CONSTRAINT_STEPS: usize = 8;
pub const TYPE_NODE_NONE: TypeNodeId = 0xFFFF_FFFF;
pub const SYM_FLAG_TYPE_ALIAS: SymFlags = 1 << 0;

pub struct Sym { file: FileId = 0, id: u32 = 0, fn eql(o: Sym): bool { return _.file == o.file && _.id == o.id; } }
pub struct CondKey { file: FileId = 0, node: TypeNodeId = 0, fn eql(o: CondKey): bool { return _.file == o.file && _.node == o.node; } }
pub struct MappingPair { from_ty: TypeId, to_ty: TypeId }
pub struct CondTypeData { file: FileId, node: TypeNodeId, mapper: MapperId }
pub struct IndexedAccessTypes { obj: TypeId, index: TypeId }
pub struct RefNodeData { name: Atom, args: []const TypeNodeId }
pub struct ImportNodeData { args: []const TypeNodeId, is_typeof: bool }
pub struct CondNodeData { check: TypeNodeId, ext: TypeNodeId, yes: TypeNodeId, no: TypeNodeId }
pub struct IndexedAccessNodes { obj: TypeNodeId, index: TypeNodeId }
pub struct AliasInfo { ty: TypeNodeId = TYPE_NODE_NONE }
pub struct FileAlias { file: FileId, alias: AliasInfo }
pub struct CondCacheEntry { key: CondKey, value: bool }
pub struct DeclEntry { file: FileId, decl: Decl }

pub union(enum) TypeData {
    Cond: CondTypeData, IndexedAccess: IndexedAccessTypes, Keyof: TypeId, Substitution: TypeId, TypeParam: void, Other: void,
}
pub union(enum) TypeNodeKind {
    Ref: RefNodeData, Import: ImportNodeData, Typeof: []const TypeNodeId, Unary: TypeNodeId,
    Tuple: []const TypeNodeId, List: []const TypeNodeId, Cond: CondNodeData, IndexedAccess: IndexedAccessNodes, Other: void,
}
pub union(enum) Decl { Alias: AliasId, Other: void }

struct OwnedVec<T> {
    ptr: ([*]T!)? = null,
    len: usize = 0,
    cap: usize = 0,
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap], new_cap) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(T, new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len] = item; } }
        _.len += 1;
    }
    fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        if (p := _.ptr) return unsafe { p[_.len] };
        return null;
    }
    ~init() {
        if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
    }
}

pub struct RecursiveCondCache {
    entries: OwnedVec<CondCacheEntry> = OwnedVec<CondCacheEntry>{},
    fn get(key: CondKey): bool? {
        if (p := _.entries.ptr) {
            let i: usize = 0;
            while (i < _.entries.len) : (i += 1) { if (unsafe { p[i] }.key.eql(key)) return unsafe { p[i] }.value; }
        }
        return null;
    }
    fn insert(*_, key: CondKey, value: bool) { _.entries.push(CondCacheEntry{ key: key, value: value }); }
}

fn sym_set_insert(set: *OwnedVec<Sym>, sym: Sym): bool {
    if (p := set.ptr) {
        let i: usize = 0;
        while (i < set.len) : (i += 1) { if (unsafe { p[i] }.eql(sym)) return false; }
    }
    set.push(sym);
    return true;
}

fn push_some_nodes(pending: *OwnedVec<CondKey>, file: FileId, nodes: []const TypeNodeId) {
    for (it of nodes) { if (it != TYPE_NODE_NONE) pending.push(CondKey{ file: file, node: it }); }
}

pub struct RecursiveConditionalChecker {
    ctx: *!? = null,
    answers_lowering: bool = false,
    resolution_start: usize = 0,
    stack_len: *const fn (*!?) usize,
    data_of: *const fn (*!?, TypeId) TypeData,
    mapping_of: *const fn (*!?, MapperId) []const MappingPair,
    constraint_of_type_param: *const fn (*!?, TypeId) TypeIdOpt,
    type_node_kind: *const fn (*!?, FileId, TypeNodeId) TypeNodeKind,
    type_scope_of: *const fn (*!?, FileId, TypeNodeId) ScopeId,
    resolve_type_reference_name: *const fn (*!?, FileId, ScopeId, Atom, bool) SymOpt,
    resolve_import_type_sym: *const fn (*!?, FileId, TypeNodeId) SymOpt,
    canonical_sym: *const fn (*!?, Sym) Sym,
    sym_flags: *const fn (*!?, Sym) SymFlags,
    decls_of: *const fn (*!?, Sym) []const DeclEntry,
    alias_of: *const fn (*!?, FileId, AliasId) AliasInfo,
    recursive_conditionals: RecursiveCondCache = RecursiveCondCache{},

    fn has_costly_base_constraint(*_, ty: TypeId): bool {
        const answered_lowering = _.answers_lowering;
        _.answers_lowering = false;
        const prev_start = _.resolution_start;
        _.resolution_start = _.stack_len(_.ctx);
        const is_costly = _.weigh_base_constraint(ty);
        _.resolution_start = prev_start;
        _.answers_lowering = answered_lowering;
        return is_costly;
    }
    fn weigh_base_constraint(*_, ty: TypeId): bool {
        let pending = OwnedVec<TypeId>{};
        pending.push(ty);
        let steps: usize = 0;
        while (part := pending.pop()) {
            steps += 1;
            if (steps > MAX_CONSTRAINT_STEPS) return true;
            switch (_.data_of(_.ctx, part)) {
                .Cond c => {
                    if (_.is_recursive_conditional(c.file, c.node)) return true;
                    for (pair of _.mapping_of(_.ctx, c.mapper)) { if (pair.from_ty != pair.to_ty) pending.push(pair.to_ty); }
                }
                .IndexedAccess ia => { pending.push(ia.obj); pending.push(ia.index); }
                .Keyof operand => pending.push(operand),
                .Substitution base => pending.push(base),
                .TypeParam => { if (c := _.constraint_of_type_param(_.ctx, part)) pending.push(c); }
                .Other => {}
            }
        }
        return false;
    }
    fn is_recursive_conditional(*_, file: FileId, node: TypeNodeId): bool {
        const key = CondKey{ file: file, node: node };
        if (known := _.recursive_conditionals.get(key)) return known;
        const is_rec = _.reaches_itself(file, node);
        _.recursive_conditionals.insert(key, is_rec);
        return is_rec;
    }
    fn reaches_itself(*_, file: FileId, node: TypeNodeId): bool {
        let root_cond = CondNodeData{ check: TYPE_NODE_NONE, ext: TYPE_NODE_NONE, yes: TYPE_NODE_NONE, no: TYPE_NODE_NONE };
        switch (_.type_node_kind(_.ctx, file, node)) { .Cond c => root_cond = c, else => return false }
        let entered = OwnedVec<Sym>{};
        let pending = OwnedVec<CondKey>{};
        const root_parts: [4]TypeNodeId = [root_cond.check, root_cond.ext, root_cond.yes, root_cond.no];
        for (p of root_parts) { pending.push(CondKey{ file: file, node: p }); }
        const target = CondKey{ file: file, node: node };
        while (cur := pending.pop()) {
            if (cur.eql(target)) return true;
            let named: Sym? = null;
            switch (_.type_node_kind(_.ctx, cur.file, cur.node)) {
                .Ref r => {
                    push_some_nodes(*pending, cur.file, r.args);
                    named = _.resolve_type_reference_name(_.ctx, cur.file, _.type_scope_of(_.ctx, cur.file, cur.node), r.name, true);
                }
                .Import imp => {
                    push_some_nodes(*pending, cur.file, imp.args);
                    if (!imp.is_typeof) named = _.resolve_import_type_sym(_.ctx, cur.file, cur.node);
                }
                .Typeof args => push_some_nodes(*pending, cur.file, args),
                .Unary op => { if (op != TYPE_NODE_NONE) pending.push(CondKey{ file: cur.file, node: op }); }
                .Tuple elements => push_some_nodes(*pending, cur.file, elements),
                .List list => push_some_nodes(*pending, cur.file, list),
                .Cond c => { const parts: [4]TypeNodeId = [c.check, c.ext, c.yes, c.no]; push_some_nodes(*pending, cur.file, parts[0..4]); }
                .IndexedAccess ia => { const pair: [2]TypeNodeId = [ia.obj, ia.index]; push_some_nodes(*pending, cur.file, pair[0..2]); }
                .Other => {}
            }
            if (sym := named) {
                const canon = _.canonical_sym(_.ctx, sym);
                if (fa := _.find_only_alias_declaration(canon)) {
                    if (sym_set_insert(*entered, canon)) pending.push(CondKey{ file: fa.file, node: fa.alias.ty });
                }
            }
        }
        return false;
    }
    fn find_only_alias_declaration(symbol: Sym): FileAlias? {
        if ((_.sym_flags(_.ctx, symbol) & SYM_FLAG_TYPE_ALIAS) == 0) return null;
        let found: FileAlias? = null;
        for (entry of _.decls_of(_.ctx, symbol)) {
            switch (entry.decl) {
                .Alias alias_id => {
                    if (found != null) return null;
                    found = FileAlias{ file: entry.file, alias: _.alias_of(_.ctx, entry.file, alias_id) };
                }
                .Other => {}
            }
        }
        return found;
    }
}
