// Source: bun-v1.5.0 src/sema/check/aot/prototype_links.rs | Eco: standalone
//! Prototype-chain link collection, EndFinder resolution, and per-file AOT prototype link tables.

pub type FileId = u32; pub type FnId = u32; pub type ClassId = u32; pub type ExprId = u32;
pub type PropId = u32; pub type ParamId = u32; pub type PatId = u32; pub type SymbolId = u32;
pub type Atom = u32;

pub const ID_NONE: u32 = 0xFFFF_FFFF; pub const ATOM_NONE: Atom = 0;
pub const ATOM_PROTOTYPE: Atom = 1; pub const ATOM_PROTO: Atom = 2;
pub const ATOM_CALL: Atom = 3; pub const ATOM_APPLY: Atom = 4;
pub const FLAG_REST: u32 = 1 << 0;

pub struct List<T> {
    ptr: ([*]T)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) need else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, val: T) { _.ensureCap(_.len_val + 1); unsafe { _.ptr.?[_.len_val] = val; } _.len_val += 1; }
    fn appendSlice(*_, s: []const T) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe { let p = _.ptr.?; let i: usize = 0; while (i < s.len) : (i += 1) p[_.len_val + i] = s[i]; }
        _.len_val += s.len;
    }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined; return empty[0..0];
    }
    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined; return empty[0..0];
    }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct SetPrototypeOp { object: u32 = 0, parent: u32 = 0 }
pub struct CreateObjectOp { parent: u32 = 0 }
pub struct LinkClassesOp { child_arg: u32 = 0, parent: u32 = 0 }
pub struct CopyPropertiesOp { target: u32 = 0 }
pub struct CallFunctionOp { receiver: u32 = 0 }
pub struct DefinePropertyOp { object: u32 = 0, key: u32 = 0, descriptor: u32 = 0 }
pub struct DefinePropertiesOp { object: u32 = 0, descriptors: u32 = 0 }
pub struct DefineFieldOp { object: u32 = 0, key: u32 = 0, value: u32 = 0 }

pub union(enum) PrototypeOperation {
    SetPrototype: SetPrototypeOp, CreateObject: CreateObjectOp, LinkClasses: LinkClassesOp,
    CopyProperties: CopyPropertiesOp, CallFunction: CallFunctionOp,
    DefineProperty: DefinePropertyOp, DefineProperties: DefinePropertiesOp,
    /// `__publicField(this, "name", value)`: defines a field that the object has and stores one that it lacks.
    DefineField: DefineFieldOp,
}

pub struct ClassRef {
    file: FileId = 0, class_id: ClassId = 0,
    fn eql(other: ClassRef): bool { return _.file == other.file && _.class_id == other.class_id; }
}
pub struct FunctionRef {
    file: FileId = 0, function: FnId = 0,
    fn eql(other: FunctionRef): bool { return _.file == other.file && _.function == other.function; }
}
pub union(enum) ClassDeclaration {
    ClassRefVal: ClassRef, FunctionRefVal: FunctionRef,
    fn eql(other: ClassDeclaration): bool {
        return switch (_) {
            .ClassRefVal a => switch (other) { .ClassRefVal b => a.eql(b), else => false },
            .FunctionRefVal a => switch (other) { .FunctionRefVal b => a.eql(b), else => false },
        };
    }
}
pub union(enum) ClassParent { Declared: ClassDeclaration, Library: ClassDeclaration }
pub union(enum) NamedValue { ClassVal: ClassRef, FunctionVal: FunctionRef, PrototypeOp: PrototypeOperation }
pub struct ParamLinkEnd { function: FnId = 0, index: u32 = 0 }

pub union(enum) LinkEnd {
    Declaration: ClassDeclaration, LibraryDeclaration: ClassDeclaration, Parameter: ParamLinkEnd, Value,
    fn asParent(): ClassParent? {
        return switch (_) {
            .Declaration d => .Declared(d), .LibraryDeclaration d => .Library(d),
            .Parameter => null, .Value => null,
        };
    }
    fn eql(other: LinkEnd): bool {
        return switch (_) {
            .Declaration a => switch (other) { .Declaration b => a.eql(b), else => false },
            .LibraryDeclaration a => switch (other) { .LibraryDeclaration b => a.eql(b), else => false },
            .Parameter a => switch (other) { .Parameter b => a.function == b.function && a.index == b.index, else => false },
            .Value => switch (other) { .Value => true, else => false },
        };
    }
}

pub union(enum) LinkParent {
    Named: LinkEnd, Unknown, PlainLiteral,
    fn named(): LinkEnd? { return switch (_) { .Named end => end, else => null }; }
    static fn fromOpt(end: LinkEnd?): LinkParent { if (e := end) return .Named(e); return .Unknown; }
    fn eql(other: LinkParent): bool {
        return switch (_) {
            .Named a => switch (other) { .Named b => a.eql(b), else => false },
            .Unknown => switch (other) { .Unknown => true, else => false },
            .PlainLiteral => switch (other) { .PlainLiteral => true, else => false },
        };
    }
}

pub struct PrototypeLink {
    child_end: LinkEnd = .Value, parent: LinkParent = .Unknown,
    fn eql(other: PrototypeLink): bool { return _.child_end.eql(other.child_end) && _.parent.eql(other.parent); }
}

pub struct FunctionCall { call: ExprId = ID_NONE, callee: FunctionRef = FunctionRef{} }
pub struct FnLinkEntry { fn_id: FnId = 0, link: PrototypeLink = PrototypeLink{} }
pub struct FnCallEntry { fn_id: FnId = 0, call: FunctionCall = FunctionCall{} }
pub struct FnFnEntry { callee: FnId = 0, caller: FnId = 0 }
pub struct AtomFnEntry { name: Atom = 0, caller: FnId = 0 }
pub struct FnExprEntry { fn_id: FnId = 0, expr: ExprId = ID_NONE }
pub struct FollowedLinksEntry { fn_id: FnId = 0, start: usize = 0, end: usize = 0 }

pub struct PrototypeLinks {
    links_of_declarations: List<PrototypeLink> = List<PrototypeLink>{},
    links_of_parameters: List<FnLinkEntry> = List<FnLinkEntry>{},
    calls_list: List<FunctionCall> = List<FunctionCall>{},
    calls_passing_parameters: List<FnCallEntry> = List<FnCallEntry>{},
    calls_passing_this: List<FnCallEntry> = List<FnCallEntry>{},
    receivers_passed: List<FnFnEntry> = List<FnFnEntry>{},
    receivers_passed_by_name: List<AtomFnEntry> = List<AtomFnEntry>{},
    copied_literals: List<FnExprEntry> = List<FnExprEntry>{},
    functions_sharing_prototype_objects: List<FnId> = List<FnId>{},
    followed_pool: List<PrototypeLink> = List<PrototypeLink>{},
    followed_index: List<FollowedLinksEntry> = List<FollowedLinksEntry>{},

    fn linksOfDeclarations(): []const PrototypeLink { return _.links_of_declarations.slice(); }
    fn linksOfParametersOf(function: FnId): []const FnLinkEntry {
        const entries = _.links_of_parameters.slice();
        if (entries.len == 0) return entries;
        let lo: usize = 0; let hi = entries.len;
        while (lo < hi) { const mid = lo + (hi - lo) / 2; if (entries[mid].fn_id < function) lo = mid + 1 else hi = mid; }
        let len_n: usize = 0;
        while (lo + len_n < entries.len && entries[lo + len_n].fn_id == function) : (len_n += 1) {}
        return entries[lo..lo + len_n];
    }
    fn calls(): []const FunctionCall { return _.calls_list.slice(); }
    fn callsPassingParametersOf(function: FnId): []const FnCallEntry { return sliceFnCallEntries(_.calls_passing_parameters.slice(), function); }
    fn linksOfParametersFollowedOf(function: FnId): ([]const PrototypeLink)? {
        for (entry of _.followed_index.slice()) { if (entry.fn_id == function) return _.followed_pool.slice()[entry.start..entry.end]; }
        return null;
    }
    fn keepLinksOfParametersFollowed(*_, function: FnId, links: []const PrototypeLink) {
        for (entry of _.followed_index.slice()) { if (entry.fn_id == function) return; }
        const start = _.followed_pool.len_val;
        _.followed_pool.appendSlice(links);
        _.followed_index.push(FollowedLinksEntry{ fn_id: function, start: start, end: _.followed_pool.len_val });
    }
    fn clearLinksFollowed(*_) { _.followed_pool.clear(); _.followed_index.clear(); }
    fn allCallsPassingParameters(): []const FnCallEntry { return _.calls_passing_parameters.slice(); }
    fn callsPassingThisOf(function: FnId): []const FnCallEntry { return sliceFnCallEntries(_.calls_passing_this.slice(), function); }
    fn receiversPassedTo(function: FnId): []const FnFnEntry {
        const entries = _.receivers_passed.slice();
        if (entries.len == 0) return entries;
        let lo: usize = 0; let hi = entries.len;
        while (lo < hi) { const mid = lo + (hi - lo) / 2; if (entries[mid].callee < function) lo = mid + 1 else hi = mid; }
        let len_n: usize = 0;
        while (lo + len_n < entries.len && entries[lo + len_n].callee == function) : (len_n += 1) {}
        return entries[lo..lo + len_n];
    }
    fn receiversPassedByName(name: Atom): []const AtomFnEntry {
        const passed = _.receivers_passed_by_name.slice();
        let lo: usize = 0; let hi = passed.len;
        while (lo < hi) { const mid = lo + (hi - lo) / 2; if (passed[mid].name < name) lo = mid + 1 else hi = mid; }
        let len_n: usize = 0;
        while (lo + len_n < passed.len && passed[lo + len_n].name == name) : (len_n += 1) {}
        return passed[lo..lo + len_n];
    }
    fn sharesPrototypeObject(function: FnId): bool {
        const s = _.functions_sharing_prototype_objects.slice();
        let lo: usize = 0; let hi = s.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (s[mid] < function) lo = mid + 1 else if (s[mid] > function) hi = mid else return true;
        }
        return false;
    }
    fn copiedLiteralsOf(function: FnId): []const FnExprEntry {
        const entries = _.copied_literals.slice();
        if (entries.len == 0) return entries;
        let lo: usize = 0; let hi = entries.len;
        while (lo < hi) { const mid = lo + (hi - lo) / 2; if (entries[mid].fn_id < function) lo = mid + 1 else hi = mid; }
        let len_n: usize = 0;
        while (lo + len_n < entries.len && entries[lo + len_n].fn_id == function) : (len_n += 1) {}
        return entries[lo..lo + len_n];
    }
    ~init() {}
}

fn sliceFnCallEntries(entries: []const FnCallEntry, function: FnId): []const FnCallEntry {
    if (entries.len == 0) return entries;
    let lo: usize = 0; let hi = entries.len;
    while (lo < hi) { const mid = lo + (hi - lo) / 2; if (entries[mid].fn_id < function) lo = mid + 1 else hi = mid; }
    let len_n: usize = 0;
    while (lo + len_n < entries.len && entries[lo + len_n].fn_id == function) : (len_n += 1) {}
    return entries[lo..lo + len_n];
}

pub enum BinOp: u8 { And, Comma, EqEq, EqEqEq, NotEq, NotEqEq, Other }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method }
pub enum BindingKind: u8 { Parameter, Var, Function, ClassDecl, Other }
pub enum PatKind: u8 { Ident, Other }

pub struct IdRange { start: u32 = 0, len_val: u32 = 0 }
pub struct Branches { yes: ExprId = ID_NONE, no: ExprId = ID_NONE }
pub struct CallSite { callee: ExprId = ID_NONE, args: IdRange = IdRange{} }
pub struct DotData { obj: ExprId = ID_NONE, name: Atom = ATOM_NONE }
pub struct BinaryData { op: BinOp = .Other, left: ExprId = ID_NONE, right: ExprId = ID_NONE }
pub struct AssignData { has_op: bool = false, target: ExprId = ID_NONE, value: ExprId = ID_NONE }
pub struct CondData { test_expr: ExprId = ID_NONE, branches: u32 = 0 }

pub union(enum) ExprKind {
    Ident: Atom, This, Null, True, False, Number, String, BigInt, Template, Regex, Array,
    Object: IdRange, Dot: DotData, Binary: BinaryData, Assign: AssignData, Cond: CondData,
    Call: u32, New: u32, Spread: ExprId, TypeAssert: ExprId, Other,
}

pub struct HirExpr { kind: ExprKind = .Other, pos: u32 = 0 }
pub struct HirProp { is_proto_setter: bool = false, value: ExprId = ID_NONE }
pub struct HirParam { flags: u32 = 0 }
pub struct HirFn { kind: FnKind = .Decl, params: IdRange = IdRange{} }
pub struct MemberKeyRes { object: ExprId = ID_NONE, key_kind: u8 = 0, name: Atom = ATOM_NONE }

pub struct HirFile {
    exprs: []const HirExpr = [], calls: []const CallSite = [], props: []const HirProp = [],
    params: []const HirParam = [], pats: []const PatKind = [], fns: []const HirFn = [],
    branches_list: []const Branches = [], id_pool: []const u32 = [],

    fn skipTypeAssertions(start: ExprId): ExprId {
        let e = start;
        while (@as(usize, e) < _.exprs.len) {
            switch (_.exprs[@as(usize, e)].kind) { .TypeAssert inner => { e = inner; }, else => return e }
        }
        return e;
    }
    fn ids(r: IdRange): []const u32 {
        const s = @as(usize, r.start); const l = @as(usize, r.len_val);
        if (s + l > _.id_pool.len) { let empty: [0]u32 = undefined; return empty[0..0]; }
        return _.id_pool[s..s + l];
    }
    fn memberKey(e: ExprId): MemberKeyRes? {
        if (@as(usize, e) >= _.exprs.len) return null;
        return switch (_.exprs[@as(usize, e)].kind) {
            .Dot d => MemberKeyRes{ object: d.obj, key_kind: 0, name: d.name },
            else => null,
        };
    }
    fn getBranches(idx: u32): Branches { return if (@as(usize, idx) >= _.branches_list.len) Branches{} else _.branches_list[@as(usize, idx)]; }
    fn paramPosition(fn_id: FnId, param_idx: u32): u32? {
        if (@as(usize, fn_id) >= _.fns.len) return null;
        const ps = _.ids(_.fns[@as(usize, fn_id)].params); let i: usize = 0;
        while (i < ps.len) : (i += 1) { if (ps[i] == param_idx) return @as(u32, @intCast(i)); }
        return null;
    }
}

pub union(enum) Binding { Free, Symbol: SymbolId, Other }
pub union(enum) Decl { Param: PatId, Other }
pub union(enum) PatParent { Param: ParamId, Other }
pub union(enum) BindingInitializer { None, Expression: ExprId, Other }
pub enum ParentKind: u8 { None, Live }

pub struct SymbolInfo {
    kind: BindingKind = .Other, stable: bool = false, stable_beside_evals: bool = false,
    decls_start: u32 = 0, decls_len: u32 = 0, initializer: BindingInitializer = .None,
}

pub struct BoundView {
    runtime_computed: bool = true, expr_bindings: []const Binding = [], expr_parents: []const ParentKind = [],
    symbols: []const SymbolInfo = [], decls_pool: []const Decl = [], pat_parent: []const PatParent = [],
    param_fn: []const FnId = [], only_call_of_fn: []const u32 = [], proto_held_by: []const ExprId = [],

    fn binding(e: ExprId): Binding { const i = @as(usize, e); return if (i >= _.expr_bindings.len) .Other else _.expr_bindings[i]; }
    fn parentOfExpr(e: ExprId): ParentKind { const i = @as(usize, e); return if (i >= _.expr_parents.len) .None else _.expr_parents[i]; }
    fn symbol(sym: SymbolId): SymbolInfo { const i = @as(usize, sym); return if (i >= _.symbols.len) SymbolInfo{} else _.symbols[i]; }
    fn declsOf(sym: SymbolId): []const Decl {
        const info = _.symbol(sym); const s = @as(usize, info.decls_start); const l = @as(usize, info.decls_len);
        if (s + l > _.decls_pool.len) { let empty: [0]Decl = undefined; return empty[0..0]; }
        return _.decls_pool[s..s + l];
    }
    fn findOnlyCall(fn_id: FnId): u32? {
        const i = @as(usize, fn_id); if (i >= _.only_call_of_fn.len) return null;
        const c = _.only_call_of_fn[i]; return if (c == ID_NONE) null else c;
    }
    fn findPrototypeObjectHeldBy(e: ExprId): ExprId? {
        const i = @as(usize, e); if (i >= _.proto_held_by.len) return null;
        const p = _.proto_held_by[i]; return if (p == ID_NONE) null else p;
    }
}

pub struct NamedValueEntry { file: FileId = 0, expr: ExprId = ID_NONE, val: NamedValue = .ClassVal(ClassRef{}) }
pub struct LibDeclEntry { file: FileId = 0, expr: ExprId = ID_NONE, decl: ClassDeclaration = .ClassRefVal(ClassRef{}) }
pub struct FunctionAtPathEntry { expr: ExprId = ID_NONE, function: FnId = ID_NONE }

pub struct NamedValuesView {
    named_values: []const NamedValueEntry = [], library_decls: []const LibDeclEntry = [],
    functions_at_paths: []const FunctionAtPathEntry = [],

    fn findNamedValue(file: FileId, expr: ExprId): NamedValue? {
        for (entry of _.named_values) { if (entry.file == file && entry.expr == expr) return entry.val; }
        return null;
    }
    fn findLibraryDeclaration(file: FileId, expr: ExprId): ClassDeclaration? {
        for (entry of _.library_decls) { if (entry.file == file && entry.expr == expr) return entry.decl; }
        return null;
    }
    fn findFunctionAtPath(expr: ExprId): FnId? {
        for (entry of _.functions_at_paths) { if (entry.expr == expr) return entry.function; }
        return null;
    }
}

pub struct EndFinder {
    file: FileId = 0, hir: HirFile = HirFile{}, bound: BoundView = BoundView{}, named_values: NamedValuesView = NamedValuesView{},

    fn findFunctionAtPath(expression: ExprId): FunctionRef? {
        if (function := _.named_values.findFunctionAtPath(expression)) return FunctionRef{ file: _.file, function: function };
        return null;
    }

    fn findParameter(reference: ExprId): LinkEnd? {
        let symbol: SymbolId = ID_NONE;
        switch (_.bound.binding(reference)) { .Symbol s => { symbol = s; }, else => return null }
        const info = _.bound.symbol(symbol);
        if (info.kind != .Parameter || !info.stable_beside_evals) return null;
        const decls = _.bound.declsOf(symbol);
        if (decls.len != 1) return null;
        let pattern: PatId = ID_NONE;
        switch (decls[0]) { .Param p => { pattern = p; }, else => return null }
        if (@as(usize, pattern) >= _.bound.pat_parent.len) return null;
        let parameter: ParamId = ID_NONE;
        switch (_.bound.pat_parent[@as(usize, pattern)]) { .Param p => { parameter = p; }, else => return null }
        if (@as(usize, pattern) >= _.hir.pats.len || @as(usize, parameter) >= _.hir.params.len || @as(usize, parameter) >= _.bound.param_fn.len) return null;
        const is_plain = _.hir.pats[@as(usize, pattern)] == .Ident && (_.hir.params[@as(usize, parameter)].flags & FLAG_REST) == 0;
        const function = _.bound.param_fn[@as(usize, parameter)];
        if (!is_plain || function == ID_NONE) return null;
        if (idx := _.hir.paramPosition(function, parameter)) return .Parameter(ParamLinkEnd{ function: function, index: idx });
        return null;
    }

    fn findReferencedParameter(expression_in: ExprId): LinkEnd? {
        const expression = _.hir.skipTypeAssertions(expression_in);
        if (@as(usize, expression) >= _.hir.exprs.len) return null;
        return switch (_.hir.exprs[@as(usize, expression)].kind) { .Ident => _.findParameter(expression), else => null };
    }

    fn findEnd(expression: ExprId): LinkEnd? {
        if (nv := _.named_values.findNamedValue(_.file, expression)) {
            return switch (nv) {
                .ClassVal c => .Declaration(.ClassRefVal(c)),
                .FunctionVal f => .Declaration(.FunctionRefVal(f)),
                .PrototypeOp => null,
            };
        }
        if (lib_decl := _.named_values.findLibraryDeclaration(_.file, expression)) return .LibraryDeclaration(lib_decl);
        if (func := _.findFunctionAtPath(expression)) return .Declaration(.FunctionRefVal(func));
        return _.findReferencedParameter(expression);
    }

    /// What every call of the file passes for a parameter, through parameters of the callers.
    fn findOnlyEndPassed(calls: []const FunctionCall, parameter: LinkEnd): LinkEnd? {
        let end = parameter; let followed = List<LinkEnd>{};
        while (true) {
            let p_fn: FnId = ID_NONE; let p_idx: u32 = 0;
            switch (end) { .Parameter p => { p_fn = p.function; p_idx = p.index; }, else => return end }
            if (listContainsLinkEnd(followed.slice(), end)) return null;
            followed.push(end);
            if (only_call := _.bound.findOnlyCall(p_fn)) {
                if (@as(usize, only_call) >= _.hir.calls.len) return null;
                const args = _.hir.ids(_.hir.calls[@as(usize, only_call)].args);
                const idx_u = @as(usize, p_idx);
                if (idx_u >= args.len) return null;
                let k: usize = 0;
                while (k <= idx_u) : (k += 1) { if (_.isSpread(args[k])) return null; }
                if (next_end := _.findEnd(args[idx_u])) { end = next_end; continue; }
                return null;
            }
            const callee = FunctionRef{ file: _.file, function: p_fn };
            let passed: LinkEnd? = null;
            for (call of calls) {
                if (!call.callee.eql(callee)) continue;
                let arg_end: LinkEnd = .Value;
                if (ae := _.findEndAt(call.call, p_idx)) { arg_end = ae; } else return null;
                if (known := passed) { if (!known.eql(arg_end)) return null; }
                passed = arg_end;
            }
            if (p := passed) { end = p; } else return null;
        }
    }

    fn isPathOfNames(expression_in: ExprId): bool {
        let expression = expression_in;
        while (true) {
            expression = _.hir.skipTypeAssertions(expression);
            if (@as(usize, expression) >= _.hir.exprs.len) return false;
            switch (_.hir.exprs[@as(usize, expression)].kind) {
                .Ident => return switch (_.bound.binding(expression)) { .Symbol => true, else => false },
                .Dot d => { expression = d.obj; },
                else => return false,
            }
        }
    }

    fn isParameter(expression_in: ExprId): bool {
        const expression = _.hir.skipTypeAssertions(expression_in);
        if (@as(usize, expression) >= _.hir.exprs.len) return false;
        const is_ident = switch (_.hir.exprs[@as(usize, expression)].kind) { .Ident => true, else => false };
        if (!is_ident) return false;
        return switch (_.bound.binding(expression)) { .Symbol sym => _.bound.symbol(sym).kind == .Parameter, else => false };
    }

    fn findValue(expression: ExprId): LinkEnd? { return if (_.isPathOfNames(expression)) .Value else null; }

    fn findOwnerThatIsValue(expression: ExprId): LinkEnd? {
        if (mk := _.hir.memberKey(_.hir.skipTypeAssertions(expression))) {
            if (mk.key_kind == 0 && mk.name == ATOM_PROTOTYPE) return _.findValue(mk.object);
        }
        return null;
    }

    fn findValueAboveCreatedObject(created_in: ExprId): LinkEnd? {
        const created = _.hir.skipTypeAssertions(created_in);
        if (@as(usize, created) >= _.hir.exprs.len) return null;
        switch (_.hir.exprs[@as(usize, created)].kind) {
            .New site => return if (@as(usize, site) < _.hir.calls.len) _.findValue(_.hir.calls[@as(usize, site)].callee) else null,
            else => {},
        }
        if (nv := _.findCallee(created)) {
            switch (nv) {
                .PrototypeOp op => switch (op) {
                    .CreateObject co => { if (arg := _.findArgument(created, co.parent)) return _.findOwnerThatIsValue(arg); },
                    else => {},
                },
                else => {},
            }
        }
        return null;
    }

    fn findOwnerOfPrototypeObject(expression_in: ExprId): LinkEnd? {
        const expression = _.hir.skipTypeAssertions(expression_in);
        if (@as(usize, expression) >= _.hir.exprs.len) return null;
        switch (_.hir.exprs[@as(usize, expression)].kind) {
            .Binary bin => {
                if (bin.op == .And) {
                    if (owner := _.findOwnerOfPrototypeObject(bin.right)) {
                        if (left_end := _.findEnd(bin.left)) { if (left_end.eql(owner)) return owner; }
                    }
                    return null;
                }
            },
            else => {},
        }
        if (mk := _.hir.memberKey(expression)) {
            if (mk.key_kind == 0 && mk.name == ATOM_PROTOTYPE) return _.findEnd(mk.object);
        }
        return null;
    }

    fn arguments(call: ExprId): []const u32 {
        if (@as(usize, call) < _.hir.exprs.len) {
            switch (_.hir.exprs[@as(usize, call)].kind) {
                .Call site => { if (@as(usize, site) < _.hir.calls.len) return _.hir.ids(_.hir.calls[@as(usize, site)].args); },
                else => {},
            }
        }
        let empty: [0]u32 = undefined; return empty[0..0];
    }

    fn isSpread(argument: ExprId): bool {
        if (@as(usize, argument) >= _.hir.exprs.len) return false;
        return switch (_.hir.exprs[@as(usize, argument)].kind) { .Spread => true, else => false };
    }

    fn hasLinkableArgument(call: ExprId): bool {
        for (arg of _.arguments(call)) { if (_.isSpread(arg)) break; if (_.isLinkable(arg)) return true; }
        return false;
    }

    fn isLinkable(argument: ExprId): bool {
        const skip = _.hir.skipTypeAssertions(argument);
        if (@as(usize, skip) >= _.hir.exprs.len) return false;
        return switch (_.hir.exprs[@as(usize, skip)].kind) {
            .Number => false, .String => false, .BigInt => false, .Template => false, .Regex => false,
            .True => false, .False => false, .Null => false, .Object => false, .Array => false,
            else => true,
        };
    }

    fn findArgument(call: ExprId, index: u32): ExprId? {
        const args = _.arguments(call); const idx = @as(usize, index);
        if (idx >= args.len) return null;
        let i: usize = 0; while (i <= idx) : (i += 1) { if (_.isSpread(args[i])) return null; }
        return args[idx];
    }

    fn findEndAt(call: ExprId, index: u32): LinkEnd? {
        if (arg := _.findArgument(call, index)) return _.findEnd(arg);
        return null;
    }
    fn findOwnerOfPrototypeObjectAt(call: ExprId, index: u32): LinkEnd? {
        if (arg := _.findArgument(call, index)) return _.findOwnerOfPrototypeObject(arg);
        return null;
    }
    fn findPositionOfArgument(call: ExprId, argument: ExprId): u32? {
        if (_.isSpread(argument)) return null;
        const args = _.arguments(call); let i: usize = 0;
        while (i < args.len) : (i += 1) {
            if (args[i] == argument) return @as(u32, @intCast(i));
            if (_.isSpread(args[i])) return null;
        }
        return null;
    }

    fn findCallee(call: ExprId): NamedValue? {
        if (@as(usize, call) < _.hir.exprs.len) {
            switch (_.hir.exprs[@as(usize, call)].kind) {
                .Call site => { if (@as(usize, site) < _.hir.calls.len) return _.named_values.findNamedValue(_.file, _.hir.calls[@as(usize, site)].callee); },
                else => {},
            }
        }
        return null;
    }

    fn findCalledMember(call: ExprId): MemberKeyRes? {
        if (@as(usize, call) < _.hir.exprs.len) {
            switch (_.hir.exprs[@as(usize, call)].kind) {
                .Call site => { if (@as(usize, site) < _.hir.calls.len) return _.hir.memberKey(_.hir.skipTypeAssertions(_.hir.calls[@as(usize, site)].callee)); },
                else => {},
            }
        }
        return null;
    }

    fn isLiteralWithoutParent(value_in: ExprId): bool {
        const value = _.hir.skipTypeAssertions(value_in);
        if (@as(usize, value) >= _.hir.exprs.len) return false;
        switch (_.hir.exprs[@as(usize, value)].kind) {
            .Object props_range => {
                for (pid of _.hir.ids(props_range)) {
                    if (@as(usize, pid) < _.hir.props.len && _.hir.props[@as(usize, pid)].is_proto_setter) return false;
                }
                return true;
            },
            else => return false,
        }
    }

    fn findParentInLiteral(props_range: IdRange): LinkEnd? {
        for (pid of _.hir.ids(props_range)) {
            if (@as(usize, pid) < _.hir.props.len && _.hir.props[@as(usize, pid)].is_proto_setter) {
                return _.findOwnerOfPrototypeObject(_.hir.props[@as(usize, pid)].value);
            }
        }
        return null;
    }

    fn findArmForDeclaration(test_expr: ExprId, arms: Branches): ExprId? {
        if (@as(usize, test_expr) >= _.hir.exprs.len) return null;
        switch (_.hir.exprs[@as(usize, test_expr)].kind) {
            .Binary bin => {
                const arm = if (bin.op == .EqEq || bin.op == .EqEqEq) arms.no
                    else if (bin.op == .NotEq || bin.op == .NotEqEq) arms.yes else return null;
                const l_null = @as(usize, bin.left) < _.hir.exprs.len && switch (_.hir.exprs[@as(usize, bin.left)].kind) { .Null => true, else => false };
                const r_null = @as(usize, bin.right) < _.hir.exprs.len && switch (_.hir.exprs[@as(usize, bin.right)].kind) { .Null => true, else => false };
                const compared = if (!l_null && r_null) bin.left else if (l_null && !r_null) bin.right else return null;
                return if (_.findEnd(compared) != null) arm else null;
            },
            else => return null,
        }
    }

    fn findInitializerOfVariable(reference: ExprId): ExprId? {
        let symbol: SymbolId = ID_NONE;
        switch (_.bound.binding(reference)) { .Symbol s => { symbol = s; }, else => return null }
        const info = _.bound.symbol(symbol);
        if (info.kind == .Parameter || !info.stable_beside_evals) return null;
        return switch (info.initializer) { .Expression v => v, else => null };
    }

    fn findParentOfCreatedObject(created: ExprId): LinkEnd? {
        let value = created; let followed = List<ExprId>{};
        while (true) {
            value = _.hir.skipTypeAssertions(value);
            if (@as(usize, value) >= _.hir.exprs.len) return null;
            switch (_.hir.exprs[@as(usize, value)].kind) {
                .Ident => {
                    let init_expr: ExprId = ID_NONE;
                    if (ie := _.findInitializerOfVariable(value)) { init_expr = ie; } else return null;
                    const init_skip = _.hir.skipTypeAssertions(init_expr);
                    const is_name = @as(usize, init_skip) < _.hir.exprs.len && switch (_.hir.exprs[@as(usize, init_skip)].kind) { .Ident => true, else => false };
                    if (is_name || listContainsU32(followed.slice(), init_expr)) return null;
                    followed.push(init_expr); value = init_expr;
                },
                .New site => return if (@as(usize, site) < _.hir.calls.len) _.findEnd(_.hir.calls[@as(usize, site)].callee) else null,
                .Object props => return _.findParentInLiteral(props),
                .Binary bin => { if (bin.op == .Comma) value = bin.right else return null; },
                .Cond c => { if (arm := _.findArmForDeclaration(c.test_expr, _.hir.getBranches(c.branches))) value = arm else return null; },
                else => {
                    if (nv := _.findCallee(value)) {
                        switch (nv) {
                            .PrototypeOp op => switch (op) {
                                .CreateObject co => return _.findOwnerOfPrototypeObjectAt(value, co.parent),
                                .SetPrototype sp => return _.findOwnerOfPrototypeObjectAt(value, sp.parent),
                                .CopyProperties cp => { if (arg := _.findArgument(value, cp.target)) value = arg else return null; },
                                else => return null,
                            },
                            else => return null,
                        }
                    } else return null;
                },
            }
        }
    }

    fn findEndsOfArguments(call: FunctionCall): EndsOfArguments {
        let ends_list = List<LinkEnd?>{};
        for (arg of _.arguments(call.call)) {
            if (_.isSpread(arg)) break;
            let resolved = _.findEnd(arg);
            if (resolved == null) resolved = _.findValue(arg);
            ends_list.push(resolved);
        }
        return EndsOfArguments{ callee: call.callee.function, ends: move ends_list };
    }
}

pub struct EndsOfArguments {
    callee: FnId = ID_NONE, ends: List<LinkEnd?> = List<LinkEnd?>{},
    fn findArgumentFor(end: LinkEnd): LinkEnd? {
        return switch (end) {
            .Declaration => end, .LibraryDeclaration => end, .Value => end,
            .Parameter p => if (p.function == _.callee && @as(usize, p.index) < _.ends.len_val) _.ends.slice()[@as(usize, p.index)] else null,
        };
    }
    fn applyTo(link: PrototypeLink): PrototypeLink? {
        let child_res: LinkEnd = .Value;
        if (c := _.findArgumentFor(link.child_end)) { child_res = c; } else return null;
        const parent_res: LinkParent = switch (link.parent) {
            .Named end => LinkParent.fromOpt(_.findArgumentFor(end)),
            .Unknown => .Unknown, .PlainLiteral => .PlainLiteral,
        };
        return PrototypeLink{ child_end: child_res, parent: parent_res };
    }
    ~init() {}
}

pub struct CallPassingThis { this_expr: ExprId = ID_NONE, call: FunctionCall = FunctionCall{} }
pub struct SharedProtoEntry { sharer: LinkEnd = .Value, owner: LinkEnd? = null }
pub struct FirstLinkEntry { child_end: LinkEnd = .Value, pos: u32 = 0 }
pub struct PlainLiteralEntry { child_end: LinkEnd = .Value, pos: u32 = 0 }
pub struct VarReceiverEntry { variable: SymbolId = ID_NONE, this_expr: ExprId = ID_NONE }
pub struct NameReceiverEntry { name: Atom = ATOM_NONE, this_expr: ExprId = ID_NONE }
pub struct CalleeCacheEntry { symbol: SymbolId = ID_NONE, member: Atom? = null, val: NamedValue? = null }

pub struct LinkCollector {
    ends: EndFinder = EndFinder{},
    owners_of_shared_prototype_objects: List<SharedProtoEntry> = List<SharedProtoEntry>{},
    links: List<PrototypeLink> = List<PrototypeLink>{},
    first_links: List<FirstLinkEntry> = List<FirstLinkEntry>{},
    plain_literals: List<PlainLiteralEntry> = List<PlainLiteralEntry>{},
    calls: List<FunctionCall> = List<FunctionCall>{},
    calls_passing_parameters: List<FnCallEntry> = List<FnCallEntry>{},
    calls_passing_this: List<CallPassingThis> = List<CallPassingThis>{},
    variables_given_receivers: List<VarReceiverEntry> = List<VarReceiverEntry>{},
    names_given_receivers: List<NameReceiverEntry> = List<NameReceiverEntry>{},
    copied_literals: List<FnExprEntry> = List<FnExprEntry>{},
    callees_by_name: List<CalleeCacheEntry> = List<CalleeCacheEntry>{},

    static fn create(ends: EndFinder): LinkCollector { return LinkCollector{ ends: ends }; }

    fn findCallee(*_, call: ExprId): NamedValue? {
        if (@as(usize, call) >= _.ends.hir.exprs.len) return null;
        let site_id: u32 = ID_NONE;
        switch (_.ends.hir.exprs[@as(usize, call)].kind) { .Call s => { site_id = s; }, else => return null }
        if (@as(usize, site_id) >= _.ends.hir.calls.len) return null;
        const callee = _.ends.hir.calls[@as(usize, site_id)].callee;
        let root = callee; let member: Atom? = null;
        if (@as(usize, callee) < _.ends.hir.exprs.len) {
            switch (_.ends.hir.exprs[@as(usize, callee)].kind) { .Dot d => { root = d.obj; member = d.name; }, else => {} }
        }
        if (@as(usize, root) < _.ends.hir.exprs.len) {
            const is_ident = switch (_.ends.hir.exprs[@as(usize, root)].kind) { .Ident => true, else => false };
            if (is_ident) {
                switch (_.ends.bound.binding(root)) {
                    .Symbol sym => {
                        if (_.ends.bound.symbol(sym).stable) {
                            for (entry of _.callees_by_name.slice()) {
                                if (entry.symbol == sym && optAtomEql(entry.member, member)) return entry.val;
                            }
                            const found = _.ends.findCallee(call);
                            _.callees_by_name.push(CalleeCacheEntry{ symbol: sym, member: member, val: found });
                            return found;
                        }
                    },
                    else => {},
                }
            }
        }
        return _.ends.findCallee(call);
    }

    fn addLink(*_, at: ExprId, child_opt: LinkEnd?, parent_opt: LinkEnd?) {
        let child_end: LinkEnd = .Value;
        if (c := child_opt) { child_end = c; } else return;
        const pos = if (@as(usize, at) < _.ends.hir.exprs.len) _.ends.hir.exprs[@as(usize, at)].pos else 0;
        let updated = false;
        for (*entry of _.first_links.sliceMut()) {
            if (entry.child_end.eql(child_end)) { if (pos < entry.pos) entry.pos = pos; updated = true; break; }
        }
        if (!updated) _.first_links.push(FirstLinkEntry{ child_end: child_end, pos: pos });
        _.add(child_end, LinkParent.fromOpt(parent_opt));
    }

    fn addPlainLiteral(*_, at: ExprId, child_opt: LinkEnd?) {
        let child_end: LinkEnd = .Value;
        if (c := child_opt) { child_end = c; } else return;
        const pos = if (@as(usize, at) < _.ends.hir.exprs.len) _.ends.hir.exprs[@as(usize, at)].pos else 0;
        _.plain_literals.push(PlainLiteralEntry{ child_end: child_end, pos: pos });
        _.add(child_end, .PlainLiteral);
    }

    fn add(*_, child_end: LinkEnd, parent: LinkParent) {
        const link = PrototypeLink{ child_end: child_end, parent: parent };
        for (existing of _.links.slice()) { if (existing.eql(link)) return; }
        _.links.push(link);
    }

    fn addLinksThatLiteralsReplace(*_) {
        const lits = _.plain_literals.slice(); let i: usize = 0;
        while (i < lits.len) : (i += 1) {
            const entry = lits[i];
            for (fl of _.first_links.slice()) {
                if (fl.child_end.eql(entry.child_end) && fl.pos < entry.pos) { _.add(entry.child_end, .Unknown); break; }
            }
        }
        _.plain_literals.clear();
    }

    fn addCopiedLiterals(*_, owner_opt: LinkEnd?, call: ExprId, target: u32) {
        let owner_fn: FunctionRef = FunctionRef{};
        if (owner := owner_opt) {
            switch (owner) {
                .Declaration d => switch (d) {
                    .FunctionRefVal f => { owner_fn = f; },
                    else => { return; },
                },
                else => { return; },
            }
        } else return;
        if (owner_fn.file != _.ends.file) return;
        const args = _.ends.arguments(call); let idx = @as(usize, target) + 1;
        while (idx < args.len) : (idx += 1) {
            const source = _.ends.hir.skipTypeAssertions(args[idx]);
            if (@as(usize, source) < _.ends.hir.exprs.len) {
                const is_obj = switch (_.ends.hir.exprs[@as(usize, source)].kind) { .Object => true, else => false };
                if (is_obj) _.copied_literals.push(FnExprEntry{ fn_id: owner_fn.function, expr: source });
            }
        }
    }

    fn visitCallPassingReceiver(*_, call: ExprId, receiver_idx: u32) {
        let recv_arg: ExprId = ID_NONE;
        if (r := _.ends.findArgument(call, receiver_idx)) { recv_arg = r; } else return;
        const this_expr = _.ends.hir.skipTypeAssertions(recv_arg);
        if (@as(usize, this_expr) >= _.ends.hir.exprs.len) return;
        const is_this = switch (_.ends.hir.exprs[@as(usize, this_expr)].kind) { .This => true, else => false };
        if (!is_this) return;
        let func_expr: ExprId = ID_NONE;
        if (mk := _.ends.findCalledMember(call)) { func_expr = mk.object; } else return;
        if (nv := _.ends.named_values.findNamedValue(_.ends.file, func_expr)) {
            switch (nv) {
                .FunctionVal callee => {
                    _.calls_passing_this.push(CallPassingThis{ this_expr: this_expr, call: FunctionCall{ call: call, callee: callee } });
                    return;
                },
                else => {},
            }
        }
        if (mk2 := _.ends.hir.memberKey(func_expr)) {
            if (mk2.key_kind == 0) { _.names_given_receivers.push(NameReceiverEntry{ name: mk2.name, this_expr: this_expr }); return; }
        }
        if (@as(usize, func_expr) < _.ends.hir.exprs.len) {
            const is_ident = switch (_.ends.hir.exprs[@as(usize, func_expr)].kind) { .Ident => true, else => false };
            if (is_ident) {
                switch (_.ends.bound.binding(func_expr)) {
                    .Symbol variable => {
                        switch (_.ends.bound.symbol(variable).initializer) {
                            .Expression init_expr => _.addNameGivenReceiver(init_expr, this_expr),
                            else => {},
                        }
                        _.variables_given_receivers.push(VarReceiverEntry{ variable: variable, this_expr: this_expr });
                    },
                    else => {},
                }
            }
        }
    }

    fn addNameGivenReceiver(*_, read: ExprId, this_expr: ExprId) {
        if (mk := _.ends.hir.memberKey(read)) {
            if (mk.key_kind == 0) _.names_given_receivers.push(NameReceiverEntry{ name: mk.name, this_expr: this_expr });
        }
    }

    fn visitStoreToVariable(*_, target: ExprId, value: ExprId) {
        if (@as(usize, target) >= _.ends.hir.exprs.len) return;
        const is_ident = switch (_.ends.hir.exprs[@as(usize, target)].kind) { .Ident => true, else => false };
        if (!is_ident) return;
        let variable: SymbolId = ID_NONE;
        switch (_.ends.bound.binding(target)) { .Symbol v => { variable = v; }, else => { return; } }
        let i: usize = 0;
        while (i < _.variables_given_receivers.len_val) : (i += 1) {
            const entry = _.variables_given_receivers.slice()[i];
            if (entry.variable == variable) _.addNameGivenReceiver(value, entry.this_expr);
        }
    }

    /// Calls by a name on an object other than `this` say nothing of the receiver.
    fn dropNamesCalledOnObjects(*_, calls: []const ExprId) {
        for (call of calls) {
            if (_.names_given_receivers.isEmpty()) return;
            if (mk := _.ends.findCalledMember(call)) {
                if (mk.key_kind != 0) continue;
                const is_this = @as(usize, mk.object) < _.ends.hir.exprs.len
                    && switch (_.ends.hir.exprs[@as(usize, mk.object)].kind) { .This => true, else => false };
                if (!is_this) {
                    let sl = _.names_given_receivers.sliceMut(); let w: usize = 0; let r: usize = 0;
                    while (r < sl.len) : (r += 1) { if (sl[r].name != mk.name) { sl[w] = sl[r]; w += 1; } }
                    _.names_given_receivers.len_val = w;
                }
            }
        }
    }

    fn visitFunctionCall(*_, call: FunctionCall) {
        _.calls.push(call);
        const first_of_call = _.calls_passing_parameters.len_val;
        for (arg of _.ends.arguments(call.call)) {
            if (_.ends.isSpread(arg)) break;
            if (p_end := _.ends.findReferencedParameter(arg)) {
                switch (p_end) {
                    .Parameter p => {
                        let dup = false;
                        for (e of _.calls_passing_parameters.slice()[first_of_call..]) { if (e.fn_id == p.function) { dup = true; break; } }
                        if (!dup) _.calls_passing_parameters.push(FnCallEntry{ fn_id: p.function, call: call });
                    },
                    else => {},
                }
            }
        }
    }

    fn visitOperation(*_, call: ExprId, operation: PrototypeOperation) {
        switch (operation) {
            .SetPrototype sp => {
                const child_end = _.ends.findOwnerOfPrototypeObjectAt(call, sp.object);
                let above = _.ends.findOwnerOfPrototypeObjectAt(call, sp.parent);
                if (above == null) { if (arg := _.ends.findArgument(call, sp.parent)) above = _.ends.findOwnerThatIsValue(arg); }
                _.addLink(call, child_end, above);
            },
            .LinkClasses lc => {
                const child_end = _.ends.findEndAt(call, lc.child_arg);
                let above = _.ends.findEndAt(call, lc.parent);
                if (above == null) { if (arg := _.ends.findArgument(call, lc.parent)) above = _.ends.findValue(arg); }
                _.addLink(call, child_end, above);
            },
            .CopyProperties cp => _.addCopiedLiterals(_.ends.findOwnerOfPrototypeObjectAt(call, cp.target), call, cp.target),
            .CallFunction cf => _.visitCallPassingReceiver(call, cf.receiver),
            else => {},
        }
    }

    fn findCalleeAtPath(call: ExprId): FunctionRef? {
        if (@as(usize, call) < _.ends.hir.exprs.len) {
            switch (_.ends.hir.exprs[@as(usize, call)].kind) {
                .Call site => { if (@as(usize, site) < _.ends.hir.calls.len) return _.ends.findFunctionAtPath(_.ends.hir.calls[@as(usize, site)].callee); },
                else => {},
            }
        }
        return null;
    }

    fn visitCall(*_, call: ExprId) {
        if (!_.ends.hasLinkableArgument(call)) return;
        if (nv := _.findCallee(call)) {
            switch (nv) {
                .PrototypeOp op => _.visitOperation(call, op),
                .FunctionVal callee => _.visitFunctionCall(FunctionCall{ call: call, callee: callee }),
                .ClassVal => {},
            }
            return;
        }
        if (mk := _.ends.findCalledMember(call)) {
            if (mk.key_kind == 0) {
                if (mk.name == ATOM_CALL || mk.name == ATOM_APPLY) _.visitCallPassingReceiver(call, 0)
                else if (callee := _.findCalleeAtPath(call)) _.visitFunctionCall(FunctionCall{ call: call, callee: callee });
            }
        }
    }

    fn visitStoreOfSharedPrototypeObject(*_, target: ExprId, value_in: ExprId) {
        const v_skip = _.ends.hir.skipTypeAssertions(value_in);
        const value = _.ends.bound.findPrototypeObjectHeldBy(v_skip) ?? v_skip;
        let is_proto = false;
        if (mk := _.ends.hir.memberKey(value)) { if (mk.key_kind == 0 && mk.name == ATOM_PROTOTYPE) is_proto = true; }
        if (!is_proto) return;
        if (sharer := _.ends.findOwnerOfPrototypeObject(target)) {
            const owner = _.ends.findOwnerOfPrototypeObject(value);
            for (*entry of _.owners_of_shared_prototype_objects.sliceMut()) {
                if (entry.sharer.eql(sharer)) { entry.owner = null; return; }
            }
            _.owners_of_shared_prototype_objects.push(SharedProtoEntry{ sharer: sharer, owner: owner });
        }
    }

    fn findParentOfCreatedObject(value: ExprId): LinkEnd? {
        let parent: LinkEnd = .Value;
        if (p := _.ends.findParentOfCreatedObject(value)) { parent = p; } else return null;
        for (entry of _.owners_of_shared_prototype_objects.slice()) {
            if (entry.sharer.eql(parent)) return entry.owner;
        }
        return parent;
    }

    fn visitStore(*_, target: ExprId, value: ExprId) {
        let obj: ExprId = ID_NONE; let name: Atom = ATOM_NONE;
        if (mk := _.ends.hir.memberKey(target)) {
            if (mk.key_kind != 0) return;
            obj = mk.object; name = mk.name;
        } else return;
        if (name == ATOM_PROTOTYPE) {
            const child_end = _.ends.findEnd(obj);
            if (_.ends.isLiteralWithoutParent(value)) { _.addPlainLiteral(target, child_end); }
            else {
                let parent = _.findParentOfCreatedObject(value);
                if (parent == null) parent = _.ends.findValueAboveCreatedObject(value);
                _.addLink(target, child_end, parent);
            }
            const copy = _.ends.hir.skipTypeAssertions(value);
            if (nv := _.ends.findCallee(copy)) {
                switch (nv) {
                    .PrototypeOp op => switch (op) {
                        .CopyProperties cp => _.addCopiedLiterals(child_end, copy, cp.target),
                        else => {},
                    },
                    else => {},
                }
            }
        } else if (name == ATOM_PROTO) {
            _.addLink(target, _.ends.findOwnerOfPrototypeObject(obj), _.ends.findOwnerOfPrototypeObject(value));
        }
    }

    ~init() {}
}

pub struct QueriesView {
    file: FileId = 0, hir: HirFile = HirFile{}, bound: BoundView = BoundView{},
    named_values: NamedValuesView = NamedValuesView{}, call_exprs: []const ExprId = [],
    assign_exprs: []const ExprId = [], dead_exprs: []const bool = [], this_containers: []const FnId = [],

    fn isDeadExpression(e: ExprId): bool { const i = @as(usize, e); return if (i >= _.dead_exprs.len) false else _.dead_exprs[i]; }
    fn thisContainer(this_expr: ExprId): FnId? {
        const i = @as(usize, this_expr); if (i >= _.this_containers.len) return null;
        const f = _.this_containers[i]; return if (f == ID_NONE) null else f;
    }
    fn findFunctionOfThis(this_expr: ExprId): FnId? {
        if (f := _.thisContainer(this_expr)) {
            if (@as(usize, f) < _.hir.fns.len) {
                const k = _.hir.fns[@as(usize, f)].kind;
                if (k == .Decl || k == .Expr) return f;
            }
        }
        return null;
    }
    fn isLive(e: ExprId): bool { return _.bound.parentOfExpr(e) != .None && !_.isDeadExpression(e); }
    fn endFinder(): EndFinder { return EndFinder{ file: _.file, hir: _.hir, bound: _.bound, named_values: _.named_values }; }

    fn computePrototypeLinks(): PrototypeLinks {
        let collector = LinkCollector.create(_.endFinder());
        if (_.bound.runtime_computed) {
            for (call of _.call_exprs) { if (_.isLive(call)) collector.visitCall(call); }
            for (assign of _.assign_exprs) {
                if (!_.isLive(assign) || @as(usize, assign) >= _.hir.exprs.len) continue;
                switch (_.hir.exprs[@as(usize, assign)].kind) {
                    .Assign a => { if (!a.has_op) collector.visitStoreOfSharedPrototypeObject(a.target, a.value); },
                    else => {},
                }
            }
            for (assign of _.assign_exprs) {
                if (!_.isLive(assign) || @as(usize, assign) >= _.hir.exprs.len) continue;
                switch (_.hir.exprs[@as(usize, assign)].kind) {
                    .Assign a => { if (!a.has_op) { collector.visitStore(a.target, a.value); collector.visitStoreToVariable(a.target, a.value); } },
                    else => {},
                }
            }
            collector.addLinksThatLiteralsReplace();
            collector.dropNamesCalledOnObjects(_.call_exprs);
        }

        let out = PrototypeLinks{};
        for (passing of collector.calls_passing_this.slice()) {
            if (passing.call.callee.file != _.file) continue;
            if (recv := _.thisContainer(passing.this_expr)) out.receivers_passed.push(FnFnEntry{ callee: passing.call.callee.function, caller: recv });
        }
        sortDedupFnFn(*out.receivers_passed);

        for (nr of collector.names_given_receivers.slice()) {
            if (recv := _.thisContainer(nr.this_expr)) out.receivers_passed_by_name.push(AtomFnEntry{ name: nr.name, caller: recv });
        }
        sortDedupAtomFn(*out.receivers_passed_by_name);

        for (link of collector.links.slice()) {
            switch (link.child_end) {
                .Declaration => out.links_of_declarations.push(link),
                .Parameter p => out.links_of_parameters.push(FnLinkEntry{ fn_id: p.function, link: link }),
                else => {},
            }
        }
        sortFnLinkByFn(out.links_of_parameters.sliceMut());

        for (passing of collector.calls_passing_this.slice()) {
            if (caller := _.findFunctionOfThis(passing.this_expr)) out.calls_passing_this.push(FnCallEntry{ fn_id: caller, call: passing.call });
        }
        sortFnCallByPos(out.calls_passing_this.sliceMut(), _.hir);

        for (entry of collector.owners_of_shared_prototype_objects.slice()) {
            switch (entry.sharer) {
                .Declaration d => switch (d) {
                    .FunctionRefVal f => { if (f.file == _.file) out.functions_sharing_prototype_objects.push(f.function); },
                    else => {},
                },
                else => {},
            }
        }
        sortU32(out.functions_sharing_prototype_objects.sliceMut());
        out.calls_list.appendSlice(collector.calls.slice());
        out.calls_passing_parameters.appendSlice(collector.calls_passing_parameters.slice());
        sortFnCallByFn(out.calls_passing_parameters.sliceMut());
        out.copied_literals.appendSlice(collector.copied_literals.slice());
        sortFnExprByPos(out.copied_literals.sliceMut(), _.hir);
        return out;
    }
}

fn optAtomEql(a: Atom?, b: Atom?): bool {
    if (va := a) { if (vb := b) return va == vb; return false; }
    return b == null;
}
fn listContainsU32(s: []const u32, v: u32): bool { for (x of s) { if (x == v) return true; } return false; }
fn listContainsLinkEnd(s: []const LinkEnd, v: LinkEnd): bool { for (x of s) { if (x.eql(v)) return true; } return false; }
fn exprPos(hir: HirFile, e: ExprId): u32 { return if (@as(usize, e) < hir.exprs.len) hir.exprs[@as(usize, e)].pos else 0; }

fn sortU32(s: []u32) {
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j = i;
        while (j > 0 && s[j - 1] > key) : (j -= 1) s[j] = s[j - 1];
        s[j] = key;
    }
}

fn sortDedupFnFn(list: *List<FnFnEntry>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j = i;
        while (j > 0 && (s[j - 1].callee > key.callee || (s[j - 1].callee == key.callee && s[j - 1].caller > key.caller))) : (j -= 1) s[j] = s[j - 1];
        s[j] = key;
    }
    if (s.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < s.len) : (r += 1) {
        if (s[r].callee != s[w - 1].callee || s[r].caller != s[w - 1].caller) { s[w] = s[r]; w += 1; }
    }
    list.len_val = w;
}

fn sortDedupAtomFn(list: *List<AtomFnEntry>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j = i;
        while (j > 0 && (s[j - 1].name > key.name || (s[j - 1].name == key.name && s[j - 1].caller > key.caller))) : (j -= 1) s[j] = s[j - 1];
        s[j] = key;
    }
    if (s.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < s.len) : (r += 1) {
        if (s[r].name != s[w - 1].name || s[r].caller != s[w - 1].caller) { s[w] = s[r]; w += 1; }
    }
    list.len_val = w;
}

fn sortFnLinkByFn(s: []FnLinkEntry) {
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j = i;
        while (j > 0 && s[j - 1].fn_id > key.fn_id) : (j -= 1) s[j] = s[j - 1];
        s[j] = key;
    }
}

fn sortFnCallByFn(s: []FnCallEntry) {
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j = i;
        while (j > 0 && s[j - 1].fn_id > key.fn_id) : (j -= 1) s[j] = s[j - 1];
        s[j] = key;
    }
}

fn sortFnCallByPos(s: []FnCallEntry, hir: HirFile) {
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; const kp = exprPos(hir, key.call.call); let j = i;
        while (j > 0) : (j -= 1) {
            const prev = s[j - 1]; const pp = exprPos(hir, prev.call.call);
            if (!(prev.fn_id > key.fn_id || (prev.fn_id == key.fn_id && (pp > kp || (pp == kp && prev.call.call > key.call.call))))) break;
            s[j] = prev;
        }
        s[j] = key;
    }
}

fn sortFnExprByPos(s: []FnExprEntry, hir: HirFile) {
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; const kp = exprPos(hir, key.expr); let j = i;
        while (j > 0) : (j -= 1) {
            const prev = s[j - 1]; const pp = exprPos(hir, prev.expr);
            if (!(prev.fn_id > key.fn_id || (prev.fn_id == key.fn_id && (pp > kp || (pp == kp && prev.expr > key.expr))))) break;
            s[j] = prev;
        }
        s[j] = key;
    }
}
