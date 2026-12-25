// Source: bun-v1.5.0 src/sema/check/aot/written_type.rs | Eco: standalone
//! AOT written type extraction, untrusted alias mention scanning, type-reference rebuilding,
//! SCC-based alias form computation, and undeclared part stripping.

pub type FileId = u32; pub type Sym = u32; pub type TypeId = u32; pub type TypeNodeId = u32;
pub type ExprId = u32; pub type PatId = u32; pub type MapperId = u32; pub type Atom = u32;

pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const TYPE_UNKNOWN: TypeId = 1;
pub const ATOM_OBJECT: Atom = 1;
pub const ATOM_FUNCTION: Atom = 2;

pub const SYM_TYPE_ALIAS: u32 = 1 << 0;
pub const SYM_TYPE: u32 = 1 << 1;
pub const SYM_CLASS: u32 = 1 << 2;
pub const SYM_INTERFACE: u32 = 1 << 3;
pub const SYM_VALUE: u32 = 1 << 4;

pub enum Intrinsic: u8 { Any, Unknown, Never, Void, Null, Undefined, Boolean, String, Number, BigInt, Symbol, Object }

pub enum GaveUp: u8 {
    Unresolved, Cycle, StackLow,
    fn isFunctionOfKey(): bool { return _ == .Unresolved || _ == .Cycle; }
}

pub struct TypeResult {
    ok: bool = true, ty: TypeId = TYPE_UNKNOWN, reason: GaveUp = .Unresolved,
    static fn success(t: TypeId): TypeResult { return TypeResult{ ok: true, ty: t }; }
    static fn failure(r: GaveUp): TypeResult { return TypeResult{ ok: false, reason: r }; }
}

pub union(enum) WrittenType {
    Written: TypeId, Unwritten, GaveUp: GaveUp,
    static fn fromResult(res: TypeResult): WrittenType {
        return if (res.ok) .Written(res.ty) else .GaveUp(res.reason);
    }
}

pub enum AliasScan: u8 { InProgress, MentionsNone, MentionsUntrustedAlias }
pub union(enum) AliasForm { InProgress, Computed: TypeResult }
pub union(enum) Decl { Var: PatId, Param: PatId, Interface: u32, Alias: u32, ImportDefault: u32, ImportNamespace: u32, ImportSpec: u32, Other }
pub struct FileDecl { file: FileId = 0, decl: Decl = .Other }
pub struct IdSpan { start: u32 = 0, len: u32 = 0 }
pub struct IdList { start: u32 = 0, len: u32 = 0 }
pub struct RefNodeData { name: IdSpan = IdSpan{}, args: IdList = IdList{} }
pub struct ImportNodeData { args: IdList = IdList{}, is_typeof: bool = false }
pub struct TypeofNodeData { expr: ExprId = ID_NONE, args: IdList = IdList{} }
pub struct CondNodeData { check: TypeNodeId = ID_NONE, ext: TypeNodeId = ID_NONE, yes: TypeNodeId = ID_NONE, no: TypeNodeId = ID_NONE }
pub struct IndexedAccessData { obj: TypeNodeId = ID_NONE, index: TypeNodeId = ID_NONE }

pub union(enum) TypeNodeKind {
    Ref: RefNodeData, Import: ImportNodeData, Typeof: TypeofNodeData,
    Array: TypeNodeId, Readonly: TypeNodeId, Unique: TypeNodeId, JSDoc: TypeNodeId, Keyof: TypeNodeId,
    Tuple: IdSpan, Union: IdList, Intersection: IdList, Template: IdList, Heritage: IdList,
    Cond: CondNodeData, IndexedAccess: IndexedAccessData, Leaf,
}

pub struct TypeNode { kind: TypeNodeKind = .Leaf }
pub struct TupleElem { ty: TypeNodeId = ID_NONE, has_dots: bool = false, is_variadic: bool = false, rest_ty: TypeNodeId = ID_NONE }
pub struct AliasNode { ty: TypeNodeId = ID_NONE }
pub struct TypeParamNode { default_ty: TypeNodeId = ID_NONE }
pub union(enum) ExprKind { Dot: ExprId, Other }
pub struct ExprNode { kind: ExprKind = .Other }
pub struct RefTypeData { target: Sym = 0 }
pub struct TupleTypeData { flags_len: usize = 0, readonly: bool = false }
pub struct MappedTypeData { mapper: MapperId = 0 }

pub union(enum) TypeData {
    Intrinsic: Intrinsic, EnumLit, Enum, TypeParam, ThisParam, Marker, Synth, ReverseMapped,
    Anon: MappedTypeData, Fns: MappedTypeData,
    Union: []const TypeId, Intersection: []const TypeId, Ref: RefTypeData, Tuple: TupleTypeData, Other,
}

pub struct FileTypeNodeKey {
    file: FileId = 0, node: TypeNodeId = ID_NONE,
    fn eql(other: FileTypeNodeKey): bool { return _.file == other.file && _.node == other.node; }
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
        if (_.len_val >= _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; }
        _.len_val += 1;
    }

    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }

    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct KeyValMap<K, V> {
    keys: VecBuf<K> = VecBuf<K>{},
    vals: VecBuf<V> = VecBuf<V>{},

    fn get(key: K): V? {
        let i: usize = 0;
        while (i < _.keys.len()) : (i += 1) {
            if (_.keys.get(i) == key) return _.vals.get(i);
        }
        return null;
    }

    fn containsKey(key: K): bool { return _.get(key) != null; }

    fn insert(*_, key: K, val: V) {
        let i: usize = 0;
        while (i < _.keys.len()) : (i += 1) {
            if (_.keys.get(i) == key) { _.vals.set(i, val); return; }
        }
        _.keys.push(key);
        _.vals.push(val);
    }

    fn remove(*_, key: K) {
        let i: usize = 0;
        while (i < _.keys.len()) : (i += 1) {
            if (_.keys.get(i) == key) {
                const last = _.keys.len() - 1;
                if (i != last) {
                    const lk = _.keys.get(last);
                    const lv = _.vals.get(last);
                    _.keys.set(i, lk);
                    _.vals.set(i, lv);
                }
                * = _.keys.pop();
                * = _.vals.pop();
                return;
            }
        }
    }

    ~init() { _.keys.~init(); _.vals.~init(); }
}

pub struct FileNodeMap<V> {
    keys: VecBuf<FileTypeNodeKey> = VecBuf<FileTypeNodeKey>{},
    vals: VecBuf<V> = VecBuf<V>{},

    fn get(key: FileTypeNodeKey): V? {
        let i: usize = 0;
        while (i < _.keys.len()) : (i += 1) {
            if (_.keys.get(i).eql(key)) return _.vals.get(i);
        }
        return null;
    }

    fn insert(*_, key: FileTypeNodeKey, val: V) {
        let i: usize = 0;
        while (i < _.keys.len()) : (i += 1) {
            if (_.keys.get(i).eql(key)) { _.vals.set(i, val); return; }
        }
        _.keys.push(key);
        _.vals.push(val);
    }

    ~init() { _.keys.~init(); _.vals.~init(); }
}

pub struct NamedTypes {
    symbols: VecBuf<Sym> = VecBuf<Sym>{},
    annotations: VecBuf<FileTypeNodeKey> = VecBuf<FileTypeNodeKey>{},
    collected_annotations: usize = 0,
    has_untrusted_part: bool = false,
    reads_declarations: bool = false,

    fn containsAnnotation(key: FileTypeNodeKey): bool {
        for (a of _.annotations.slice()) { if (a.eql(key)) return true; }
        return false;
    }

    ~init() { _.symbols.~init(); _.annotations.~init(); }
}

pub struct ScannedSymbol { symbol: Sym = 0, mentions_untrusted_alias: bool = false }
pub struct ReferrerEdge { target_idx: usize = 0, referrer_idx: usize = 0 }

pub struct AliasScanGraph {
    nodes: VecBuf<ScannedSymbol> = VecBuf<ScannedSymbol>{},
    edges: VecBuf<ReferrerEdge> = VecBuf<ReferrerEdge>{},
    index_of: KeyValMap<Sym, usize> = KeyValMap<Sym, usize>{},

    fn add(*_, symbol: Sym) {
        _.index_of.insert(symbol, _.nodes.len());
        _.nodes.push(ScannedSymbol{ symbol: symbol });
    }

    fn addReferrer(*_, symbol: Sym, referrer: usize): bool {
        const index = _.index_of.get(symbol) orelse return false;
        _.edges.push(ReferrerEdge{ target_idx: index, referrer_idx: referrer });
        return true;
    }

    fn propagateMentions(*_) {
        let pending = VecBuf<usize>{};
        let i: usize = 0;
        while (i < _.nodes.len()) : (i += 1) {
            if (_.nodes.get(i).mentions_untrusted_alias) pending.push(i);
        }
        while (index := pending.pop()) {
            for (edge of _.edges.slice()) {
                if (edge.target_idx == index) {
                    let ref_node = _.nodes.get(edge.referrer_idx);
                    if (!ref_node.mentions_untrusted_alias) {
                        ref_node.mentions_untrusted_alias = true;
                        _.nodes.set(edge.referrer_idx, ref_node);
                        pending.push(edge.referrer_idx);
                    }
                }
            }
        }
    }

    fn mentionsUntrustedAlias(symbol: Sym): bool {
        const idx = _.index_of.get(symbol) orelse return false;
        return _.nodes.get(idx).mentions_untrusted_alias;
    }

    ~init() { _.nodes.~init(); _.edges.~init(); _.index_of.~init(); }
}

pub struct AliasEdge { from_idx: u32 = 0, to_idx: u32 = 0 }

pub struct AliasReferences {
    aliases: VecBuf<Sym> = VecBuf<Sym>{},
    edges: VecBuf<AliasEdge> = VecBuf<AliasEdge>{},
    ~init() { _.aliases.~init(); _.edges.~init(); }
}

pub struct SccResult {
    comp_members: VecBuf<usize> = VecBuf<usize>{},
    comp_starts: VecBuf<usize> = VecBuf<usize>{},
    comp_lens: VecBuf<usize> = VecBuf<usize>{},
    ~init() { _.comp_members.~init(); _.comp_starts.~init(); _.comp_lens.~init(); }
}

pub struct StripWalk {
    path: VecBuf<TypeId> = VecBuf<TypeId>{},
    finished: KeyValMap<TypeId, TypeId> = KeyValMap<TypeId, TypeId>{},

    fn pathContains(ty: TypeId): bool {
        for (t of _.path.slice()) { if (t == ty) return true; }
        return false;
    }

    ~init() { _.path.~init(); _.finished.~init(); }
}

pub struct TypePair { param: TypeId = 0, arg: TypeId = 0 }
pub struct FoundAlias { file: FileId = 0, alias: AliasNode = AliasNode{} }
pub struct TypeParamListEntry { file: FileId = 0, params: IdSpan = IdSpan{} }

pub struct HirFileView {
    ids: []const u32 = [], types: []const TypeNode = [], tuple_elems: []const TupleElem = [],
    aliases: []const AliasNode = [], type_params: []const TypeParamNode = [],
    exprs: []const ExprNode = [], type_scopes: []const u32 = [],

    fn idsSlice(list: IdList): []const u32 {
        const start = usize(list.start);
        const end = start + usize(list.len);
        if (end > _.ids.len) { const empty: [0]u32 = undefined; return empty[0..0]; }
        return _.ids[start..end];
    }
}

pub fn pushNodes(pending: *VecBuf<TypeNodeId>, nodes: []const TypeNodeId) {
    for (node of nodes) { if (node != ID_NONE) pending.push(node); }
}

pub fn hasDeclaredParts(data: TypeData): bool {
    return switch (data) {
        .Union, .Intersection, .Ref, .Tuple, .Anon, .Fns, .Synth, .ReverseMapped => true,
        else => false,
    };
}

pub fn tupleElementTypeNode(elem: TupleElem): TypeNodeId {
    return if (elem.has_dots && elem.rest_ty != ID_NONE) elem.rest_ty else elem.ty;
}

pub fn isFunctionOfKey(answer: TypeResult): bool {
    return if (answer.ok) true else answer.reason.isFunctionOfKey();
}

pub fn isUndeclaredIntrinsic(intrinsic: Intrinsic): bool {
    return switch (intrinsic) { .String, .Number, .BigInt, .Symbol, .Object => true, else => false };
}

pub fn declaresTypeAlone(decl: Decl): bool {
    return switch (decl) { .Interface, .Alias, .ImportDefault, .ImportNamespace, .ImportSpec => true, else => false };
}

fn containsTypeId(list: VecBuf<TypeId>, ty: TypeId): bool {
    for (t of list.slice()) { if (t == ty) return true; }
    return false;
}

fn slicesEqualTypeId(a: []const TypeId, b: []const TypeId): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}

pub fn stronglyConnectedComponents(node_count: usize, edges: []const AliasEdge): SccResult {
    if (node_count == 0) return SccResult{};
    let result = SccResult{};
    let index_arr = VecBuf<u32>{};
    let lowlink = VecBuf<u32>{};
    let on_stack = VecBuf<bool>{};
    let stack = VecBuf<usize>{};
    let i: usize = 0;
    while (i < node_count) : (i += 1) { index_arr.push(ID_NONE); lowlink.push(0); on_stack.push(false); }
    let next_index: u32 = 0;
    let v: usize = 0;
    while (v < node_count) : (v += 1) {
        if (index_arr.get(v) == ID_NONE) {
            tarjanVisit(v, edges, *index_arr, *lowlink, *on_stack, *stack, *next_index, *result);
        }
    }
    return move result;
}

fn tarjanVisit(
    v: usize, edges: []const AliasEdge, index_arr: *VecBuf<u32>, lowlink: *VecBuf<u32>,
    on_stack: *VecBuf<bool>, stack: *VecBuf<usize>, next_index: *u32, result: *SccResult,
) {
    const cur_idx = next_index.*;
    next_index.* = cur_idx + 1;
    index_arr.set(v, cur_idx);
    lowlink.set(v, cur_idx);
    stack.push(v);
    on_stack.set(v, true);
    for (edge of edges) {
        if (usize(edge.from_idx) != v) continue;
        const w = usize(edge.to_idx);
        if (index_arr.get(w) == ID_NONE) {
            tarjanVisit(w, edges, index_arr, lowlink, on_stack, stack, next_index, result);
            const lw = lowlink.get(w);
            if (lw < lowlink.get(v)) lowlink.set(v, lw);
        } else if (on_stack.get(w)) {
            const iw = index_arr.get(w);
            if (iw < lowlink.get(v)) lowlink.set(v, iw);
        }
    }
    if (lowlink.get(v) == index_arr.get(v)) {
        const start = result.comp_members.len();
        let count: usize = 0;
        while (w := stack.pop()) {
            on_stack.set(w, false);
            result.comp_members.push(w);
            count += 1;
            if (w == v) break;
        }
        result.comp_starts.push(start);
        result.comp_lens.push(count);
    }
}

pub struct Queries {
    ran_out_of_stack: bool = false,
    flow_analysis_disabled_count: usize = 0,
    stack_low: bool = false,
    written_forms: FileNodeMap<TypeId> = FileNodeMap<TypeId>{},
    unwritten_forms: FileNodeMap<GaveUp> = FileNodeMap<GaveUp>{},
    alias_mentions_cache: FileNodeMap<bool> = FileNodeMap<bool>{},
    alias_reads: KeyValMap<Sym, bool> = KeyValMap<Sym, bool>{},
    reads_untrusted_cache: KeyValMap<TypeId, bool> = KeyValMap<TypeId, bool>{},
    alias_scans: KeyValMap<Sym, AliasScan> = KeyValMap<Sym, AliasScan>{},
    alias_forms: KeyValMap<Sym, AliasForm> = KeyValMap<Sym, AliasForm>{},
    hir_files: []const HirFileView = [],
    type_table: []const TypeData = [],

    fn isCutShort(): bool { return _.ran_out_of_stack || _.flow_analysis_disabled_count > 0; }
    fn hir(file: FileId): HirFileView { return if (usize(file) < _.hir_files.len) _.hir_files[usize(file)] else HirFileView{}; }
    fn typeData(ty: TypeId): TypeData { return if (usize(ty) < _.type_table.len) _.type_table[usize(ty)] else .Other; }

    fn computeWrittenType(*_, file: FileId, node: TypeNodeId): WrittenType {
        if (node == ID_NONE || !_.isFileTrusted(file)) return .Unwritten;
        return WrittenType.fromResult(_.writtenForm(file, node));
    }

    fn computeWrittenVariableType(*_, symbol: Sym): WrittenType {
        let written: TypeId? = null;
        for (entry of _.declsOf(symbol)) {
            let pattern: PatId = ID_NONE;
            switch (entry.decl) {
                .Var p => { pattern = p; },
                .Param p => { pattern = p; },
                else => { if (declaresTypeAlone(entry.decl)) continue; return .Unwritten; },
            }
            const node = _.typeAnnotationOfPat(entry.file, pattern);
            const declared = switch (_.computeWrittenType(entry.file, node)) {
                .Written d => d, .Unwritten => return .Unwritten, .GaveUp r => return .GaveUp(r),
            };
            if (first := written) { if (first != declared) return .Unwritten; }
            written = declared;
        }
        if (w := written) return .Written(w);
        return .Unwritten;
    }

    fn writtenForm(*_, file: FileId, node: TypeNodeId): TypeResult {
        const key = FileTypeNodeKey{ file: file, node: node };
        if (known := _.written_forms.get(key)) return TypeResult.success(known);
        if (reason := _.unwritten_forms.get(key)) return TypeResult.failure(reason);
        if (_.stack_low) return TypeResult.failure(.Unresolved);
        const full_raw = _.typeFromNode(file, node);
        const res_full = _.resolved(full_raw);
        let answer = res_full;
        if (res_full.ok && _.mentionsUntrustedAlias(file, node)) {
            answer = _.rebuild(file, node, res_full.ty);
        }
        if (isFunctionOfKey(answer) && !_.isCutShort()) {
            if (answer.ok) _.written_forms.insert(key, answer.ty);
            else _.unwritten_forms.insert(key, answer.reason);
        }
        return answer;
    }

    fn mentionsUntrustedAlias(*_, file: FileId, node: TypeNodeId): bool {
        const key = FileTypeNodeKey{ file: file, node: node };
        if (known := _.alias_mentions_cache.get(key)) return known;
        let named = NamedTypes{};
        const one: [1]TypeNodeId = [ node ];
        _.collectNamedTypes(file, one[0..1], *named);
        const mentions = _.hasUntrustedMention(named);
        if (!_.isCutShort() && !_.stack_low) _.alias_mentions_cache.insert(key, mentions);
        return mentions;
    }

    fn collectNamedTypes(*_, file: FileId, nodes: []const TypeNodeId, named: *NamedTypes) {
        _.collectTypesNamedIn(file, nodes, named);
        _.collectTypesOfAnnotations(named);
    }

    fn collectTypesOfAnnotations(*_, named: *NamedTypes) {
        const reads_declarations = named.reads_declarations;
        while (named.collected_annotations < named.annotations.len()) {
            const ann = named.annotations.get(named.collected_annotations);
            named.collected_annotations += 1;
            const one: [1]TypeNodeId = [ ann.node ];
            _.collectTypesNamedIn(ann.file, one[0..1], named);
        }
        named.reads_declarations = reads_declarations;
    }

    fn collectTypesNamedIn(*_, file: FileId, nodes: []const TypeNodeId, named: *NamedTypes) {
        const h = _.hir(file);
        let pending = VecBuf<TypeNodeId>{};
        pushNodes(*pending, nodes);
        while (node := pending.pop()) {
            const idx = usize(node);
            if (idx >= h.types.len) continue;
            switch (h.types[idx].kind) {
                .Ref r => {
                    pushNodes(*pending, h.idsSlice(r.args));
                    const sym = _.findReferencedSymbol(file, node, r.name);
                    _.addNamedType(sym, usize(r.args.len), named);
                    _.addAliasArguments(file, sym, r.args, named);
                },
                .Import imp => {
                    pushNodes(*pending, h.idsSlice(imp.args));
                    const sym = _.findImportedSymbol(file, node);
                    if (!imp.is_typeof) {
                        _.addNamedType(sym, usize(imp.args.len), named);
                        _.addAliasArguments(file, sym, imp.args, named);
                    } else {
                        _.addAnnotationsOfValue(sym, named);
                    }
                },
                .Typeof tf => {
                    pushNodes(*pending, h.idsSlice(tf.args));
                    _.addAnnotationsOfValue(_.findFirstIdentifierSymbol(file, tf.expr), named);
                },
                .Array op => { const a: [1]TypeNodeId = [ op ]; pushNodes(*pending, a[0..1]); },
                .Readonly op => { const a: [1]TypeNodeId = [ op ]; pushNodes(*pending, a[0..1]); },
                .Unique op => { const a: [1]TypeNodeId = [ op ]; pushNodes(*pending, a[0..1]); },
                .JSDoc op => { const a: [1]TypeNodeId = [ op ]; pushNodes(*pending, a[0..1]); },
                .Keyof op => {
                    const a: [1]TypeNodeId = [ op ];
                    pushNodes(*pending, a[0..1]);
                    _.addReadTypes(file, a[0..1], named);
                },
                .Tuple elems => {
                    let i: usize = 0;
                    while (i < usize(elems.len)) : (i += 1) {
                        const ei = usize(elems.start) + i;
                        if (ei < h.tuple_elems.len && h.tuple_elems[ei].ty != ID_NONE) pending.push(h.tuple_elems[ei].ty);
                    }
                },
                .Union list => pushNodes(*pending, h.idsSlice(list)),
                .Intersection list => pushNodes(*pending, h.idsSlice(list)),
                .Template list => pushNodes(*pending, h.idsSlice(list)),
                .Heritage list => pushNodes(*pending, h.idsSlice(list)),
                .Cond c => {
                    const all: [4]TypeNodeId = [ c.check, c.ext, c.yes, c.no ];
                    pushNodes(*pending, all[0..4]);
                    const rd: [2]TypeNodeId = [ c.check, c.ext ];
                    _.addReadTypes(file, rd[0..2], named);
                },
                .IndexedAccess ia => {
                    const pair: [2]TypeNodeId = [ ia.obj, ia.index ];
                    pushNodes(*pending, pair[0..2]);
                    const one: [1]TypeNodeId = [ ia.obj ];
                    _.addReadTypes(file, one[0..1], named);
                },
                .Leaf => {},
            }
        }
    }

    fn addNamedType(symbol_opt: Sym?, written_count: usize, named: *NamedTypes) {
        const raw_sym = symbol_opt orelse return;
        const symbol = _.canonical(raw_sym);
        const flags = _.symbolFlags(symbol);
        if (_.findTypeAlias(symbol) != null) { named.symbols.push(symbol); }
        else if ((flags & SYM_TYPE_ALIAS) != 0 || (flags & SYM_TYPE) == 0) { named.has_untrusted_part = true; }
        else if (_.takesMoreTypeArguments(symbol, written_count)) { named.symbols.push(symbol); }
    }

    fn takesMoreTypeArguments(symbol: Sym, written_count: usize): bool {
        if (only_len := _.onlyTypeParamListLen(symbol)) { if (only_len <= written_count) return false; }
        return written_count < _.typeArgumentMaxArity(symbol);
    }

    fn addReadTypes(*_, file: FileId, nodes: []const TypeNodeId, named: *NamedTypes) {
        named.reads_declarations = true;
        if (!named.has_untrusted_part) named.has_untrusted_part = _.readsUntrustedType(file, nodes);
    }

    fn addAliasArguments(*_, file: FileId, symbol_opt: Sym?, arguments: IdList, named: *NamedTypes) {
        const raw_sym = symbol_opt orelse return;
        if (arguments.len == 0) return;
        const symbol = _.canonical(raw_sym);
        if (_.readsDeclarationsOfArguments(symbol, usize(arguments.len))) {
            _.addReadTypes(file, _.hir(file).idsSlice(arguments), named);
        }
    }

    fn readsDeclarationsOfArguments(*_, symbol: Sym, written_count: usize): bool {
        if (written_count == 0 || _.findTypeAlias(symbol) == null) return false;
        if (known := _.alias_reads.get(symbol)) return known;
        if (_.stack_low) return true;
        _.alias_reads.insert(symbol, true);
        const decl_types = _.collectDeclarationTypes(symbol);
        const reads = decl_types.reads_declarations;
        _.alias_reads.insert(symbol, reads);
        return reads;
    }

    fn readsUntrustedType(*_, file: FileId, nodes: []const TypeNodeId): bool {
        for (node of nodes) {
            if (node != ID_NONE && _.readsUntrustedDeclaration(_.typeFromNode(file, node))) return true;
        }
        return false;
    }

    fn readsUntrustedDeclaration(*_, ty: TypeId): bool {
        if (known := _.reads_untrusted_cache.get(ty)) return known;
        let visited = VecBuf<TypeId>{};
        const answer = _.hasUntrustedDeclaration(ty, *visited);
        if (!_.isCutShort()) _.reads_untrusted_cache.insert(ty, answer);
        return answer;
    }

    fn hasUntrustedDeclaration(*_, ty: TypeId, visited: *VecBuf<TypeId>): bool {
        const data = _.typeData(ty);
        if (!hasDeclaredParts(data) || containsTypeId(visited.*, ty)) return false;
        visited.push(ty);
        if (_.stack_low) return true;
        return switch (data) {
            .Union parts => {
                for (part of parts) { if (hasDeclaredParts(_.typeData(part)) && _.hasUntrustedDeclaration(part, visited)) return true; }
                return false;
            },
            .Intersection parts => {
                for (part of parts) { if (hasDeclaredParts(_.typeData(part)) && _.hasUntrustedDeclaration(part, visited)) return true; }
                return false;
            },
            .Ref r => {
                if (!_.isDeclaredInTypeFunctionFiles(r.target)) return true;
                for (arg of _.typeArguments(ty)) { if (_.hasUntrustedDeclaration(arg, visited)) return true; }
                return false;
            },
            .Tuple => {
                for (elem of _.typeArguments(ty)) { if (_.hasUntrustedDeclaration(elem, visited)) return true; }
                return false;
            },
            .Anon, .Fns, .Synth, .ReverseMapped => !_.isObjectTypeTrusted(ty),
            else => false,
        };
    }

    fn addAnnotationsOfValue(*_, value_opt: Sym?, named: *NamedTypes) {
        const raw = value_opt orelse { named.has_untrusted_part = true; return; };
        const value = _.canonical(raw);
        if (!_.isSymbolTrusted(value)) { named.has_untrusted_part = true; return; }
        for (entry of _.declsOf(value)) {
            let pattern: PatId = ID_NONE;
            switch (entry.decl) { .Var p => { pattern = p; }, .Param p => { pattern = p; }, else => continue }
            const ann = _.typeAnnotationOfPat(entry.file, pattern);
            if (ann == ID_NONE) { named.has_untrusted_part = true; }
            else {
                const key = FileTypeNodeKey{ file: entry.file, node: ann };
                if (!named.containsAnnotation(key)) named.annotations.push(key);
            }
        }
    }

    fn hasUntrustedMention(*_, named: NamedTypes): bool {
        if (named.has_untrusted_part) return true;
        if (named.symbols.isEmpty()) return false;
        let graph = AliasScanGraph{};
        let mentions = false;
        for (symbol of named.symbols.slice()) {
            if (_.scanAlias(symbol, *graph) == .MentionsUntrustedAlias) mentions = true;
        }
        if (graph.nodes.isEmpty()) return mentions;
        _.scanAliasDeclarations(*graph);
        if (mentions) return true;
        for (symbol of named.symbols.slice()) { if (graph.mentionsUntrustedAlias(symbol)) return true; }
        return false;
    }

    fn hasTransparentDefaults(symbol: Sym): bool {
        if (_.findTypeAlias(symbol) != null) return false;
        for (entry of _.typeParamLists(symbol)) {
            if (entry.params.len > 0 && !_.isTypeFunctionFile(entry.file)) return false;
        }
        return true;
    }

    fn scanAlias(*_, symbol: Sym, graph: *AliasScanGraph): AliasScan {
        if (!_.isTransparentAlias(symbol) && !_.hasTransparentDefaults(symbol)) return .MentionsUntrustedAlias;
        if (scan := _.alias_scans.get(symbol)) return scan;
        _.alias_scans.insert(symbol, .InProgress);
        graph.add(symbol);
        return .InProgress;
    }

    fn scanAliasDeclarations(*_, graph: *AliasScanGraph) {
        let scanned: usize = 0;
        while (scanned < graph.nodes.len()) : (scanned += 1) {
            const symbol = graph.nodes.get(scanned).symbol;
            const named = _.collectDeclarationTypes(symbol);
            let mentions = named.has_untrusted_part;
            for (target of named.symbols.slice()) {
                switch (_.scanAlias(target, graph)) {
                    .MentionsUntrustedAlias => { mentions = true; },
                    .MentionsNone => {},
                    .InProgress => { if (!graph.addReferrer(target, scanned)) mentions = true; },
                }
            }
            let node = graph.nodes.get(scanned);
            node.mentions_untrusted_alias = mentions;
            graph.nodes.set(scanned, node);
        }
        graph.propagateMentions();
        const cut_short = _.isCutShort();
        for (node of graph.nodes.slice()) {
            const scan: AliasScan = if (node.mentions_untrusted_alias) .MentionsUntrustedAlias else .MentionsNone;
            if (cut_short) _.alias_scans.remove(node.symbol);
            else _.alias_scans.insert(node.symbol, scan);
        }
    }

    fn collectDeclarationTypes(*_, symbol: Sym): NamedTypes {
        let named = NamedTypes{};
        if (found := _.findTypeAlias(symbol)) {
            const one: [1]TypeNodeId = [ found.alias.ty ];
            _.collectNamedTypes(found.file, one[0..1], *named);
        }
        for (entry of _.typeParamLists(symbol)) {
            const h = _.hir(entry.file);
            let defs = VecBuf<TypeNodeId>{};
            let i: usize = 0;
            while (i < usize(entry.params.len)) : (i += 1) {
                const pi = usize(entry.params.start) + i;
                if (pi < h.type_params.len) defs.push(h.type_params[pi].default_ty);
            }
            _.collectNamedTypes(entry.file, defs.slice(), *named);
        }
        return move named;
    }

    // ── Rebuilding Written Forms ────────────────────────────────────────────

    fn rebuild(*_, file: FileId, node: TypeNodeId, full: TypeId): TypeResult {
        const h = _.hir(file);
        const idx = usize(node);
        if (idx >= h.types.len) return TypeResult.success(_.stripUndeclaredParts(full));
        return switch (h.types[idx].kind) {
            .Union members => {
                let forms = VecBuf<TypeId>{};
                if (err_r := _.collectWrittenForms(file, h.idsSlice(members), *forms)) return TypeResult.failure(err_r);
                return TypeResult.success(_.makeUnion(forms.slice()));
            },
            .Intersection parts => {
                let forms = VecBuf<TypeId>{};
                if (err_r := _.collectWrittenForms(file, h.idsSlice(parts), *forms)) return TypeResult.failure(err_r);
                return TypeResult.success(_.intersectForms(forms.slice()));
            },
            .Array element => {
                if (!_.isArray(full)) return TypeResult.success(_.stripUndeclaredParts(full));
                const r = _.writtenForm(file, element);
                if (!r.ok) return r;
                const one: [1]TypeId = [ r.ty ];
                return TypeResult.success(_.createTypeReference(full, one[0..1]));
            },
            .Tuple elements => _.rebuildTuple(file, elements, full),
            .Readonly op => if (op != ID_NONE) _.rebuild(file, op, full) else TypeResult.success(_.stripUndeclaredParts(full)),
            .Ref r => _.rebuildReference(file, _.findReferencedSymbol(file, node, r.name), r.args, full),
            .Import imp => if (!imp.is_typeof) _.rebuildReference(file, _.findImportedSymbol(file, node), imp.args, full) else TypeResult.success(_.stripUndeclaredParts(full)),
            else => TypeResult.success(_.stripUndeclaredParts(full)),
        };
    }

    fn collectWrittenForms(*_, file: FileId, nodes: []const TypeNodeId, out: *VecBuf<TypeId>): GaveUp? {
        for (node of nodes) {
            const r = _.writtenForm(file, node);
            if (!r.ok) return r.reason;
            out.push(r.ty);
        }
        return null;
    }

    fn intersectForms(forms: []const TypeId): TypeId {
        for (f of forms) { if (f == TYPE_UNKNOWN) return TYPE_UNKNOWN; }
        return _.makeIntersection(forms);
    }

    fn rebuildTuple(*_, file: FileId, elements: IdSpan, full: TypeId): TypeResult {
        const h = _.hir(file);
        let flags_len: usize = 0;
        let readonly_flag = false;
        switch (_.typeData(full)) {
            .Tuple t => { flags_len = t.flags_len; readonly_flag = t.readonly; },
            else => return TypeResult.success(_.stripUndeclaredParts(full)),
        }
        if (flags_len != usize(elements.len)) return TypeResult.success(_.stripUndeclaredParts(full));
        let nodes = VecBuf<TypeNodeId>{};
        let i: usize = 0;
        while (i < usize(elements.len)) : (i += 1) {
            const ei = usize(elements.start) + i;
            if (ei >= h.tuple_elems.len || h.tuple_elems[ei].is_variadic) return TypeResult.success(_.stripUndeclaredParts(full));
            nodes.push(tupleElementTypeNode(h.tuple_elems[ei]));
        }
        let forms = VecBuf<TypeId>{};
        if (err_r := _.collectWrittenForms(file, nodes.slice(), *forms)) return TypeResult.failure(err_r);
        return TypeResult.success(_.makeTuple(forms.slice(), readonly_flag));
    }

    fn rebuildReference(*_, file: FileId, named_opt: Sym?, arguments: IdList, full: TypeId): TypeResult {
        const named = named_opt orelse return TypeResult.success(_.stripUndeclaredParts(full));
        const symbol = _.canonical(named);
        const is_alias = _.findTypeAlias(symbol) != null;
        if (!is_alias && !_.takesOnlyWrittenArguments(symbol, usize(arguments.len))) return TypeResult.success(_.stripUndeclaredParts(full));
        const arg_nodes = _.hir(file).idsSlice(arguments);
        if (_.readsDeclarationsOfArguments(symbol, usize(arguments.len)) && _.readsUntrustedType(file, arg_nodes)) {
            return TypeResult.success(_.stripUndeclaredParts(full));
        }
        let forms = VecBuf<TypeId>{};
        if (err_r := _.collectWrittenForms(file, arg_nodes, *forms)) return TypeResult.failure(err_r);
        const raw_types = _.typesFromNodes(file, arg_nodes);
        if (!slicesEqualTypeId(forms.slice(), raw_types.slice()) && (is_alias || _.isSymbolTrusted(symbol))) {
            return TypeResult.success(TYPE_UNKNOWN);
        }
        if (is_alias) return _.referenceToAlias(symbol, forms.slice(), full);
        return _.resolved(_.typeReference(symbol, forms.slice()));
    }

    fn takesOnlyWrittenArguments(symbol: Sym, written_count: usize): bool {
        const flags = _.symbolFlags(symbol);
        return (flags & (SYM_CLASS | SYM_INTERFACE)) != 0
            && (flags & SYM_TYPE_ALIAS) == 0
            && _.localTypeParamsOfSymbol(symbol).len == written_count
            && _.outerTypeParamsOfSymbol(symbol).len == 0;
    }

    fn referenceToAlias(*_, alias: Sym, arguments: []const TypeId, full: TypeId): TypeResult {
        let params = VecBuf<TypeId>{};
        for (p of _.localTypeParamsOfSymbol(alias)) params.push(p);
        if (params.len() != arguments.len) return TypeResult.success(_.stripUndeclaredParts(full));
        if (_.isIntrinsicAlias(alias)) return _.resolved(_.typeReference(alias, arguments));
        const form_res = _.aliasForm(alias);
        if (!form_res.ok || params.len() == 0) return form_res;
        let pairs = VecBuf<TypePair>{};
        let i: usize = 0;
        while (i < params.len()) : (i += 1) pairs.push(TypePair{ param: params.get(i), arg: arguments[i] });
        return _.resolved(_.instantiate(form_res.ty, _.mapperOf(pairs.slice())));
    }

    // ── SCC Alias Form Computation ──────────────────────────────────────────

    fn aliasForm(*_, alias: Sym): TypeResult {
        if (entry := _.alias_forms.get(alias)) {
            return switch (entry) { .Computed ans => ans, .InProgress => TypeResult.success(TYPE_UNKNOWN) };
        }
        return _.computeAliasForms(alias);
    }

    fn computeAliasForms(*_, requested: Sym): TypeResult {
        const refs = _.collectAliasReferences(requested);
        const scc = stronglyConnectedComponents(refs.aliases.len(), refs.edges.slice());
        let unstable = VecBuf<Sym>{};
        let ci: usize = 0;
        while (ci < scc.comp_starts.len()) : (ci += 1) {
            const start = scc.comp_starts.get(ci);
            const clen = scc.comp_lens.get(ci);
            let k: usize = 0;
            while (k < clen) : (k += 1) _.alias_forms.insert(refs.aliases.get(scc.comp_members.get(start + k)), .InProgress);
            let answers = VecBuf<TypeResult>{};
            let all_fn_of_key = true;
            k = 0;
            while (k < clen) : (k += 1) {
                const ans = _.computeAliasForm(refs.aliases.get(scc.comp_members.get(start + k)));
                if (!isFunctionOfKey(ans)) all_fn_of_key = false;
                answers.push(ans);
            }
            k = 0;
            while (k < clen) : (k += 1) _.alias_forms.insert(refs.aliases.get(scc.comp_members.get(start + k)), .Computed(answers.get(k)));
            if (!all_fn_of_key) {
                k = 0;
                while (k < clen) : (k += 1) unstable.push(refs.aliases.get(scc.comp_members.get(start + k)));
            }
        }
        let req_answer = TypeResult.failure(.Unresolved);
        if (entry := _.alias_forms.get(requested)) {
            switch (entry) { .Computed ans => { req_answer = ans; }, .InProgress => {} }
        }
        if (_.isCutShort()) { for (alias of refs.aliases.slice()) _.alias_forms.remove(alias); }
        else { for (alias of unstable.slice()) _.alias_forms.remove(alias); }
        return req_answer;
    }

    fn collectAliasReferences(*_, requested: Sym): AliasReferences {
        let refs = AliasReferences{};
        let index_of = KeyValMap<Sym, u32>{};
        refs.aliases.push(requested);
        index_of.insert(requested, 0);
        let cur: usize = 0;
        while (cur < refs.aliases.len()) : (cur += 1) {
            const targets = _.collectRebuiltAliases(refs.aliases.get(cur));
            for (target of targets.slice()) {
                if (_.alias_forms.containsKey(target)) continue;
                let idx: u32 = 0;
                if (existing := index_of.get(target)) { idx = existing; }
                else { idx = u32(refs.aliases.len()); refs.aliases.push(target); index_of.insert(target, idx); }
                refs.edges.push(AliasEdge{ from_idx: u32(cur), to_idx: idx });
            }
        }
        return move refs;
    }

    fn collectRebuiltAliases(*_, alias: Sym): VecBuf<Sym> {
        if (!_.isTransparentAlias(alias)) return VecBuf<Sym>{};
        const found = _.findTypeAlias(alias) orelse return VecBuf<Sym>{};
        let named = NamedTypes{};
        const one: [1]TypeNodeId = [ found.alias.ty ];
        _.collectTypesNamedIn(found.file, one[0..1], *named);
        let candidates = VecBuf<Sym>{};
        for (s of named.symbols.slice()) candidates.push(s);
        _.collectTypesOfAnnotations(*named);
        if (!_.hasUntrustedMention(named)) return VecBuf<Sym>{};
        let out = VecBuf<Sym>{};
        for (sym of candidates.slice()) { if (_.findTypeAlias(sym) != null) out.push(sym); }
        return move out;
    }

    fn computeAliasForm(*_, alias: Sym): TypeResult {
        if (_.isTransparentAlias(alias)) {
            if (found := _.findTypeAlias(alias)) return _.writtenForm(found.file, found.alias.ty);
        }
        const res = _.resolved(_.declaredType(alias));
        if (!res.ok) return res;
        return TypeResult.success(_.stripUndeclaredParts(res.ty));
    }

    // ── Stripping Undeclared Parts ──────────────────────────────────────────

    fn stripUndeclaredParts(*_, ty: TypeId): TypeId {
        let walk = StripWalk{};
        return _.stripWithin(ty, *walk);
    }

    fn stripWithin(*_, ty: TypeId, walk: *StripWalk): TypeId {
        if (stripped := walk.finished.get(ty)) return stripped;
        if (walk.pathContains(ty) || _.stack_low) return TYPE_UNKNOWN;
        walk.path.push(ty);
        const stripped = _.stripParts(ty, walk);
        * = walk.path.pop();
        walk.finished.insert(ty, stripped);
        return stripped;
    }

    fn stripAll(*_, types: []const TypeId, walk: *StripWalk): VecBuf<TypeId> {
        let out = VecBuf<TypeId>{};
        for (ty of types) out.push(_.stripWithin(ty, walk));
        return move out;
    }

    fn stripParts(*_, ty: TypeId, walk: *StripWalk): TypeId {
        return switch (_.typeData(ty)) {
            .Intrinsic intr => if (isUndeclaredIntrinsic(intr)) TYPE_UNKNOWN else ty,
            .EnumLit, .Enum, .TypeParam, .ThisParam, .Marker, .Synth, .ReverseMapped => ty,
            .Anon m => if (_.hasOnlyDeclaredArguments(m.mapper, walk)) ty else TYPE_UNKNOWN,
            .Fns m => if (_.hasOnlyDeclaredArguments(m.mapper, walk)) ty else TYPE_UNKNOWN,
            .Union parts => {
                const stripped = _.stripAll(parts, walk);
                return if (slicesEqualTypeId(stripped.slice(), parts)) ty else _.makeUnion(stripped.slice());
            },
            .Intersection parts => {
                const stripped = _.stripAll(parts, walk);
                return if (slicesEqualTypeId(stripped.slice(), parts)) ty else _.intersectForms(stripped.slice());
            },
            .Ref r => {
                if (_.hasUndeclaredShape(ty, r.target)) return TYPE_UNKNOWN;
                const args = _.typeArguments(ty);
                const stripped = _.stripAll(args, walk);
                if (slicesEqualTypeId(stripped.slice(), args)) return ty;
                if (_.isSymbolTrusted(r.target)) return TYPE_UNKNOWN;
                return _.createTypeReference(ty, stripped.slice());
            },
            .Tuple, .Other => TYPE_UNKNOWN,
        };
    }

    fn hasUndeclaredShape(ty: TypeId, target: Sym): bool {
        return _.isArray(ty) || _.isReferenceToGlobal(ty, ATOM_OBJECT, 0)
            || _.isReferenceToGlobal(ty, ATOM_FUNCTION, 0) || _.isBuiltinClass(target);
    }

    fn hasOnlyDeclaredArguments(*_, mapper: MapperId, walk: *StripWalk): bool {
        for (pair of _.mappingInDeclarationOrder(mapper)) {
            if (_.stripWithin(pair.arg, walk) != pair.arg) return false;
        }
        return true;
    }

    // ── Symbol & HIR Lookups ────────────────────────────────────────────────

    fn findReferencedSymbol(file: FileId, node: TypeNodeId, name: IdSpan): Sym? {
        const h = _.hir(file);
        if (usize(node) >= h.type_scopes.len) return null;
        return _.resolveTypeReferenceName(file, h.type_scopes[usize(node)], name);
    }

    fn findImportedSymbol(file: FileId, node: TypeNodeId): Sym? {
        const target = _.resolveImportType(file, node) orelse return null;
        return _.resolveSymbol(target);
    }

    fn findTypeAlias(symbol: Sym): FoundAlias? {
        if ((_.symbolFlags(symbol) & SYM_TYPE_ALIAS) == 0) return null;
        let found: FoundAlias? = null;
        for (entry of _.declsOf(symbol)) {
            switch (entry.decl) {
                .Alias a => {
                    if (found != null) return null;
                    const h = _.hir(entry.file);
                    if (usize(a) >= h.aliases.len) return null;
                    found = FoundAlias{ file: entry.file, alias: h.aliases[usize(a)] };
                },
                else => {},
            }
        }
        return found;
    }

    fn findFirstIdentifierSymbol(file: FileId, entity_name: ExprId): Sym? {
        const h = _.hir(file);
        let first = entity_name;
        while (usize(first) < h.exprs.len) {
            switch (h.exprs[usize(first)].kind) { .Dot obj => { first = obj; }, .Other => break }
        }
        return _.resolveEntityNameExpression(file, first, SYM_VALUE);
    }

    // ── Standalone Checker Hooks ────────────────────────────────────────────

    fn isFileTrusted(file: FileId): bool { * = file; return true; }
    fn isSymbolTrusted(sym: Sym): bool { * = sym; return true; }
    fn isObjectTypeTrusted(ty: TypeId): bool { * = ty; return true; }
    fn isTypeFunctionFile(file: FileId): bool { * = file; return false; }
    fn isDeclaredInTypeFunctionFiles(sym: Sym): bool { * = sym; return false; }
    fn isTransparentAlias(sym: Sym): bool { * = sym; return false; }
    fn isArray(ty: TypeId): bool { * = ty; return false; }
    fn isReferenceToGlobal(ty: TypeId, atom: Atom, arity: usize): bool { * = ty; * = atom; * = arity; return false; }
    fn isBuiltinClass(sym: Sym): bool { * = sym; return false; }
    fn isIntrinsicAlias(sym: Sym): bool { * = sym; return false; }
    fn canonical(sym: Sym): Sym { return sym; }
    fn symbolFlags(sym: Sym): u32 { * = sym; return 0; }
    fn onlyTypeParamListLen(sym: Sym): usize? { * = sym; return null; }
    fn typeArgumentMaxArity(sym: Sym): usize { * = sym; return 0; }
    fn typeAnnotationOfPat(file: FileId, pat: PatId): TypeNodeId { * = file; * = pat; return ID_NONE; }
    fn typeFromNode(file: FileId, node: TypeNodeId): TypeId { * = file; * = node; return TYPE_UNKNOWN; }
    fn resolved(ty: TypeId): TypeResult { return TypeResult.success(ty); }
    fn declaredType(sym: Sym): TypeId { * = sym; return TYPE_UNKNOWN; }
    fn makeUnion(forms: []const TypeId): TypeId { return if (forms.len > 0) forms[0] else TYPE_UNKNOWN; }
    fn makeIntersection(forms: []const TypeId): TypeId { return if (forms.len > 0) forms[0] else TYPE_UNKNOWN; }
    fn makeTuple(forms: []const TypeId, readonly_flag: bool): TypeId { * = readonly_flag; return if (forms.len > 0) forms[0] else TYPE_UNKNOWN; }
    fn createTypeReference(base: TypeId, args: []const TypeId): TypeId { * = args; return base; }
    fn typeReference(sym: Sym, args: []const TypeId): TypeId { * = sym; * = args; return TYPE_UNKNOWN; }
    fn mapperOf(pairs: []const TypePair): MapperId { * = pairs; return 0; }
    fn instantiate(form: TypeId, mapper: MapperId): TypeId { * = mapper; return form; }
    fn resolveTypeReferenceName(file: FileId, scope: u32, name: IdSpan): Sym? { * = file; * = scope; * = name; return null; }
    fn resolveImportType(file: FileId, node: TypeNodeId): Sym? { * = file; * = node; return null; }
    fn resolveSymbol(sym: Sym): Sym? { return sym; }
    fn resolveEntityNameExpression(file: FileId, expr: ExprId, flags: u32): Sym? { * = file; * = expr; * = flags; return null; }
    fn declsOf(sym: Sym): []const FileDecl { * = sym; const empty: [0]FileDecl = undefined; return empty[0..0]; }
    fn typeParamLists(sym: Sym): []const TypeParamListEntry { * = sym; const empty: [0]TypeParamListEntry = undefined; return empty[0..0]; }
    fn typeArguments(ty: TypeId): []const TypeId { * = ty; const empty: [0]TypeId = undefined; return empty[0..0]; }
    fn localTypeParamsOfSymbol(sym: Sym): []const TypeId { * = sym; const empty: [0]TypeId = undefined; return empty[0..0]; }
    fn outerTypeParamsOfSymbol(sym: Sym): []const TypeId { * = sym; const empty: [0]TypeId = undefined; return empty[0..0]; }
    fn mappingInDeclarationOrder(mapper: MapperId): []const TypePair { * = mapper; const empty: [0]TypePair = undefined; return empty[0..0]; }

    fn typesFromNodes(file: FileId, nodes: []const TypeNodeId): VecBuf<TypeId> {
        let out = VecBuf<TypeId>{};
        for (n of nodes) out.push(_.typeFromNode(file, n));
        return move out;
    }

    ~init() {
        _.written_forms.~init(); _.unwritten_forms.~init(); _.alias_mentions_cache.~init();
        _.alias_reads.~init(); _.reads_untrusted_cache.~init(); _.alias_scans.~init(); _.alias_forms.~init();
    }
}
