// Source: bun-v1.5.0 src/sema/check/aot/builtin_types/resolve.rs | Eco: standalone
//! Resolves builtin type classes, call signatures, claimants, subtypes, and static members.

pub type Atom = u32;
pub type FileId = u32;
pub type Sym = u32;
pub type SymbolId = u32;
pub type ScopeId = u32;
pub type FnId = u32;
pub type MemberId = u32;
pub type PatId = u32;
pub type ExprId = u32;
pub type TypeNodeId = u32;
pub type InterfaceId = u32;
pub type ClassId = u32;
pub type BuiltinValueIndex = u32;
pub type BuiltinClassKind = u16;

pub const SYM_TYPE: u32 = 1 << 0;
pub const SYM_VALUE: u32 = 1 << 1;
pub const SYM_NAMESPACE: u32 = 1 << 2;
pub const FLAG_AMBIENT: u32 = 1 << 0;
pub const FLAG_STATIC: u32 = 1 << 1;
pub const SYMBOL_NONE: SymbolId = 0xFFFF_FFFF;
pub const SCOPE_NONE: ScopeId = 0xFFFF_FFFF;
pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const TYPE_NODE_NONE: TypeNodeId = 0xFFFF_FFFF;

pub enum Denotation: u8 { Exact, View }
pub enum FileKind: u8 { Source, Declaration }
pub enum FnBodyKind: u8 { None, Block, Expr }
pub enum MemberKind: u8 { Property, Method, CallSignature, Other }

pub struct FunctionRef {
    file: FileId,
    function: FnId,
    fn eql(other: FunctionRef): bool { return _.file == other.file && _.function == other.function; }
}

pub struct BuiltinTypeClass { cls_kind: BuiltinClassKind, type_name: []const u8, denotation: Denotation }
pub struct BuiltinTypePath { module_name: ([]const u8)? = null, names: []const []const u8 = [], cls_kind: BuiltinClassKind = 0, type_name: []const u8 = "", denotation: Denotation = .Exact }
pub struct BuiltinValuePath { module_name: ([]const u8)? = null, names: []const []const u8 = [], value: BuiltinValueIndex = 0 }
pub union(enum) Claimants { None: void, Named: Atom, Any: void }
pub union(enum) FnOwner { Stmt: u32, Member: MemberId, None: void, Expr: ExprId, Type: TypeNodeId }
pub union(enum) Decl { Fn: FnId, Var: PatId, Class: ClassId, Interface: InterfaceId, Member: MemberId, Other: u32 }
pub struct FileDecl { file: FileId, decl: Decl }
pub union(enum) PatParent { Var: TypeNodeId, Other: void }
pub struct MemberInfo { kind: MemberKind = .Other, flags: u32 = 0, func: FnId = 0, ty: TypeNodeId = TYPE_NODE_NONE, prop_name: Atom? = null }
pub struct InterfaceInfo { symbol: SymbolId = SYMBOL_NONE, extends_nodes: []const TypeNodeId = [], members: []const MemberId = [] }
pub struct ClassInfo { symbol: SymbolId = SYMBOL_NONE, extends_expr: ExprId = EXPR_NONE, implements_nodes: []const TypeNodeId = [], members: []const MemberId = [] }
pub struct DotExpr { obj: ExprId, name: Atom }
pub union(enum) ExprKind { Dot: DotExpr, Ident: Atom, Other: void }
pub union(enum) DeclaredSignature { Function: FnId, Annotation: TypeNodeId, Unknown: void }
pub struct TypeClassEntry { sym: Sym, info: BuiltinTypeClass }
pub struct CallSigEntry { sig: FunctionRef, value: BuiltinValueIndex }
pub struct KnownExtendsEntry { sym: Sym, does_extend: bool }
pub struct EdgeEntry { subtype: Sym, base: Sym }

pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn grow(*_) {
        const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, item: T) {
        if (_.len_val == _.cap_val) _.grow();
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    fn pop(*_): T? { if (_.len_val == 0) return null; _.len_val -= 1; return unsafe { _.ptr.?[_.len_val] }; }
    fn reverse(*_) {
        if (_.ptr != null) {
            let lo: usize = 0; let hi = _.len_val;
            while (lo + 1 < hi) { hi -= 1; unsafe { let p = _.ptr.?; const t = p[lo]; p[lo] = p[hi]; p[hi] = t; } lo += 1; }
        }
    }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

fn u32ListContains(list: List<u32>, val: u32): bool {
    for (v of list.slice()) { if (v == val) return true; }
    return false;
}

fn u32ListInsertUnique(list: *List<u32>, val: u32): bool {
    if (u32ListContains(list.*, val)) return false;
    list.push(val);
    return true;
}

pub struct TypeClassMap {
    items: List<TypeClassEntry> = List<TypeClassEntry>{},

    fn findIdx(sym: Sym): usize? {
        let i: usize = 0;
        for (e of _.items.slice()) { if (e.sym == sym) return i; i += 1; }
        return null;
    }
    fn contains(sym: Sym): bool { return _.findIdx(sym) != null; }
    fn insertIfAbsent(*_, sym: Sym, info: BuiltinTypeClass) {
        if (!_.contains(sym)) _.items.push(TypeClassEntry{ sym: sym, info: info });
    }
    fn degradeToView(*_, sym: Sym) {
        if (idx := _.findIdx(sym)) unsafe { let p = _.items.ptr.?; p[idx].info.denotation = .View; }
    }
    fn hasAnyExact(): bool {
        for (e of _.items.slice()) { if (e.info.denotation == .Exact) return true; }
        return false;
    }
    ~init() { _.items.~init(); }
}

pub struct CallSigMap {
    items: List<CallSigEntry> = List<CallSigEntry>{},

    fn get(sig: FunctionRef): BuiltinValueIndex? {
        for (e of _.items.slice()) { if (e.sig.eql(sig)) return e.value; }
        return null;
    }
    fn insertIfAbsent(*_, sig: FunctionRef, value: BuiltinValueIndex) {
        if (_.get(sig) == null) _.items.push(CallSigEntry{ sig: sig, value: value });
    }
    ~init() { _.items.~init(); }
}

pub struct HeritageEdges {
    unknown_subtype_bases: List<u32> = List<u32>{},
    edges: List<EdgeEntry> = List<EdgeEntry>{},

    fn add(*_, classes: TypeClassMap, subtype: Sym, base: Sym) {
        if (!classes.contains(base)) return;
        if (classes.contains(subtype)) _.edges.push(EdgeEntry{ subtype: subtype, base: base });
        else _.unknown_subtype_bases.push(base);
    }
    ~init() { _.unknown_subtype_bases.~init(); _.edges.~init(); }
}

pub struct KnownExtendsMap {
    items: List<KnownExtendsEntry> = List<KnownExtendsEntry>{},

    fn get(sym: Sym): bool? {
        for (e of _.items.slice()) { if (e.sym == sym) return e.does_extend; }
        return null;
    }
    fn insert(*_, sym: Sym, does_extend: bool) {
        if (_.items.ptr != null) {
            let i: usize = 0;
            while (i < _.items.len_val) : (i += 1) {
                if (unsafe { _.items.ptr.?[i].sym } == sym) {
                    unsafe { let p = _.items.ptr.?; p[i].does_extend = does_extend; }
                    return;
                }
            }
        }
        _.items.push(KnownExtendsEntry{ sym: sym, does_extend: does_extend });
    }
    ~init() { _.items.~init(); }
}

pub struct StaticMemberEntry { name: Atom, classes: List<Sym> = List<Sym>{}, ~init() { _.classes.~init(); } }

pub struct StaticMembersMap {
    items: List<StaticMemberEntry> = List<StaticMemberEntry>{},
    fn pushClass(*_, name: Atom, sym: Sym) {
        if (_.items.ptr != null) {
            let i: usize = 0;
            while (i < _.items.len_val) : (i += 1) {
                if (unsafe { _.items.ptr.?[i].name } == name) {
                    unsafe { let p = _.items.ptr.?; * = u32ListInsertUnique(*p[i].classes, sym); }
                    return;
                }
            }
        }
        if (_.items.len_val == _.items.cap_val) _.items.grow();
        unsafe { let p = _.items.ptr.?; p[_.items.len_val] = StaticMemberEntry{ name: name }; p[_.items.len_val].classes.push(sym); _.items.len_val += 1; }
    }
    ~init() {
        if (_.items.ptr != null) { let i: usize = 0; while (i < _.items.len_val) : (i += 1) unsafe { let p = _.items.ptr.?; p[i].~init(); } }
        _.items.~init();
    }
}

pub struct MethodsOfName { name: Atom, paths: List<u32> = List<u32>{}, initialized: bool = false, signatures: CallSigMap = CallSigMap{}, ~init() { _.paths.~init(); _.signatures.~init(); } }

pub struct MethodsByName {
    items: List<MethodsOfName> = List<MethodsOfName>{},
    static fn group(files: FilesView, values: []const BuiltinValuePath): MethodsByName {
        let out = MethodsByName{};
        let idx: u32 = 0;
        for (path of values) {
            if (path.names.len > 0) {
                if (atom := files.vt.lookup_atom_fn(files.ctx, path.names[path.names.len - 1])) out.pushPath(atom, idx);
            }
            idx += 1;
        }
        return out;
    }
    fn pushPath(*_, name: Atom, idx: u32) {
        if (_.items.ptr != null) {
            let i: usize = 0;
            while (i < _.items.len_val) : (i += 1) {
                if (unsafe { _.items.ptr.?[i].name } == name) { unsafe { let p = _.items.ptr.?; p[i].paths.push(idx); } return; }
            }
        }
        if (_.items.len_val == _.items.cap_val) _.items.grow();
        unsafe { let p = _.items.ptr.?; p[_.items.len_val] = MethodsOfName{ name: name }; p[_.items.len_val].paths.push(idx); _.items.len_val += 1; }
    }
    pub fn valueOf(*_, files: FilesView, values: []const BuiltinValuePath, name: Atom, signature: FunctionRef): BuiltinValueIndex? {
        if (_.items.ptr != null) {
            let i: usize = 0;
            while (i < _.items.len_val) : (i += 1) {
                if (unsafe { _.items.ptr.?[i].name } == name) {
                    if (unsafe { !_.items.ptr.?[i].initialized }) {
                        for (pid of unsafe { _.items.ptr.?[i].paths.slice() }) {
                            const vp = values[@as(usize, @intCast(pid))];
                            if (val_sym := findSymbol(files, vp.module_name, vp.names, SYM_VALUE)) {
                                if (!hasRuntimeDeclaration(files, val_sym)) {
                                    const sigs = collectValueSignatures(files, val_sym);
                                    for (s of sigs.slice()) unsafe { let p = _.items.ptr.?; p[i].signatures.insertIfAbsent(s, vp.value); }
                                }
                            }
                        }
                        unsafe { let p = _.items.ptr.?; p[i].initialized = true; }
                    }
                    return unsafe { _.items.ptr.?[i].signatures.get(signature) };
                }
            }
        }
        return null;
    }
    ~init() {
        if (_.items.ptr != null) { let i: usize = 0; while (i < _.items.len_val) : (i += 1) unsafe { let p = _.items.ptr.?; p[i].~init(); } }
        _.items.~init();
    }
}

pub type OptAtom = Atom?;
pub type OptSym = Sym?;
pub type OptScopeId = ScopeId?;
pub type OptFileDecl = FileDecl?;

pub struct FilesVTable {
    lookup_atom_fn: *const fn (*!?, []const u8) OptAtom,
    try_find_ambient_mod_fn: *const fn (*!?, Atom) OptSym,
    global_fn: *const fn (*!?, Atom, u32) OptSym,
    namespace_member_fn: *const fn (*!?, Sym, Atom) OptSym,
    member_fn: *const fn (*!?, Sym, Atom) OptSym,
    resolve_alias_as_fn: *const fn (*!?, Sym, u32) OptSym,
    canonical_fn: *const fn (*!?, Sym) Sym,
    flags_fn: *const fn (*!?, Sym) u32,
    decls_of_fn: *const fn (*!?, Sym) []const FileDecl,
    value_decl_fn: *const fn (*!?, Sym) OptFileDecl,
    file_kind_fn: *const fn (*!?, FileId) FileKind,
    is_lib_fn: *const fn (*!?, FileId) bool,
    modifier_flags_fn: *const fn (*!?, FileId, Decl) u32,
    fn_body_fn: *const fn (*!?, FileId, FnId) FnBodyKind,
    fn_owner_fn: *const fn (*!?, FileId, FnId) FnOwner,
    member_info_fn: *const fn (*!?, FileId, MemberId) MemberInfo,
    member_symbol_name_fn: *const fn (*!?, FileId, MemberId) OptAtom,
    interfaces_fn: *const fn (*!?, FileId) []const InterfaceInfo,
    classes_fn: *const fn (*!?, FileId) []const ClassInfo,
    interface_info_fn: *const fn (*!?, FileId, InterfaceId) InterfaceInfo,
    sym_of_fn: *const fn (*!?, FileId, SymbolId) Sym,
    type_ref_names_fn: *const fn (*!?, FileId, TypeNodeId) []const Atom,
    type_scope_fn: *const fn (*!?, FileId, TypeNodeId) ScopeId,
    expr_scope_fn: *const fn (*!?, FileId, ExprId) OptScopeId,
    is_entity_name_expr_fn: *const fn (*!?, FileId, ExprId) bool,
    expr_kind_fn: *const fn (*!?, FileId, ExprId) ExprKind,
    resolve_entity_fn: *const fn (*!?, FileId, ScopeId, []const Atom, u32) OptSym,
    pat_parent_fn: *const fn (*!?, FileId, PatId) PatParent,
}

pub struct FilesView { ctx: *!? = null, order: []const FileId = [], vt: FilesVTable }

pub fn resolveTypeClasses(files: FilesView, types: []const BuiltinTypePath): TypeClassMap {
    let classes = TypeClassMap{};
    for (path of types) {
        const sym_opt = findSymbol(files, path.module_name, path.names, SYM_TYPE);
        if (sym_opt == null) continue;
        const sym = sym_opt.?;
        if (hasRuntimeDeclaration(files, sym)) continue;
        classes.insertIfAbsent(sym, BuiltinTypeClass{ cls_kind: path.cls_kind, type_name: path.type_name, denotation: path.denotation });
    }
    degradeTypesWithUnknownSubtypes(files, *classes);
    return classes;
}

pub fn collectCallSignatures(files: FilesView, values: []const BuiltinValuePath): CallSigMap {
    let sigs = CallSigMap{};
    for (path of values) {
        const val_opt = findSymbol(files, path.module_name, path.names, SYM_VALUE);
        if (val_opt == null) continue;
        const val = val_opt.?;
        if (hasRuntimeDeclaration(files, val)) continue;
        const found = collectValueSignatures(files, val);
        for (sig of found.slice()) sigs.insertIfAbsent(sig, path.value);
    }
    return sigs;
}

pub fn findClaimants(files: FilesView, signature: FunctionRef): Claimants {
    switch (files.vt.fn_owner_fn(files.ctx, signature.file, signature.function)) {
        .Stmt _ => {
            if (isRuntimeDeclaration(files, signature.file, Decl{ Fn: signature.function })) return Claimants{ None: {} };
            return Claimants{ Any: {} };
        },
        .Member m => switch (files.vt.member_info_fn(files.ctx, signature.file, m).kind) {
            .CallSignature => return Claimants{ Any: {} },
            .Method => {
                if (name := files.vt.member_symbol_name_fn(files.ctx, signature.file, m)) return Claimants{ Named: name };
                return Claimants{ None: {} };
            },
            else => return Claimants{ None: {} },
        },
        else => return Claimants{ None: {} },
    }
}

fn findSymbol(files: FilesView, module_name: ([]const u8)?, names: []const []const u8, meaning: u32): Sym? {
    if (names.len == 0) return null;
    const last = names[names.len - 1];
    let holder: Sym? = null;
    if (m := module_name) {
        const spec_opt = files.vt.lookup_atom_fn(files.ctx, m);
        if (spec_opt == null) return null;
        const mod_opt = files.vt.try_find_ambient_mod_fn(files.ctx, spec_opt.?);
        if (mod_opt == null) return null;
        holder = mod_opt.?;
    }
    let i: usize = 0;
    while (i + 1 < names.len) : (i += 1) {
        const next_opt = findMember(files, holder, names[i], meaning | SYM_NAMESPACE);
        if (next_opt == null) return null;
        holder = next_opt.?;
    }
    return findMember(files, holder, last, meaning);
}

fn findMember(files: FilesView, holder: Sym?, name: []const u8, meaning: u32): Sym? {
    const atom_opt = files.vt.lookup_atom_fn(files.ctx, name);
    if (atom_opt == null) return null;
    const atom = atom_opt.?;
    let raw_opt: Sym? = null;
    if (h := holder) {
        raw_opt = files.vt.namespace_member_fn(files.ctx, h, atom);
        if (raw_opt == null) {
            if (ann := findAnnotatedTypeSymbol(files, h)) raw_opt = files.vt.member_fn(files.ctx, ann, atom);
        }
    } else {
        raw_opt = files.vt.global_fn(files.ctx, atom, meaning);
    }
    if (raw_opt == null) return null;
    const resolved_opt = files.vt.resolve_alias_as_fn(files.ctx, raw_opt.?, meaning);
    if (resolved_opt == null) return null;
    const member = files.vt.canonical_fn(files.ctx, resolved_opt.?);
    if ((files.vt.flags_fn(files.ctx, member) & meaning) != 0) return member;
    return null;
}

fn hasRuntimeDeclaration(files: FilesView, sym: Sym): bool {
    for (entry of files.vt.decls_of_fn(files.ctx, sym)) {
        if (isRuntimeDeclaration(files, entry.file, entry.decl)) return true;
    }
    return false;
}

fn isRuntimeDeclaration(files: FilesView, file: FileId, decl: Decl): bool {
    if (files.vt.file_kind_fn(files.ctx, file) == .Declaration) return false;
    return switch (decl) {
        .Class _, .Var _ => (files.vt.modifier_flags_fn(files.ctx, file, decl) & FLAG_AMBIENT) == 0,
        .Fn func => files.vt.fn_body_fn(files.ctx, file, func) != .None,
        else => false,
    };
}

fn describesValuesOutsideTable(files: FilesView, file: FileId): bool {
    return files.vt.file_kind_fn(files.ctx, file) == .Declaration && !files.vt.is_lib_fn(files.ctx, file);
}

fn degradeTypesWithUnknownSubtypes(files: FilesView, classes: *TypeClassMap) {
    if (!classes.hasAnyExact()) return;
    let edges = HeritageEdges{};
    for (file of files.order) {
        if (describesValuesOutsideTable(files, file)) collectHeritageEdges(files, file, classes.*, *edges);
    }
    let visited = List<u32>{};
    while (sym := edges.unknown_subtype_bases.pop()) {
        if (!u32ListInsertUnique(*visited, sym)) continue;
        classes.degradeToView(sym);
        for (e of edges.edges.slice()) {
            if (e.subtype == sym) edges.unknown_subtype_bases.push(e.base);
        }
    }
}

fn collectHeritageEdges(files: FilesView, file: FileId, classes: TypeClassMap, edges: *HeritageEdges) {
    for (iface of files.vt.interfaces_fn(files.ctx, file)) {
        if (iface.symbol == SYMBOL_NONE) continue;
        const sub = files.vt.sym_of_fn(files.ctx, file, iface.symbol);
        for (node of iface.extends_nodes) {
            if (base := findReferencedTypeSymbol(files, file, node)) edges.add(classes, sub, base);
        }
    }
    for (cls of files.vt.classes_fn(files.ctx, file)) {
        if (cls.symbol == SYMBOL_NONE) continue;
        const sub = files.vt.sym_of_fn(files.ctx, file, cls.symbol);
        if (base := findExtendedTypeSymbol(files, file, cls.extends_expr)) edges.add(classes, sub, base);
        for (node of cls.implements_nodes) {
            if (base := findReferencedTypeSymbol(files, file, node)) edges.add(classes, sub, base);
        }
    }
}

fn extendsBuiltinType(files: FilesView, classes: TypeClassMap, sym: Sym, known: *KnownExtendsMap): bool {
    if (classes.contains(sym)) return true;
    if (ext := known.get(sym)) return ext;
    known.insert(sym, false);
    let ext = false;
    for (entry of files.vt.decls_of_fn(files.ctx, sym)) {
        switch (entry.decl) {
            .Interface iface_id => {
                const iface = files.vt.interface_info_fn(files.ctx, entry.file, iface_id);
                for (node of iface.extends_nodes) {
                    if (base := findReferencedTypeSymbol(files, entry.file, node)) {
                        if (extendsBuiltinType(files, classes, base, known)) ext = true;
                    }
                }
            },
            else => {},
        }
    }
    known.insert(sym, ext);
    return ext;
}

pub fn collectProgramSubtypes(files: FilesView, classes: TypeClassMap): List<u32> {
    let known = KnownExtendsMap{};
    let listed = List<u32>{};
    let subtypes = List<u32>{};
    for (file of files.order) {
        if (files.vt.file_kind_fn(files.ctx, file) == .Declaration) continue;
        for (iface of files.vt.interfaces_fn(files.ctx, file)) {
            if (iface.symbol == SYMBOL_NONE) continue;
            const sym = files.vt.canonical_fn(files.ctx, files.vt.sym_of_fn(files.ctx, file, iface.symbol));
            if (!classes.contains(sym) && extendsBuiltinType(files, classes, sym, *known) && u32ListInsertUnique(*listed, sym)) {
                subtypes.push(sym);
            }
        }
    }
    return subtypes;
}

pub fn collectStaticMembers(files: FilesView): StaticMembersMap {
    let out = StaticMembersMap{};
    for (file of files.order) {
        if (files.vt.file_kind_fn(files.ctx, file) == .Declaration) continue;
        for (cls of files.vt.classes_fn(files.ctx, file)) {
            if (cls.symbol == SYMBOL_NONE) continue;
            const sym = files.vt.canonical_fn(files.ctx, files.vt.sym_of_fn(files.ctx, file, cls.symbol));
            for (m of cls.members) {
                const info = files.vt.member_info_fn(files.ctx, file, m);
                if ((info.flags & FLAG_STATIC) != 0) {
                    if (name := info.prop_name) out.pushClass(name, sym);
                }
            }
        }
    }
    return out;
}

pub fn canListDeclarationsOf(files: FilesView, file: FileId): bool {
    if (files.vt.file_kind_fn(files.ctx, file) == .Declaration) return false;
    for (iface of files.vt.interfaces_fn(files.ctx, file)) { if (iface.extends_nodes.len > 0) return true; }
    for (cls of files.vt.classes_fn(files.ctx, file)) {
        for (m of cls.members) {
            const info = files.vt.member_info_fn(files.ctx, file, m);
            if ((info.flags & FLAG_STATIC) != 0 && info.prop_name != null) return true;
        }
    }
    return false;
}

fn findReferencedTypeSymbol(files: FilesView, file: FileId, node: TypeNodeId): Sym? {
    const names = files.vt.type_ref_names_fn(files.ctx, file, node);
    if (names.len == 0) return null;
    return resolveTypeName(files, file, files.vt.type_scope_fn(files.ctx, file, node), names);
}

fn findExtendedTypeSymbol(files: FilesView, file: FileId, extends_expr: ExprId): Sym? {
    if (extends_expr == EXPR_NONE) return null;
    const names_opt = collectEntityName(files, file, extends_expr);
    if (names_opt == null) return null;
    const scope_opt = files.vt.expr_scope_fn(files.ctx, file, extends_expr);
    if (scope_opt == null) return null;
    return resolveTypeName(files, file, scope_opt.?, names_opt.?.slice());
}

fn collectEntityName(files: FilesView, file: FileId, expr: ExprId): List<u32>? {
    if (!files.vt.is_entity_name_expr_fn(files.ctx, file, expr)) return null;
    let names = List<u32>{};
    let obj = expr;
    while (true) {
        switch (files.vt.expr_kind_fn(files.ctx, file, obj)) {
            .Dot d => { names.push(d.name); obj = d.obj; },
            .Ident root => { names.push(root); break; },
            .Other => return null,
        }
    }
    names.reverse();
    return names;
}

fn resolveTypeName(files: FilesView, file: FileId, scope: ScopeId, names: []const Atom): Sym? {
    if (scope == SCOPE_NONE) return null;
    const named_opt = files.vt.resolve_entity_fn(files.ctx, file, scope, names, SYM_TYPE);
    if (named_opt == null) return null;
    const res_opt = files.vt.resolve_alias_as_fn(files.ctx, named_opt.?, SYM_TYPE);
    if (res_opt == null) return null;
    return files.vt.canonical_fn(files.ctx, res_opt.?);
}

fn findDeclaredSignature(files: FilesView, file: FileId, decl: Decl): DeclaredSignature {
    let ann: TypeNodeId = TYPE_NODE_NONE;
    switch (decl) {
        .Fn func => return DeclaredSignature{ Function: func },
        .Var pat => switch (files.vt.pat_parent_fn(files.ctx, file, pat)) {
            .Var ty => { ann = ty; },
            .Other => return DeclaredSignature{ Unknown: {} },
        },
        .Member m => {
            const info = files.vt.member_info_fn(files.ctx, file, m);
            switch (info.kind) {
                .Method => return DeclaredSignature{ Function: info.func },
                .Property => { ann = info.ty; },
                else => return DeclaredSignature{ Unknown: {} },
            }
        },
        else => return DeclaredSignature{ Unknown: {} },
    }
    if (ann != TYPE_NODE_NONE) return DeclaredSignature{ Annotation: ann };
    return DeclaredSignature{ Unknown: {} };
}

fn findAnnotatedTypeSymbol(files: FilesView, value: Sym): Sym? {
    const entry_opt = files.vt.value_decl_fn(files.ctx, value);
    if (entry_opt == null) return null;
    const entry = entry_opt.?;
    return switch (findDeclaredSignature(files, entry.file, entry.decl)) {
        .Annotation node => findReferencedTypeSymbol(files, entry.file, node),
        else => null,
    };
}

fn collectValueSignatures(files: FilesView, value: Sym): List<FunctionRef> {
    let signatures = List<FunctionRef>{};
    for (entry of files.vt.decls_of_fn(files.ctx, value)) {
        switch (findDeclaredSignature(files, entry.file, entry.decl)) {
            .Function func => signatures.push(FunctionRef{ file: entry.file, function: func }),
            else => {},
        }
    }
    const decl_type_opt = findAnnotatedTypeSymbol(files, value);
    if (decl_type_opt == null) return signatures;
    for (entry of files.vt.decls_of_fn(files.ctx, decl_type_opt.?)) {
        switch (entry.decl) {
            .Interface iface_id => {
                const iface = files.vt.interface_info_fn(files.ctx, entry.file, iface_id);
                for (m of iface.members) {
                    const info = files.vt.member_info_fn(files.ctx, entry.file, m);
                    if (info.kind == .CallSignature) signatures.push(FunctionRef{ file: entry.file, function: info.func });
                }
            },
            else => {},
        }
    }
    return signatures;
}
