// Source: bun-v1.5.0 src/js_parser/lower/lower_class.rs | Eco: decouple

/// Lowers TypeScript's class features (parameter properties, `useDefineForClassFields: false`,
/// experimental decorators), standard decorators and `accessor`.
///
/// This follows esbuild's `js_parser_lower_class.go`, with one difference. Every target of Bun
/// has class fields, static blocks and `#private` names, so a member never leaves the class body
/// and there is no `this`, `super` or `#private` name to rewrite:
///
/// - What runs for the class goes in a `static {}` block at the place of its member. Only a
///   static field with an experimental decorator is assigned behind the class.
/// - What runs for an instance goes in the constructor or, with standard decorators, in the
///   initializer of the next field that stays a field.

// Indexes into the array that `__decoratorStart` returns.
pub const CLASS_EXTRA_INITIALIZERS: usize = 0;
pub const STATIC_METHOD_EXTRA_INITIALIZERS: usize = 1;
pub const INSTANCE_METHOD_EXTRA_INITIALIZERS: usize = 2;
pub const FIRST_FIELD_INITIALIZERS: usize = 4;

pub const ARGUMENTS_STR: []const u8 = "arguments";
pub const DEFAULT_ALIAS: []const u8 = "default";

/// Coverage leaves out a function that has no source mapping in it.
pub const UNMAPPED: Loc = Loc{ start: -1 };

// ============================================================================
// RAII Containers (zero raw-alloc leaks, deterministic `~init()`)
// ============================================================================

pub struct OwnedVec<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): OwnedVec<T> { return OwnedVec<T>{}; }
    static fn withCapacity(min_cap: usize): OwnedVec<T> {
        let vec = OwnedVec<T>{};
        vec.reserve(min_cap);
        return move vec;
    }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn get(index: usize): T? {
        if (index >= _.len_val) return null;
        if (p := _.ptr) return unsafe { p[index] };
        return null;
    }
    fn first(): T? { return _.get(0); }
    fn last(): T? { return if (_.len_val == 0) null else _.get(_.len_val - 1); }
    fn reserve(*_, min_cap: usize) {
        if (min_cap <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap;
        while (new_cap < min_cap) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(T, new_cap) catch @panic("OOM");
            if (_.len_val > 0) {
                if (old := _.ptr) {
                    @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.c_allocator.free(old[0.._.cap]);
                }
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }
    fn push(*_, item: T) {
        if (_.len_val == _.cap) _.reserve(if (_.cap == 0) 8 else _.cap * 2);
        if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; }
    }
    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        if (p := _.ptr) return unsafe { p[_.len_val] };
        return null;
    }
    fn insert(*_, index: usize, item: T) {
        const clamped = if (index > _.len_val) _.len_val else index;
        if (_.len_val == _.cap) _.reserve(if (_.cap == 0) 8 else _.cap * 2);
        if (*p := _.ptr) {
            let i = _.len_val;
            while (i > clamped) : (i -= 1) { unsafe { p[i] = p[i - 1]; } }
            unsafe { p[clamped] = item; }
            _.len_val += 1;
        }
    }
    fn extendSlice(*_, items: []const T) {
        if (items.len == 0) return;
        _.reserve(_.len_val + items.len);
        if (p := _.ptr) {
            unsafe { @memcpy(p[_.len_val.._.len_val + items.len], items); }
            _.len_val += items.len;
        }
    }
    fn reverse(*_) {
        if (_.len_val < 2) return;
        if (*p := _.ptr) {
            let lo: usize = 0;
            let hi: usize = _.len_val - 1;
            while (lo < hi) {
                unsafe { const tmp = p[lo]; p[lo] = p[hi]; p[hi] = tmp; }
                lo += 1;
                hi -= 1;
            }
        }
    }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

/// RAII typed slice/node pool that frees every allocated buffer in `~init()`.
pub struct OwnedSlicePool<T> {
    ptrs: OwnedVec<[*]T!> = OwnedVec<[*]T!>.init(),
    lens: OwnedVec<usize> = OwnedVec<usize>.init(),

    static fn init(): OwnedSlicePool<T> { return OwnedSlicePool<T>{}; }
    fn track(*_, raw_ptr: [*]T!, raw_len: usize) { _.ptrs.push(raw_ptr); _.lens.push(raw_len); }
    fn allocOne(*_, value: T): *T! {
        unsafe {
            let mem = std.heap.c_allocator.alloc(T, 1) catch @panic("OOM");
            mem[0] = value;
            _.track(mem.ptr, 1);
            return &mem[0];
        }
    }
    fn allocCopy(*_, src: []const T): []T {
        if (src.len == 0) return [];
        unsafe {
            let mem = std.heap.c_allocator.alloc(T, src.len) catch @panic("OOM");
            @memcpy(mem, src);
            _.track(mem.ptr, mem.len);
            return mem;
        }
    }
    fn concat2(*_, a: []const T, b: []const T): []T {
        const total = a.len + b.len;
        if (total == 0) return [];
        unsafe {
            let mem = std.heap.c_allocator.alloc(T, total) catch @panic("OOM");
            if (a.len > 0) @memcpy(mem[0..a.len], a);
            if (b.len > 0) @memcpy(mem[a.len..total], b);
            _.track(mem.ptr, total);
            return mem;
        }
    }
    fn concat3(*_, a: []const T, b: []const T, c: []const T): []T {
        const total = a.len + b.len + c.len;
        if (total == 0) return [];
        unsafe {
            let mem = std.heap.c_allocator.alloc(T, total) catch @panic("OOM");
            let off: usize = 0;
            if (a.len > 0) { @memcpy(mem[off..off + a.len], a); off += a.len; }
            if (b.len > 0) { @memcpy(mem[off..off + b.len], b); off += b.len; }
            if (c.len > 0) { @memcpy(mem[off..off + c.len], c); }
            _.track(mem.ptr, total);
            return mem;
        }
    }
    fn concatParts(*_, parts: []const []const T): []T {
        let total: usize = 0;
        for (part of parts) { total += part.len; }
        if (total == 0) return [];
        unsafe {
            let mem = std.heap.c_allocator.alloc(T, total) catch @panic("OOM");
            let off: usize = 0;
            for (part of parts) {
                if (part.len > 0) { @memcpy(mem[off..off + part.len], part); off += part.len; }
            }
            _.track(mem.ptr, total);
            return mem;
        }
    }
    ~init() {
        const ptr_slice = _.ptrs.slice();
        const len_slice = _.lens.slice();
        let i: usize = 0;
        while (i < ptr_slice.len) : (i += 1) {
            unsafe { std.heap.c_allocator.free(ptr_slice[i][0..len_slice[i]]); }
        }
    }
}

// ============================================================================
// Core Source Location, Symbol, Scope & AST Types
// ============================================================================

pub struct Loc {
    start: i32 = -1,
    static const EMPTY: Loc = Loc{ start: -1 };
    fn isEmpty(): bool { return _.start < 0; }
    fn eql(other: Loc): bool { return _.start == other.start; }
}

pub struct Ref {
    source_index: u32 = 0, inner_idx: u32 = 0, is_valid: bool = false,
    static fn none(): Ref { return Ref{}; }
    static fn init(source_index: u32, inner_idx: u32): Ref {
        return Ref{ source_index: source_index, inner_idx: inner_idx, is_valid: true };
    }
    fn innerIndex(): usize { return _.inner_idx as usize; }
    fn eql(other: Ref): bool {
        return _.is_valid == other.is_valid && _.source_index == other.source_index && _.inner_idx == other.inner_idx;
    }
}

pub struct LocRef { loc: Loc = Loc.EMPTY, ref_val: Ref = Ref.none() }
pub enum Form: u8 { Declaration, Expression }
pub enum SymbolKind: u8 { Unbound, Hoisted, Constant, PrivateField, PrivateStaticField, Other }
pub struct NamespaceAlias { namespace_ref: Ref = Ref.none() }
pub struct Symbol { original_name: []const u8 = "", kind: SymbolKind = .Other, use_count_estimate: u32 = 0, namespace_alias: NamespaceAlias? = null }

pub enum ScopeKind: u8 {
    FunctionArgs, FunctionBody, ClassBody, Block, Module, Other,
    fn stopsHoisting(): bool { return _ == .FunctionBody || _ == .Module; }
}

pub struct ScopeMember { sym_name: []const u8 = "", ref_val: Ref = Ref.none(), loc: Loc = Loc.EMPTY }

pub struct Scope {
    kind: ScopeKind = .Block,
    forbid_arguments: bool = false,
    next_child: u32 = 0,
    members: OwnedVec<ScopeMember> = OwnedVec<ScopeMember>.init(),
    generated: OwnedVec<Ref> = OwnedVec<Ref>.init(),
    children: OwnedVec<(*Scope!)?> = OwnedVec<(*Scope!)?>.init(),

    static fn init(kind: ScopeKind): Scope { return Scope{ kind: kind }; }
    fn hasMembers(): bool { return !_.members.isEmpty(); }
    fn getMember(target_name: []const u8): ScopeMember? {
        for (m of _.members.slice()) { if (std.mem.eql(u8, m.sym_name, target_name)) return m; }
        return null;
    }
    fn putMember(*_, target_name: []const u8, member_ref: Ref, loc: Loc) {
        let items = _.members.sliceMut();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].sym_name, target_name)) {
                items[i].ref_val = member_ref;
                items[i].loc = loc;
                return;
            }
        }
        _.members.push(ScopeMember{ sym_name: target_name, ref_val: member_ref, loc: loc });
    }
    ~init() {}
}

pub enum OpCode: u8 { BinComma, BinAssign, BinIn, BinNullishCoalescingAssign, UnDelete, Other }
pub struct UnaryFlags {
    bits: u16 = 0,
    static const NONE: UnaryFlags = UnaryFlags{ bits: 0 };
    static const WAS_ORIGINALLY_DELETE_OF_IDENTIFIER_OR_PROPERTY_ACCESS: UnaryFlags = UnaryFlags{ bits: 1 };
}
pub enum PropertyKind: u8 { Normal, Get, Set, AutoAccessor, ClassStaticBlock, Declare, Abstract, Spread }

pub struct PropertyFlags {
    bits: u16 = 0,
    static const NONE: PropertyFlags = PropertyFlags{ bits: 0 };
    static const IS_METHOD: u16 = 1 << 0;
    static const IS_STATIC: u16 = 1 << 1;
    static const IS_COMPUTED: u16 = 1 << 2;

    static fn fromBits(bits: u16): PropertyFlags { return PropertyFlags{ bits: bits }; }
    fn contains(mask: u16): bool { return (_.bits & mask) == mask; }
    fn isDisjoint(mask: u16): bool { return (_.bits & mask) == 0; }
    fn insert(*_, mask: u16) { _.bits |= mask; }
    fn bitAnd(mask: u16): PropertyFlags { return PropertyFlags{ bits: _.bits & mask }; }
    fn bitOr(mask: u16): PropertyFlags { return PropertyFlags{ bits: _.bits | mask }; }
}

pub enum ClassDecorators: u8 { None, Present, StandardToLower }
pub enum LocalKind: u8 { KVar, KLet, KConst }

pub struct EString {
    data: []const u8 = "", is_utf8: bool = true, has_next: bool = false,
    static fn init(text: []const u8): EString { return EString{ data: text, is_utf8: true, has_next: false }; }
    static fn initReEncodeUtf8(text: []const u8, store: *ClassAstStore): EString {
        return EString{ data: store.bytes.allocCopy(text), is_utf8: true, has_next: false };
    }
    fn eqlComptime(text: []const u8): bool { return _.is_utf8 && !_.has_next && std.mem.eql(u8, _.data, text); }
    fn isBlank(): bool { return _.data.len == 0 && !_.has_next; }
    fn shallowClone(): EString { return EString{ data: _.data, is_utf8: _.is_utf8, has_next: _.has_next }; }
}

pub struct Binding { is_identifier: bool = true, ref_val: Ref = Ref.none(), loc: Loc = Loc.EMPTY }
pub struct Arg { binding: Binding = Binding{}, is_typescript_ctor_field: bool = false, ts_decorators: []Expr = [] }
pub struct FnBody { loc: Loc = Loc.EMPTY, stmts: []Stmt = [] }
pub struct Fn { args: []Arg = [], body: FnBody = FnBody{} }
pub struct ClassStaticBlock { loc: Loc = Loc.EMPTY, stmts: []Stmt = [] }

pub struct Property {
    kind: PropertyKind = .Normal,
    flags: PropertyFlags = PropertyFlags.NONE,
    key: Expr? = null,
    value: Expr? = null,
    initializer: Expr? = null,
    ts_decorators: []Expr = [],
    class_static_block: (*ClassStaticBlock!)? = null,
}

pub struct Class {
    class_name: LocRef? = null,
    extends_expr: Expr? = null,
    properties: []Property = [],
    ts_decorators: []Expr = [],
    decorators: ClassDecorators = .None,
    has_auto_accessor: bool = false,
}

pub struct Decl { binding: Binding = Binding{}, value: Expr? = null }
pub struct BinaryExpr { op: OpCode = .Other, left: Expr = Expr.EMPTY, right: Expr = Expr.EMPTY }
pub struct UnaryExpr { op: OpCode = .Other, value: Expr = Expr.EMPTY, flags: UnaryFlags = UnaryFlags.NONE }
pub struct CallExpr { target: Expr = Expr.EMPTY, args: []Expr = [] }
pub struct NewExpr { target: Expr = Expr.EMPTY, args: []Expr = [], close_parens_loc: Loc = Loc.EMPTY }
pub struct DotExpr { target: Expr = Expr.EMPTY, prop_name: []const u8 = "", name_loc: Loc = Loc.EMPTY }
pub struct IndexExpr { target: Expr = Expr.EMPTY, index: Expr = Expr.EMPTY, optional_chain: bool = false, is_import_property_use: bool = false }
pub struct ArrayExpr { items: []Expr = [] }
pub struct ObjectExpr { properties: []Property = [], is_single_line: bool = false }
pub struct SpreadExpr { value: Expr = Expr.EMPTY }
pub struct ArrowExpr { args: []Arg = [], has_rest_arg: bool = false, body: FnBody = FnBody{}, prefer_expr: bool = false }
pub struct InlinedEnumExpr { value: Expr = Expr.EMPTY }

pub union(enum) ExprData {
    e_missing: void, e_this: void, e_super: void, e_null: void, e_undefined: void,
    e_boolean: bool, e_number: f64, e_string: EString,
    e_identifier: Ref, e_private_identifier: Ref,
    e_inlined_enum: *InlinedEnumExpr!, e_binary: *BinaryExpr!, e_unary: *UnaryExpr!,
    e_call: *CallExpr!, e_new: *NewExpr!, e_dot: *DotExpr!, e_index: *IndexExpr!,
    e_array: *ArrayExpr!, e_object: *ObjectExpr!, e_spread: *SpreadExpr!,
    e_function: *Fn!, e_arrow: *ArrowExpr!, e_class: *Class!, e_other: void,
}

pub struct Expr {
    data: ExprData = .e_missing,
    loc: Loc = Loc.EMPTY,
    static const EMPTY: Expr = Expr{ data: .e_missing, loc: Loc.EMPTY };

    static fn init(data: ExprData, loc: Loc): Expr { return Expr{ data: data, loc: loc }; }
    static fn initIdentifier(ref_val: Ref, loc: Loc): Expr { return Expr{ data: ExprData{ e_identifier: ref_val }, loc: loc }; }
    fn isMissing(): bool {
        switch (_.data) { .e_missing => return true, else => return false }
    }
    fn unwrapInlined(): Expr {
        let cur = _;
        while (true) {
            switch (cur.data) {
                .e_inlined_enum => |inlined| { cur = unsafe { inlined.value }; },
                else => return cur,
            }
        }
    }
    fn isPrimitiveLiteral(): bool {
        switch (_.data) {
            .e_null, .e_undefined, .e_boolean, .e_number, .e_string => return true,
            else => return false,
        }
    }
    fn isAnonymousNamed(): bool {
        switch (_.data) {
            .e_function, .e_arrow => return true,
            .e_class => |cls| return unsafe { cls.class_name == null },
            else => return false,
        }
    }
    fn joinWithComma(right: Expr, store: *ClassAstStore): Expr {
        if (_.isMissing()) return right;
        if (right.isMissing()) return _;
        const node = store.binaries.allocOne(BinaryExpr{ op: .BinComma, left: _, right: right });
        return Expr{ data: ExprData{ e_binary: node }, loc: _.loc };
    }
    static fn assign(left: Expr, right: Expr, store: *ClassAstStore): Expr {
        const node = store.binaries.allocOne(BinaryExpr{ op: .BinAssign, left: left, right: right });
        return Expr{ data: ExprData{ e_binary: node }, loc: left.loc };
    }
}

pub struct SExpr { value: Expr = Expr.EMPTY }
pub struct SReturn { value: Expr? = null }
pub struct SThrow { value: Expr = Expr.EMPTY }
pub struct SIf { test_expr: Expr = Expr.EMPTY }
pub struct SSwitch { test_expr: Expr = Expr.EMPTY }
pub struct SFor { init_stmt: Stmt? = null }
pub struct SLocal { kind: LocalKind = .KVar, decls: []Decl = [] }

pub union(enum) StmtData {
    s_empty: void, s_expr: *SExpr!, s_return: *SReturn!, s_throw: *SThrow!,
    s_if: *SIf!, s_switch: *SSwitch!, s_for: *SFor!, s_local: *SLocal!, s_other: void,
}

pub struct Stmt {
    data: StmtData = .s_empty,
    loc: Loc = Loc.EMPTY,
    static fn init(data: StmtData, loc: Loc): Stmt { return Stmt{ data: data, loc: loc }; }
}

pub type StmtVec = OwnedVec<Stmt>;

/// RAII arena owning every AST node and slice generated during class lowering.
pub struct ClassAstStore {
    bytes: OwnedSlicePool<u8> = OwnedSlicePool<u8>.init(),
    exprs: OwnedSlicePool<Expr> = OwnedSlicePool<Expr>.init(),
    stmts: OwnedSlicePool<Stmt> = OwnedSlicePool<Stmt>.init(),
    props: OwnedSlicePool<Property> = OwnedSlicePool<Property>.init(),
    args: OwnedSlicePool<Arg> = OwnedSlicePool<Arg>.init(),
    decls: OwnedSlicePool<Decl> = OwnedSlicePool<Decl>.init(),
    fns: OwnedSlicePool<Fn> = OwnedSlicePool<Fn>.init(),
    static_blocks: OwnedSlicePool<ClassStaticBlock> = OwnedSlicePool<ClassStaticBlock>.init(),
    binaries: OwnedSlicePool<BinaryExpr> = OwnedSlicePool<BinaryExpr>.init(),
    unaries: OwnedSlicePool<UnaryExpr> = OwnedSlicePool<UnaryExpr>.init(),
    calls: OwnedSlicePool<CallExpr> = OwnedSlicePool<CallExpr>.init(),
    news: OwnedSlicePool<NewExpr> = OwnedSlicePool<NewExpr>.init(),
    dots: OwnedSlicePool<DotExpr> = OwnedSlicePool<DotExpr>.init(),
    indices: OwnedSlicePool<IndexExpr> = OwnedSlicePool<IndexExpr>.init(),
    arrays: OwnedSlicePool<ArrayExpr> = OwnedSlicePool<ArrayExpr>.init(),
    objects: OwnedSlicePool<ObjectExpr> = OwnedSlicePool<ObjectExpr>.init(),
    spreads: OwnedSlicePool<SpreadExpr> = OwnedSlicePool<SpreadExpr>.init(),
    arrows: OwnedSlicePool<ArrowExpr> = OwnedSlicePool<ArrowExpr>.init(),
    s_exprs: OwnedSlicePool<SExpr> = OwnedSlicePool<SExpr>.init(),
    s_returns: OwnedSlicePool<SReturn> = OwnedSlicePool<SReturn>.init(),
    s_locals: OwnedSlicePool<SLocal> = OwnedSlicePool<SLocal>.init(),

    static fn init(): ClassAstStore { return ClassAstStore{}; }
    ~init() {}
}

// ============================================================================
// Parser Options, Warnings, Callbacks & LowerParser State
// ============================================================================

pub struct LowerClassOptions {
    use_define_for_class_fields: bool = true,
    standard_decorators: bool = false,
    emit_decorator_metadata: bool = false,
    commonjs_at_runtime: bool = false,
    warns_about_weird_code: bool = true,
    will_use_renamer: bool = false,
}

pub struct FnOrArrowDataVisit { is_in_loop_head: bool = false, has_await_or_yield: bool = false, is_inside_loop: bool = false }
pub struct DiagnosticWarning { loc: Loc = Loc.EMPTY, text: []const u8 = "" }
pub struct ExportedNamespaceEntry { ref_val: Ref = Ref.none(), namespace_ref: Ref = Ref.none() }

pub const VisitExprFn = *const fn (*!?, *LowerParser, *Expr);
pub const VisitDecoratorsFn = *const fn (*!?, *LowerParser, []Expr);
pub const EmitPropMetaFn = *const fn (*!?, *LowerParser, Property, *OwnedVec<Expr>, Loc);
pub const ParamTypesMetaFn = *const fn (*!?, *LowerParser, []const Arg, Loc) Expr;
pub const CallRuntimeFn = *const fn (*!?, *LowerParser, Loc, []const u8, []const Expr) Expr;
pub const IsSymbolInstFn = *const fn (*!?, *const LowerParser, Expr) bool;

pub struct LowerClassCallbacks {
    user_ctx: *!? = null,
    visit_expr: VisitExprFn? = null,
    visit_ts_decorators: VisitDecoratorsFn? = null,
    emit_decorator_metadata_for_prop: EmitPropMetaFn? = null,
    param_types_metadata: ParamTypesMetaFn? = null,
    call_runtime: CallRuntimeFn? = null,
    is_symbol_instance: IsSymbolInstFn? = null,
}

/// Decoupled parser state passed into `LowerClassContext`.
pub struct LowerParser {
    is_typescript: bool = false,
    source_index: u32 = 0,
    options: LowerClassOptions = LowerClassOptions{},
    fn_or_arrow_data_visit: FnOrArrowDataVisit = FnOrArrowDataVisit{},
    is_control_flow_dead: bool = false,
    name_to_keep: EString? = null,
    super_ctor: SuperCtor? = null,
    temp_counter: u32 = 0,
    symbols: OwnedVec<Symbol> = OwnedVec<Symbol>.init(),
    open_scopes: OwnedVec<*Scope!> = OwnedVec<*Scope!>.init(),
    exported_in_namespace: OwnedVec<ExportedNamespaceEntry> = OwnedVec<ExportedNamespaceEntry>.init(),
    found_symbols_active: bool = false,
    found_symbols: OwnedVec<Ref> = OwnedVec<Ref>.init(),
    nearest_stmt_list: (*StmtVec!)? = null,
    warnings: OwnedVec<DiagnosticWarning> = OwnedVec<DiagnosticWarning>.init(),
    store: ClassAstStore = ClassAstStore.init(),
    callbacks: LowerClassCallbacks = LowerClassCallbacks{},

    static fn init(is_typescript: bool): LowerParser { return LowerParser{ is_typescript: is_typescript }; }
    fn warnsAboutWeirdCode(): bool { return _.options.warns_about_weird_code; }
    fn willUseRenamer(): bool { return _.options.will_use_renamer; }
    fn currentScope(): (*Scope!)? { return _.open_scopes.last(); }
    fn loadNameFromRef(ref_val: Ref): []const u8 {
        const idx = ref_val.innerIndex();
        const syms = _.symbols.slice();
        return if (idx < syms.len) syms[idx].original_name else "";
    }
    fn newSymbol(*_, kind: SymbolKind, sym_name: []const u8): Ref {
        const idx = _.symbols.len() as u32;
        const owned_name = _.store.bytes.allocCopy(sym_name);
        _.symbols.push(Symbol{ original_name: owned_name, kind: kind, use_count_estimate: 0, namespace_alias: null });
        return Ref.init(_.source_index, idx);
    }
    fn tempVarName(*_, base_name: []const u8): []const u8 {
        if (_.temp_counter == 0) {
            _.temp_counter += 1;
            return _.store.bytes.allocCopy(base_name);
        }
        let num_buf: [24]u8 = undefined;
        const num_str = formatU32(_.temp_counter, num_buf[0..]);
        _.temp_counter += 1;
        return _.store.bytes.concat2(base_name, num_str);
    }
    fn generateTempVar(*_, base_name: []const u8): Ref {
        const sym_name = _.tempVarName(base_name);
        const ref_val = _.newSymbol(.Other, sym_name);
        _.declareTempVar(ref_val);
        return ref_val;
    }
    fn declareTempVar(*_, ref_val: Ref) {
        if (scope_ptr := _.currentScope()) { unsafe { scope_ptr.generated.push(ref_val); } }
    }
    fn recordUsage(*_, ref_val: Ref) { _.recordUsageImpl(ref_val, true); }
    fn recordUsageImpl(*_, ref_val: Ref, count_dead: bool) {
        if (!count_dead && _.is_control_flow_dead) return;
        const idx = ref_val.innerIndex();
        let syms = _.symbols.sliceMut();
        if (idx < syms.len) syms[idx].use_count_estimate +|= 1;
        if (_.found_symbols_active) _.found_symbols.push(ref_val);
    }
    fn ignoreUsage(*_, ref_val: Ref) {
        const idx = ref_val.innerIndex();
        let syms = _.symbols.sliceMut();
        if (idx < syms.len && syms[idx].use_count_estimate > 0) syms[idx].use_count_estimate -= 1;
    }
    fn recordDeclaredSymbol(*_, ref_val: Ref) { * = ref_val; }
    fn symbolInScope(target_name: []const u8): Symbol? {
        const scopes = _.open_scopes.slice();
        let i = scopes.len;
        while (i > 0) {
            i -= 1;
            if (member := unsafe { scopes[i].getMember(target_name) }) {
                const idx = member.ref_val.innerIndex();
                const syms = _.symbols.slice();
                if (idx < syms.len) return syms[idx];
            }
        }
        return null;
    }
    fn findSymbol(*_, loc: Loc, target_name: []const u8): LocRef {
        const scopes = _.open_scopes.slice();
        let i = scopes.len;
        while (i > 0) {
            i -= 1;
            if (member := unsafe { scopes[i].getMember(target_name) }) {
                _.recordUsage(member.ref_val);
                return LocRef{ loc: loc, ref_val: member.ref_val };
            }
        }
        const ref_val = _.newSymbol(.Unbound, target_name);
        _.recordUsage(ref_val);
        return LocRef{ loc: loc, ref_val: ref_val };
    }
    fn addWarning(*_, loc: Loc, text: []const u8) { _.warnings.push(DiagnosticWarning{ loc: loc, text: text }); }
    fn visitExpr(*_, expr: *Expr) { if (cb := _.callbacks.visit_expr) cb(_.callbacks.user_ctx, _, expr); }
    fn visitTsDecorators(*_, decorators: []Expr) {
        if (cb := _.callbacks.visit_ts_decorators) { cb(_.callbacks.user_ctx, _, decorators); return; }
        let i: usize = 0;
        while (i < decorators.len) : (i += 1) { _.visitExpr(*decorators[i]); }
    }
    fn emitDecoratorMetadataForProp(*_, prop: Property, values: *OwnedVec<Expr>, loc: Loc) {
        if (cb := _.callbacks.emit_decorator_metadata_for_prop) cb(_.callbacks.user_ctx, _, prop, values, loc);
    }
    fn paramTypesMetadata(*_, args: []const Arg, loc: Loc): Expr {
        if (cb := _.callbacks.param_types_metadata) return cb(_.callbacks.user_ctx, _, args, loc);
        return undefinedExpr(loc);
    }
    fn callRuntime(*_, loc: Loc, helper_name: []const u8, args: []const Expr): Expr {
        if (cb := _.callbacks.call_runtime) return cb(_.callbacks.user_ctx, _, loc, helper_name, args);
        const helper_ref = _.findSymbol(loc, helper_name).ref_val;
        return callExpr(Expr.initIdentifier(helper_ref, loc), args, loc, *_.store);
    }
    fn isSymbolInstance(expr: Expr): bool {
        if (cb := _.callbacks.is_symbol_instance) return cb(_.callbacks.user_ctx, unsafe { &_ }, expr);
        return false;
    }
    fn exportedNamespaceOf(ref_val: Ref): Ref? {
        for (entry of _.exported_in_namespace.slice()) {
            if (entry.ref_val.eql(ref_val)) return entry.namespace_ref;
        }
        return null;
    }
    /// `super()` => `__super()`. A parameter default cannot see the shim, which the body declares.
    fn maybeShimSuperCtorCall(*_, target: *Expr) {
        if (sc := _.super_ctor) {
            if (target.loc.start > sc.body_loc.start) {
                let updated = sc;
                updated.is_called = true;
                _.super_ctor = updated;
                // esbuild renames a dead call too, though there may be no shim for it to name.
                if (!_.is_control_flow_dead) {
                    const ref_val = updated.ref_val;
                    _.recordUsage(ref_val);
                    target.data = ExprData{ e_identifier: ref_val };
                }
            }
        }
    }
    ~init() {}
}

// ============================================================================
// Class Lowering Analysis Types & Property Predicates
// ============================================================================

pub enum Decorators: u8 { None, Standard, Experimental }
pub enum ElementKind: u8 { StaticBlock, Constructor, Method, Getter, Setter, AutoAccessor, Field }
pub enum ClassSide: u8 { Instance, Static }
pub enum TempsPlace: u8 { Statement, Arrow }

pub struct ClassLoweringInfo {
    decorators: Decorators = .None,
    use_define_for_class_fields: bool = true,
    /// Before the keys are visited, which can turn one into a literal.
    has_computed_instance_field: bool = false,

    fn analyzeProperty(prop: Property): PropertyAnalysis {
        const side: ClassSide = if (prop.flags.contains(PropertyFlags.IS_STATIC)) .Static else .Instance;
        let private_ref: Ref? = null;
        if (k := prop.key) {
            switch (k.data) { .e_private_identifier => |priv_ref| { private_ref = priv_ref; }, else => {} }
        }
        let has_arg_decorators = false;
        if (_.decorators == .Experimental && private_ref == null && !isConstructor(prop)) {
            for (arg of argsOf(prop)) {
                if (arg.ts_decorators.len > 0) { has_arg_decorators = true; break; }
            }
        }
        const is_decorated = prop.ts_decorators.len > 0 || has_arg_decorators;
        const decorators: Decorators = if (is_decorated) _.decorators else .None;

        let kind: ElementKind = .Field;
        switch (prop.kind) {
            .ClassStaticBlock => { kind = .StaticBlock; },
            .Get => { kind = .Getter; },
            .Set => { kind = .Setter; },
            .AutoAccessor => {
                // Only a decorator can tell `accessor #x` from the field `#x`.
                if (private_ref == null || is_decorated) { kind = .AutoAccessor; }
                else if (isConstructor(prop)) { kind = .Constructor; }
                else if (prop.flags.contains(PropertyFlags.IS_METHOD)) { kind = .Method; }
                else { kind = .Field; }
            },
            else => {
                if (isConstructor(prop)) { kind = .Constructor; }
                else if (prop.flags.contains(PropertyFlags.IS_METHOD)) { kind = .Method; }
                else { kind = .Field; }
            },
        }

        const is_decl_or_abs = decorators != .Standard && isDeclareOrAbstract(prop);
        const should_omit_field_initializer = is_decl_or_abs || (prop.initializer == null && decorators != .Standard);
        // Unlike tsc, Bun never defines a field that has an experimental decorator: that would
        // hide the accessor that many decorators put on the prototype.
        const is_assigned = side == .Instance && !_.use_define_for_class_fields;
        let must_lower_field = false;
        switch (kind) {
            .Field => { must_lower_field = is_assigned || is_decl_or_abs || decorators == .Experimental; },
            .AutoAccessor => { must_lower_field = is_assigned; },
            else => { must_lower_field = false; },
        }
        return PropertyAnalysis{
            kind: kind, private_ref: private_ref, side: side, decorators: decorators,
            must_lower_field: must_lower_field, should_omit_field_initializer: should_omit_field_initializer,
        };
    }
}

pub struct PropertyAnalysis {
    kind: ElementKind = .Field,
    private_ref: Ref? = null,
    side: ClassSide = .Instance,
    decorators: Decorators = .None,
    /// The field, or the storage of the accessor, is initialized by an assignment.
    must_lower_field: bool = false,
    should_omit_field_initializer: bool = false,

    fn isFieldOrAccessor(): bool { return _.kind == .Field || _.kind == .AutoAccessor; }
    fn isMovedField(): bool { return _.kind == .Field && _.must_lower_field; }
    fn mayMoveInitializerIntoCtor(): bool {
        return _.side == .Instance && !_.should_omit_field_initializer
            && (_.must_lower_field || (_.kind == .AutoAccessor && _.decorators == .Standard));
    }
    /// The specification applies decorators in this order: static non-fields, instance
    /// non-fields, static fields, instance fields.
    fn decoratorOrder(): usize {
        const side_bit: usize = if (_.side == .Instance) 1 else 0;
        const field_bit: usize = if (_.kind == .Field) 1 else 0;
        return side_bit + 2 * field_bit;
    }
    /// The `flags` argument of `__decorateElement`.
    fn decoratorFlags(): usize {
        let kind_val: usize = 1;
        switch (_.kind) {
            .StaticBlock, .Constructor, .Method => { kind_val = 1; },
            .Getter => { kind_val = 2; },
            .Setter => { kind_val = 3; },
            .AutoAccessor => { kind_val = 4; },
            .Field => { kind_val = 5; },
        }
        const static_flag: usize = if (_.side == .Static) (1 << 3) else 0;
        const private_flag: usize = if (_.private_ref != null) (1 << 4) else 0;
        return kind_val | static_flag | private_flag;
    }
}

pub struct Element {
    prop: Property = Property{},
    analysis: PropertyAnalysis = PropertyAnalysis{},
    key_no_side_effects: Expr = Expr.EMPTY,
    /// Holds the list of standard decorators.
    decorators_ref: Ref? = null,
}

/// `super()` in the body of the constructor being visited becomes a call of `ref_val`.
pub struct SuperCtor { ref_val: Ref = Ref.none(), body_loc: Loc = Loc.EMPTY, is_called: bool = false }

/// The constructor that the class has in the source.
pub struct WrittenCtor {
    function: *Fn!,
    /// The index of its scope in the scope of the class body, once it is visited.
    scope: usize = std.math.maxInt(usize),
    /// The names that what moves into the constructor uses from outside of it.
    names_used_by_fields: OwnedVec<[]const u8> = OwnedVec<[]const u8>.init(),

    static fn init(function: *Fn!): WrittenCtor {
        return WrittenCtor{ function: function, scope: std.math.maxInt(usize), names_used_by_fields: OwnedVec<[]const u8>.init() };
    }
    ~init() {}
}

pub struct GeneratedCode {
    temps: OwnedVec<Ref> = OwnedVec<Ref>.init(),
    properties: OwnedVec<Property> = OwnedVec<Property>.init(),
    computed_property_chain: Expr = Expr.EMPTY,
    instance_members: OwnedVec<Expr> = OwnedVec<Expr>.init(),
    /// `this.x = x` for each `constructor(public x)`
    parameter_fields: OwnedVec<Expr> = OwnedVec<Expr>.init(),
    /// A static block in front of the members that were written.
    static_prologue: OwnedVec<Expr> = OwnedVec<Expr>.init(),
    prefix: OwnedVec<Stmt> = OwnedVec<Stmt>.init(),
    suffix: OwnedVec<Expr> = OwnedVec<Expr>.init(),
    instance_experimental_decorators: OwnedVec<Expr> = OwnedVec<Expr>.init(),
    static_experimental_decorators: OwnedVec<Expr> = OwnedVec<Expr>.init(),
    /// Indexed by `PropertyAnalysis::decoratorOrder` (0..=3).
    decorator_elements_0: OwnedVec<Expr> = OwnedVec<Expr>.init(),
    decorator_elements_1: OwnedVec<Expr> = OwnedVec<Expr>.init(),
    decorator_elements_2: OwnedVec<Expr> = OwnedVec<Expr>.init(),
    decorator_elements_3: OwnedVec<Expr> = OwnedVec<Expr>.init(),

    static fn init(): GeneratedCode { return GeneratedCode{}; }
    fn pushDecoratorElement(*_, order: usize, expr: Expr) {
        if (order == 0) { _.decorator_elements_0.push(expr); }
        else if (order == 1) { _.decorator_elements_1.push(expr); }
        else if (order == 2) { _.decorator_elements_2.push(expr); }
        else { _.decorator_elements_3.push(expr); }
    }
    fn decoratorElementsSlice(order: usize): []const Expr {
        if (order == 0) return _.decorator_elements_0.slice();
        if (order == 1) return _.decorator_elements_1.slice();
        if (order == 2) return _.decorator_elements_2.slice();
        return _.decorator_elements_3.slice();
    }
    ~init() {}
}

pub struct CapturedTemp { ref_val: Ref, assign: Expr }
pub struct LastKeyInfo { element_index: usize, before: Expr, must_capture: bool }
pub struct SplitAtSuperCall { before: Stmt? = null, call: Stmt, after: Stmt? = null }
pub struct KeyValueEntry { key: Expr, value: Expr }

pub fn unmapped(prop: Property): Property {
    let out = prop;
    if (k := out.key) { let updated = k; updated.loc = UNMAPPED; out.key = updated; }
    return out;
}

pub fn isConstructor(prop: Property): bool {
    if (!prop.flags.contains(PropertyFlags.IS_METHOD)
        || prop.flags.contains(PropertyFlags.IS_STATIC)
        || prop.flags.contains(PropertyFlags.IS_COMPUTED)) return false;
    if (k := prop.key) return isString(k, "constructor");
    return false;
}

pub fn isDeclareOrAbstract(prop: Property): bool { return prop.kind == .Declare || prop.kind == .Abstract; }

pub fn isString(expr: Expr, text: []const u8): bool {
    const unwrapped = expr.unwrapInlined();
    switch (unwrapped.data) { .e_string => |s| return s.eqlComptime(text), else => return false }
}

pub fn functionOf(prop: Property): (*Fn!)? {
    if (val := prop.value) {
        switch (val.data) { .e_function => |func_ptr| return func_ptr, else => return null }
    }
    return null;
}

pub fn argsOf(prop: Property): []Arg {
    if (func_ptr := functionOf(prop)) return unsafe { func_ptr.args };
    return [];
}

pub fn hasParameterFields(prop: Property): bool {
    for (arg of argsOf(prop)) { if (arg.is_typescript_ctor_field) return true; }
    return false;
}

pub fn isInstanceField(prop: Property): bool {
    return prop.kind == .Normal && prop.flags.isDisjoint(PropertyFlags.IS_METHOD | PropertyFlags.IS_STATIC);
}

fn isLiteralKey(key: Expr): bool {
    switch (key.data) { .e_string, .e_number => return true, else => return false }
}

pub fn hasComputedInstanceField(cls: Class): bool {
    for (prop of cls.properties) {
        if (prop.flags.contains(PropertyFlags.IS_COMPUTED) && isInstanceField(prop)) {
            if (k := prop.key) { if (!isLiteralKey(k)) return true; } else return true;
        }
    }
    return false;
}

fn isIdentifierStart(b: u8): bool { return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || b == '_' || b == '$'; }
fn isIdentifierContinue(b: u8): bool { return isIdentifierStart(b) || (b >= '0' && b <= '9'); }

/// Checks whether `bytes` is a valid JS identifier (ASCII fast path + non-ASCII UTF-8 fallback).
pub fn isIdentifier(bytes: []const u8): bool {
    if (bytes.len == 0) return false;
    if (bytes[0] < 0x80 && !isIdentifierStart(bytes[0])) return false;
    let i: usize = 1;
    while (i < bytes.len) : (i += 1) {
        const b = bytes[i];
        if (b < 0x80 && !isIdentifierContinue(b)) return false;
    }
    return true;
}

fn formatU32(value: u32, buf: []u8): []const u8 {
    if (value == 0) { buf[0] = '0'; return buf[0..1]; }
    let tmp: [16]u8 = undefined;
    let n = value;
    let count: usize = 0;
    while (n > 0) { tmp[count] = ('0' as u8) + ((n % 10) as u8); n /= 10; count += 1; }
    let i: usize = 0;
    while (i < count) : (i += 1) { buf[i] = tmp[count - 1 - i]; }
    return buf[0..count];
}

/// Returns the number of leading directive prologues (string literal expression statements).
pub fn leadingDirectiveCount(stmts: []const Stmt): usize {
    let count: usize = 0;
    for (stmt of stmts) {
        switch (stmt.data) {
            .s_expr => |s_expr| {
                const val = unsafe { s_expr.value };
                switch (val.data) { .e_string => { count += 1; }, else => return count }
            },
            else => return count,
        }
    }
    return count;
}

// ============================================================================
// LowerClassContext
// ============================================================================

pub struct LowerClassContext {
    info: ClassLoweringInfo = ClassLoweringInfo{},
    class_loc: Loc = Loc.EMPTY,
    form: Form = .Declaration,
    /// Empty if a computed key names the class.
    name_to_keep: EString? = null,
    default_name: Ref = Ref.none(),
    /// What the name of a class with standard class decorators means inside the class.
    inner_class_name_ref: Ref? = null,
    super_ctor: SuperCtor? = null,
    ctor: WrittenCtor? = null,
    extends_ref: Ref? = null,
    auto_accessor_count: u32 = 0,
    temps_place: TempsPlace = .Statement,

    out: GeneratedCode = GeneratedCode.init(),
    /// Holds what the standard class decorators returned.
    decorated_class_ref: Ref? = null,

    decorator_context_ref: Ref = Ref.none(),
    next_initializer_index: [4]usize = [ 0, 0, 0, 0 ],

    /// `null` for a class that is printed as it is written.
    static fn create(
        p: *LowerParser, cls: Class, class_loc: Loc, default_name: Ref, form: Form, name_from_context: EString?,
    ): LowerClassContext? {
        const info_opt = LowerClassContext.computeClassLoweringInfo(p, cls, form);
        let info = ClassLoweringInfo{};
        if (v := info_opt) { info = v; } else return null;

        if (cls.decorators != .None && p.warnsAboutWeirdCode()) {
            LowerClassContext.reportInvalidDecorators(p, cls, form);
        }

        let name_to_keep: EString? = null;
        if (cls_name := cls.class_name) {
            name_to_keep = EString.initReEncodeUtf8(p.loadNameFromRef(cls_name.ref_val), *p.store);
        } else if (form == .Expression) {
            name_to_keep = name_from_context;
        } else {
            name_to_keep = EString.init(DEFAULT_ALIAS);
        }

        // With experimental decorators, unlike in tsc, the name is the class as written:
        // programs rely on `Foo.#x` and `Foo.name`.
        const has_inner_name = info.decorators == .Standard && cls.ts_decorators.len > 0;
        let inner_class_name_ref: Ref? = null;
        if (has_inner_name) {
            if (cls_name := cls.class_name) {
                const prefixed = p.store.bytes.concat2("_", p.loadNameFromRef(cls_name.ref_val));
                inner_class_name_ref = p.newSymbol(.Other, p.tempVarName(prefixed));
            }
        }

        let ctor_fn: (*Fn!)? = null;
        for (prop of cls.properties) {
            if (isConstructor(prop)) { ctor_fn = functionOf(prop); break; }
        }

        let needs_super_shim = false;
        if (cls.extends_expr != null && ctor_fn != null) {
            for (prop of cls.properties) {
                const analysis = info.analyzeProperty(prop);
                if (hasParameterFields(prop) || analysis.mayMoveInitializerIntoCtor()
                    || (analysis.decorators == .Standard && analysis.side == .Instance))
                {
                    needs_super_shim = true;
                    break;
                }
            }
        }

        let super_ctor: SuperCtor? = null;
        if (needs_super_shim) {
            if (func_ptr := ctor_fn) {
                super_ctor = SuperCtor{
                    ref_val: p.newSymbol(.Other, p.tempVarName("__super")),
                    body_loc: unsafe { func_ptr.body.loc },
                    is_called: false,
                };
            }
        }

        let ctor: WrittenCtor? = null;
        if (func_ptr := ctor_fn) { ctor = WrittenCtor.init(func_ptr); }

        let ctx = LowerClassContext{
            info: info, class_loc: class_loc, form: form, name_to_keep: name_to_keep,
            default_name: default_name, inner_class_name_ref: inner_class_name_ref,
            super_ctor: super_ctor, ctor: move ctor, extends_ref: null, auto_accessor_count: 0,
            temps_place: .Statement, out: GeneratedCode.init(), decorated_class_ref: null,
            decorator_context_ref: Ref.none(), next_initializer_index: [ 0, 0, 0, 0 ],
        };
        return move ctx;
    }

    static fn computeClassLoweringInfo(p: *LowerParser, cls: Class, form: Form): ClassLoweringInfo? {
        // Unlike in tsc, standard decorators and their `accessor` define fields:
        // assigning throws over an inherited read-only property.
        const use_define = !p.is_typescript || p.options.use_define_for_class_fields
            || cls.decorators == .StandardToLower
            || (cls.has_auto_accessor && p.options.standard_decorators);

        let has_inst_field = false;
        let has_param_fields = false;
        for (prop of cls.properties) {
            if (!use_define && isInstanceField(prop)) has_inst_field = true;
            if (p.is_typescript && hasParameterFields(prop)) has_param_fields = true;
        }
        if (cls.decorators == .None && !cls.has_auto_accessor && !has_inst_field && !has_param_fields) {
            return null;
        }

        let decorators: Decorators = .None;
        if (cls.decorators == .StandardToLower) {
            decorators = .Standard;
        } else if (cls.decorators != .None && !p.options.standard_decorators && form == .Declaration) {
            decorators = .Experimental;
        }
        return ClassLoweringInfo{
            decorators: decorators,
            use_define_for_class_fields: use_define,
            has_computed_instance_field: hasComputedInstanceField(cls),
        };
    }

    static fn reportInvalidDecorators(p: *LowerParser, cls: Class, form: Form) {
        const ONLY_DECLARATIONS = "TypeScript experimental decorators can only be used with class declarations";
        const is_experimental = !p.options.standard_decorators;
        if (is_experimental && form == .Declaration) return;

        let for_parameter: []const u8 = "Parameter decorators are not allowed in JavaScript";
        if (is_experimental) {
            if (cls.ts_decorators.len > 0) p.addWarning(cls.ts_decorators[0].loc, ONLY_DECLARATIONS);
            for_parameter = ONLY_DECLARATIONS;
        } else if (p.is_typescript) {
            for_parameter = "Parameter decorators only work when experimental decorators are enabled";
        }

        for (prop of cls.properties) {
            if (is_experimental) {
                if (prop.ts_decorators.len > 0) p.addWarning(prop.ts_decorators[0].loc, ONLY_DECLARATIONS);
            } else if (isDeclareOrAbstract(prop)) {
                if (prop.ts_decorators.len > 0) p.addWarning(prop.ts_decorators[0].loc, "Decorators are not valid here");
            }
            for (arg of argsOf(prop)) {
                if (arg.ts_decorators.len > 0) p.addWarning(arg.ts_decorators[0].loc, for_parameter);
            }
        }
    }

    /// Experimental decorators are evaluated after the class, where its `#private` names are out
    /// of scope. One that uses them becomes a call of a closure made inside the class.
    fn visitDecorators(*_, p: *LowerParser, decorators: []Expr) {
        if (_.info.decorators != .Experimental) { p.visitTsDecorators(decorators); return; }
        let scope_has_members = false;
        if (scope_ptr := p.currentScope()) scope_has_members = unsafe { scope_ptr.hasMembers() };
        if (!scope_has_members) { p.visitTsDecorators(decorators); return; }

        let i: usize = 0;
        while (i < decorators.len) : (i += 1) {
            let names = LowerClassContext.visitAndFindFreeNames(p, *decorators[i]);
            let uses_private_member = false;
            if (scope_ptr := p.currentScope()) {
                for (sym_name of names.slice()) {
                    if (unsafe { scope_ptr.getMember(sym_name) } != null) { uses_private_member = true; break; }
                }
            }
            if (uses_private_member) {
                const loc = decorators[i].loc;
                const closure = LowerClassContext.makeArrow(p, [], decorators[i], loc);
                const captured = _.capture(p, "_dec", closure);
                _.appendToComputedPropertyChain(p, captured.assign);
                decorators[i] = callExpr(LowerClassContext.useRef(p, captured.ref_val, loc), [], loc, *p.store);
            }
        }
    }

    fn evaluatesKeyBehindClass(prop: Property): bool {
        return prop.flags.contains(PropertyFlags.IS_COMPUTED)
            && prop.ts_decorators.len > 0
            && _.info.analyzeProperty(prop).isMovedField();
    }

    fn visitConstructor(*_, p: *LowerParser, value: *Expr) {
        p.super_ctor = _.super_ctor;
        p.visitExpr(value);
        _.super_ctor = p.super_ctor;
        if (_.ctor != null) {
            if (scope_ptr := p.currentScope()) {
                _.ctor.?.scope = (unsafe { scope_ptr.next_child as usize }) -% 1;
            }
        }
    }

    fn ctorArgs(): []Arg {
        if (_.ctor != null) {
            const func_ptr = _.ctor.?.function;
            return unsafe { func_ptr.args };
        }
        return [];
    }

    fn visitKeyBehindClass(*_, p: *LowerParser, prop: Property, key: *Expr) {
        // The field is assigned in the constructor, and evaluates its key there.
        _.visitMoved(p, _.info.analyzeProperty(prop), key);
    }

    /// Visits what may move into the constructor.
    fn visitMoved(*_, p: *LowerParser, analysis: PropertyAnalysis, expr: *Expr) {
        if (_.ctor != null && !p.willUseRenamer() && analysis.mayMoveInitializerIntoCtor()) {
            let free_names = LowerClassContext.visitAndFindFreeNames(p, expr);
            _.ctor.?.names_used_by_fields.extendSlice(free_names.slice());
        } else {
            p.visitExpr(expr);
        }
    }

    fn visitInitializer(*_, p: *LowerParser, prop: Property, value: *Expr) {
        // An assignment gives no name. Class decorators are told one all the same.
        const analysis = _.info.analyzeProperty(prop);
        if (analysis.isMovedField() && (analysis.decorators == .Experimental || !_.info.has_computed_instance_field)) {
            switch (value.data) {
                .e_class => |cls_ptr| {
                    if (unsafe { cls_ptr.ts_decorators.len == 0 }) p.name_to_keep = null;
                },
                else => {},
            }
        }
        _.visitMoved(p, analysis, value);
    }

    /// Returns the names that `expr` uses and does not declare.
    static fn visitAndFindFreeNames(p: *LowerParser, expr: *Expr): OwnedVec<[]const u8> {
        const outer_active = p.found_symbols_active;
        let outer_saved = OwnedVec<Ref>.init();
        if (outer_active) outer_saved.extendSlice(p.found_symbols.slice());
        p.found_symbols.clear();
        p.found_symbols_active = true;

        p.visitExpr(expr);

        let captured = OwnedVec<Ref>.init();
        captured.extendSlice(p.found_symbols.slice());
        p.found_symbols.clear();
        p.found_symbols_active = outer_active;
        if (outer_active) p.found_symbols.extendSlice(outer_saved.slice());

        let retained = OwnedVec<Ref>.init();
        const scopes = p.open_scopes.slice();
        for (ref_val of captured.slice()) {
            let keep = false;
            if (LowerClassContext.namespaceOf(p, ref_val) != null) {
                keep = true;
            } else {
                const sym_name = p.loadNameFromRef(ref_val);
                let si = scopes.len;
                while (si > 0) {
                    si -= 1;
                    if (member := unsafe { scopes[si].getMember(sym_name) }) {
                        keep = member.ref_val.eql(ref_val);
                        break;
                    }
                }
            }
            if (keep) retained.push(ref_val);
        }
        if (p.found_symbols_active) p.found_symbols.extendSlice(retained.slice());

        let result = OwnedVec<[]const u8>.withCapacity(retained.len());
        for (ref_val of retained.slice()) {
            result.push(p.loadNameFromRef(ref_val));
            if (ns_ref := LowerClassContext.namespaceOf(p, ref_val)) result.push(p.loadNameFromRef(ns_ref));
        }
        return move result;
    }

    /// `N` if `ref_val` is printed as `N.x`.
    static fn namespaceOf(p: *LowerParser, ref_val: Ref): Ref? {
        const idx = ref_val.innerIndex();
        const syms = p.symbols.slice();
        if (idx < syms.len) {
            if (alias := syms[idx].namespace_alias) return alias.namespace_ref;
        }
        return p.exportedNamespaceOf(ref_val);
    }

    /// Rewrites the visited `cls` in place. Its body must be the current scope.
    fn lowerClass(*_, p: *LowerParser, cls: *Class) {
        const loc = _.class_loc;
        if (_.form == .Expression) _.temps_place = _.findTempsPlace(p, cls.*);

        let elements = OwnedVec<Element>.withCapacity(cls.properties.len);
        _.lowerParameterFields(p, *elements);
        if (hasComputedInstanceField(cls.*)) _.info.use_define_for_class_fields = true;

        for (prop of cls.properties) {
            // The parser only keeps these for their decorators.
            if (!isDeclareOrAbstract(prop) || _.info.decorators != .None) {
                elements.push(_.makeElement(prop));
            }
        }
        _.out.properties.reserve(elements.len() + 2);

        let call_static_method_extra_initializers = false;
        let call_instance_method_extra_initializers = false;
        for (elem of elements.slice()) {
            if (elem.analysis.decorators == .Standard && !elem.analysis.isFieldOrAccessor()) {
                if (elem.analysis.side == .Static) call_static_method_extra_initializers = true;
                else call_instance_method_extra_initializers = true;
            }
        }

        let class_decorators_ref: Ref? = null;
        if (_.info.decorators == .Standard) {
            _.decorator_context_ref = _.generateTempRef(p, "_init");
            if (ext := cls.extends_expr) {
                const captured_base = _.capture(p, "_base", ext);
                cls.extends_expr = captured_base.assign;
                _.extends_ref = captured_base.ref_val;
            }
            if (cls.ts_decorators.len > 0) {
                const dec_items = cls.ts_decorators;
                cls.ts_decorators = [];
                const captured_dec = _.capture(p, "_dec", arrayExpr(dec_items, loc, *p.store));
                _.out.prefix.push(exprStmt(captured_dec.assign, *p.store));
                class_decorators_ref = captured_dec.ref_val;
            }
        }

        if (_.info.decorators != .None || cls.has_auto_accessor || !_.out.computed_property_chain.isMissing()) {
            _.hoistComputedProperties(p, elements.sliceMut());
        }
        const static_prologue_index = _.out.properties.len();

        if (call_instance_method_extra_initializers) {
            _.out.instance_members.push(_.runExtraInitializers(p, INSTANCE_METHOD_EXTRA_INITIALIZERS, thisExpr(loc)));
        }
        _.processProperties(p, cls, elements.slice());

        switch (_.info.decorators) {
            .None => {},
            .Standard => _.finishDecorators(p, cls, class_decorators_ref),
            .Experimental => _.finishExperimentalDecorators(p, cls),
        }

        if (call_static_method_extra_initializers) {
            _.out.static_prologue.push(_.runExtraInitializers(p, STATIC_METHOD_EXTRA_INITIALIZERS, thisExpr(loc)));
        }
        if (!_.out.instance_members.isEmpty() && _.ctorShadowsNamesOfMembers(p)) {
            _.moveInstanceMembersIntoMethod(p);
        }
        if (!_.out.static_prologue.isEmpty()) {
            _.out.properties.insert(static_prologue_index, staticBlock(*p.store, _.out.static_prologue.slice(), loc));
        }
        _.insertInitializersIntoConstructor(p, cls.*);

        cls.properties = p.store.props.allocCopy(_.out.properties.slice());
        _.out.properties.clear();
        if (cls.decorators == .StandardToLower) cls.decorators = .Present;
    }

    /// A parameter default, a field initializer or a loop head has no statements of its own.
    /// An arrow cannot hold `await` or `yield`, and in one the class would lose a name that is
    /// only known at run time.
    fn findTempsPlace(p: *LowerParser, cls: Class): TempsPlace {
        let has_own_stmts = false;
        const scopes = p.open_scopes.slice();
        let i = scopes.len;
        while (i > 0) {
            i -= 1;
            const kind = unsafe { scopes[i].kind };
            if (kind == .FunctionArgs) { has_own_stmts = false; break; }
            if (kind == .ClassBody) {
                if (unsafe { scopes[i].forbid_arguments }) { has_own_stmts = false; break; }
            } else if (kind.stopsHoisting()) {
                has_own_stmts = true;
                break;
            }
        }
        const has_class_decorators = _.info.decorators == .Standard && cls.ts_decorators.len > 0;
        const around = p.fn_or_arrow_data_visit;
        let is_blank_name = false;
        if (ntk := _.name_to_keep) is_blank_name = ntk.isBlank();
        if ((has_own_stmts && (!around.is_in_loop_head || around.has_await_or_yield))
            || (is_blank_name && !has_class_decorators))
        {
            return .Statement;
        }
        return .Arrow;
    }

    fn makeElement(prop: Property): Element {
        let key_expr = Expr.EMPTY;
        if (k := prop.key) key_expr = k;
        return Element{
            prop: prop, analysis: _.info.analyzeProperty(prop),
            key_no_side_effects: key_expr, decorators_ref: null,
        };
    }

    /// Populates `this.x = x` for each `constructor(public x)`, and adds the field it declares.
    fn lowerParameterFields(*_, p: *LowerParser, elements: *OwnedVec<Element>) {
        _.out.parameter_fields.clear();
        for (arg of _.ctorArgs()) {
            if (!arg.is_typescript_ctor_field || !arg.binding.is_identifier) continue;
            const ref_val = arg.binding.ref_val;
            const loc = arg.binding.loc;
            const sym_name = p.loadNameFromRef(ref_val);
            p.recordUsageImpl(ref_val, false);
            const lhs = dotExpr(thisExpr(loc), sym_name, loc, *p.store);
            _.out.parameter_fields.push(Expr.assign(lhs, Expr.initIdentifier(ref_val, loc), *p.store));

            if (_.info.use_define_for_class_fields) {
                let field = Property{ key: stringExpr(*p.store, sym_name, loc) };
                if (std.mem.eql(u8, sym_name, "constructor")) field.flags.insert(PropertyFlags.IS_COMPUTED);
                elements.push(_.makeElement(field));
            }
        }
    }

    /// The lists of standard decorators are evaluated in source order with the computed keys,
    /// so a list goes into the next key:
    ///
    ///   class Foo { @a #x = 1; [b()]() {} }
    ///   class Foo { #x = 1; [(_dec = [a], b())]() {} }
    ///
    /// They cannot go into a static block, which has another `this` and does not allow `await`.
    fn hoistComputedProperties(*_, p: *LowerParser, elements: []Element) {
        const loc = _.class_loc;
        let last_key: LastKeyInfo? = null;

        let idx: usize = 0;
        while (idx < elements.len) : (idx += 1) {
            const prop = elements[idx].prop;
            const analysis = elements[idx].analysis;
            let key = Expr.EMPTY;
            if (k := prop.key) { key = k; } else continue;

            if (analysis.decorators == .Standard) {
                const captured_dec = _.capture(p, "_dec", arrayExpr(prop.ts_decorators, loc, *p.store));
                _.appendToComputedPropertyChain(p, captured_dec.assign);
                elements[idx].decorators_ref = captured_dec.ref_val;
            }

            const is_computed = prop.flags.contains(PropertyFlags.IS_COMPUTED)
                && !key.unwrapInlined().isPrimitiveLiteral();
            let has_anon_named_init = false;
            if (init_expr := prop.initializer) has_anon_named_init = init_expr.isAnonymousNamed();

            // Unlike in tsc, the key of a field with an experimental decorator is evaluated behind
            // the class, so `[Foo.KEY]` works.
            const needs_value_of_key = analysis.decorators == .Standard
                || (analysis.decorators == .Experimental && !analysis.isMovedField()
                    && !LowerClassContext.isConstantKey(p, key))
                || analysis.kind == .AutoAccessor
                // `keepField` may have to name the function.
                || (_.info.decorators == .Standard && analysis.side == .Instance && has_anon_named_init);

            const is_captured = is_computed && needs_value_of_key;
            if (is_captured) {
                // As tsc does, an experimental decorator is told the value that was written, such as a number.
                const captured = if (analysis.decorators == .Experimental && analysis.kind != .AutoAccessor)
                    _.capture(p, "_computedKey", key)
                else
                    _.captureKey(p, key);
                _.appendToComputedPropertyChain(p, captured.assign);
                elements[idx].key_no_side_effects = LowerClassContext.useRef(p, captured.ref_val, key.loc);
            }

            if (analysis.isMovedField()) continue;

            // Standard decorators are evaluated inside the class, so any key will do for them.
            const can_hold_chain = is_computed
                || (_.info.decorators == .Standard && analysis.private_ref == null && analysis.kind != .Constructor);
            if (can_hold_chain) {
                const chain = _.out.computed_property_chain;
                _.out.computed_property_chain = Expr.EMPTY;
                if (is_captured) {
                    elements[idx].prop.key = chain;
                } else if (!chain.isMissing()) {
                    elements[idx].prop.key = chain.joinWithComma(key, *p.store);
                    elements[idx].prop.flags.insert(PropertyFlags.IS_COMPUTED);
                }
                last_key = LastKeyInfo{ element_index: idx, before: chain, must_capture: is_computed && !is_captured };
            }
        }

        const trailing_chain = _.out.computed_property_chain;
        _.out.computed_property_chain = Expr.EMPTY;
        if (trailing_chain.isMissing()) return;

        // `[(_a = a(), chain, _a)]() {}`
        if (lk := last_key) {
            let before = lk.before;
            let key = elements[lk.element_index].key_no_side_effects;
            if (lk.must_capture) {
                const captured_k = _.captureKey(p, key);
                before = before.joinWithComma(captured_k.assign, *p.store);
                key = LowerClassContext.useRef(p, captured_k.ref_val, key.loc);
            }
            elements[lk.element_index].prop.key = before.joinWithComma(trailing_chain, *p.store).joinWithComma(key, *p.store);
            elements[lk.element_index].prop.flags.insert(PropertyFlags.IS_COMPUTED);
            return;
        }

        // `static [(chain, "__keys")]`, deleted before anything can see it.
        const keys_str = stringExpr(*p.store, "__keys", loc);
        _.out.properties.push(Property{
            key: trailing_chain.joinWithComma(keys_str, *p.store),
            flags: PropertyFlags.fromBits(PropertyFlags.IS_STATIC | PropertyFlags.IS_COMPUTED),
        });
        _.out.static_prologue.push(deleteExpr(memberExpr(thisExpr(loc), keys_str, *p.store), *p.store));
    }

    /// `_computedKey = Reflect.ownKeys({ [key]: 0 })[0]`, so that each later use has the same
    /// property key. Not a runtime helper: an undecorated `accessor` is printed without imports.
    /// Where the file has a `Reflect` of its own, such as the class, the key stays as it is.
    fn captureKey(*_, p: *LowerParser, key: Expr): CapturedTemp {
        if (sym := p.symbolInScope("Reflect")) {
            if (sym.kind != .Unbound) return _.capture(p, "_computedKey", key);
        }
        const loc = key.loc;
        const reflect_expr = Expr.initIdentifier(p.findSymbol(loc, "Reflect").ref_val, loc);
        const entries: [1]KeyValueEntry = [ KeyValueEntry{ key: key, value: numberExpr(0, loc) } ];
        const holder = objectExpr(entries[0..], loc, *p.store);
        const call_args: [1]Expr = [ holder ];
        const keys = callExpr(dotExpr(reflect_expr, "ownKeys", loc, *p.store), call_args[0..], loc, *p.store);
        return _.capture(p, "_computedKey", memberExpr(keys, numberExpr(0, loc), *p.store));
    }

    /// Whether evaluating the key again gives the same value.
    static fn isConstantKey(p: *LowerParser, key: Expr): bool {
        switch (key.data) {
            .e_identifier => |ref_val| {
                const idx = ref_val.innerIndex();
                const syms = p.symbols.slice();
                if (idx < syms.len && syms[idx].kind == .Constant) return true;
            },
            else => {},
        }
        return p.isSymbolInstance(key);
    }

    /// `(_computedKey ??= [key])[0]`: an instance can be made before the decorators of the class
    /// run, and the key can be null or undefined.
    static fn evaluateOnce(p: *LowerParser, ref_val: Ref, key: Expr): Expr {
        const items: [1]Expr = [ key ];
        const bin_node = p.store.binaries.allocOne(BinaryExpr{
            op: .BinNullishCoalescingAssign,
            left: LowerClassContext.useRef(p, ref_val, key.loc),
            right: arrayExpr(items[0..], key.loc, *p.store),
        });
        return memberExpr(Expr.init(ExprData{ e_binary: bin_node }, key.loc), numberExpr(0, key.loc), *p.store);
    }

    fn appendToComputedPropertyChain(*_, p: *LowerParser, expr: Expr) {
        _.out.computed_property_chain = _.out.computed_property_chain.joinWithComma(expr, *p.store);
    }

    fn processProperties(*_, p: *LowerParser, cls: *Class, elements: []const Element) {
        // `__decorateElement` numbers fields and accessors in the order it is called.
        for (elem of elements) {
            if (elem.analysis.decorators == .Standard && elem.analysis.isFieldOrAccessor()) {
                let k = elem.analysis.decoratorOrder() + 1;
                while (k < 4) : (k += 1) { _.next_initializer_index[k] += 1; }
            }
        }

        for (elem of elements) {
            const analysis = elem.analysis;
            let key = elem.key_no_side_effects;
            let prop = elem.prop;
            prop.ts_decorators = [];

            if (analysis.decorators == .Experimental) {
                let decorator_key = key;
                if (analysis.isMovedField() && !analysis.should_omit_field_initializer
                    && prop.flags.contains(PropertyFlags.IS_COMPUTED)
                    && !key.unwrapInlined().isPrimitiveLiteral()
                    && !LowerClassContext.isConstantKey(p, key))
                {
                    const tmp_ref = _.generateTempRef(p, "_computedKey");
                    decorator_key = LowerClassContext.evaluateOnce(p, tmp_ref, key);
                    key = LowerClassContext.evaluateOnce(p, tmp_ref, key);
                }
                _.lowerExperimentalDecorators(p, cls, elem, decorator_key);
            }

            if (dec_ref := elem.decorators_ref) {
                _.lowerDecoratedElement(p, prop, analysis, key, dec_ref);
            } else if (analysis.kind == .AutoAccessor) {
                _.rewriteAutoAccessorToGetSet(p, cls, prop, analysis, key);
            } else if (analysis.kind == .Field) {
                _.lowerField(p, cls, prop, analysis, key);
            } else {
                _.out.properties.push(prop);
            }
        }
    }

    fn lowerField(*_, p: *LowerParser, cls: *Class, prop_in: Property, analysis: PropertyAnalysis, key: Expr) {
        if (!analysis.must_lower_field) { _.keepField(p, prop_in, analysis, key); return; }
        let prop = prop_in;
        const initializer = prop.initializer;
        prop.initializer = null;

        let is_private_key = false;
        switch (key.data) { .e_private_identifier => { is_private_key = true; }, else => {} }
        if (is_private_key) { prop.kind = .Normal; _.out.properties.push(prop); }

        if (value := initializer) {
            if (!analysis.should_omit_field_initializer) {
                if (analysis.side == .Instance) {
                    const lhs = memberExpr(thisExpr(key.loc), key, *p.store);
                    _.out.instance_members.push(Expr.assign(lhs, value, *p.store));
                } else {
                    const lhs = memberExpr(_.outerClassName(p, cls), key, *p.store);
                    _.out.suffix.push(Expr.assign(lhs, value, *p.store));
                }
            }
        }
    }

    /// `x = 1` => `x = (instance members so far, 1)`
    fn keepField(*_, p: *LowerParser, prop_in: Property, analysis: PropertyAnalysis, key: Expr) {
        let prop = prop_in;
        prop.kind = .Normal;
        // A field with an experimental decorator waits: its setter may use any other field.
        if (_.info.decorators == .Standard && analysis.side == .Instance && !_.out.instance_members.isEmpty()) {
            if (value := prop.initializer) {
                _.out.instance_members.push(LowerClassContext.keepFunctionName(p, value, key));
            } else {
                _.out.instance_members.push(undefinedExpr(_.class_loc));
            }
            prop.initializer = joinAllWithComma(_.out.instance_members.slice(), *p.store);
            _.out.instance_members.clear();
        }
        _.out.properties.push(prop);
    }

    fn appendMember(*_, store: *ClassAstStore, analysis: PropertyAnalysis, expr: Expr) {
        if (analysis.side == .Instance) {
            _.out.instance_members.push(expr);
        } else {
            const exprs: [1]Expr = [ expr ];
            _.out.properties.push(staticBlock(store, exprs[0..], expr.loc));
        }
    }

    /// `{ key: value }[key]` names an anonymous function or class as the field would have.
    static fn keepFunctionName(p: *LowerParser, value: Expr, key: Expr): Expr {
        if (!value.isAnonymousNamed()) return value;
        const named_key = LowerClassContext.nameOfKey(p, key);
        const entries: [1]KeyValueEntry = [ KeyValueEntry{ key: named_key, value: value } ];
        return memberExpr(objectExpr(entries[0..], value.loc, *p.store), named_key, *p.store);
    }

    /// Before Bun 1.5, `bun run` folds `{ key: value }.key`, unless the object has a second property.
    static fn keepNameInOutput(p: *LowerParser, value: Expr, key: Expr): Expr {
        if (p.options.commonjs_at_runtime || !value.isAnonymousNamed()) {
            return LowerClassContext.keepFunctionName(p, value, key);
        }
        const named_key = LowerClassContext.nameOfKey(p, key);
        const loc = value.loc;
        const entries: [2]KeyValueEntry = [
            KeyValueEntry{ key: stringExpr(*p.store, "_", loc), value: numberExpr(0, loc) },
            KeyValueEntry{ key: named_key, value: value },
        ];
        return memberExpr(objectExpr(entries[0..], loc, *p.store), named_key, *p.store);
    }

    static fn nameOfKey(p: *LowerParser, key: Expr): Expr {
        switch (key.data) {
            .e_private_identifier => |priv_ref| return stringExpr(*p.store, p.loadNameFromRef(priv_ref), key.loc),
            else => return key,
        }
    }

    /// Always a valid identifier.
    static fn propertyNameHint(p: *LowerParser, key: Expr): []const u8 {
        switch (key.data) {
            .e_string => |s| return if (s.is_utf8 && isIdentifier(s.data)) s.data else "_",
            .e_private_identifier => |priv_ref| {
                const raw = p.loadNameFromRef(priv_ref);
                return if (raw.len > 1) raw[1..] else "_";
            },
            else => return "_",
        }
    }

    /// `accessor x = 1` => `#x = 1; get x() { return this.#x } set x(_val) { this.#x = _val }`
    fn rewriteAutoAccessorToGetSet(
        *_, p: *LowerParser, cls: *Class, prop: Property, analysis: PropertyAnalysis, key: Expr,
    ) {
        const loc = _.class_loc;
        // Only the minifier renames `#private` names.
        const hint = LowerClassContext.propertyNameHint(p, key);
        let sym_name: []const u8 = p.store.bytes.concat2("#", hint);
        while (std.mem.eql(u8, sym_name, "#constructor") || p.symbolInScope(sym_name) != null) {
            _.auto_accessor_count += 1;
            let num_buf: [24]u8 = undefined;
            sym_name = p.store.bytes.concat3("#", hint, formatU32(_.auto_accessor_count, num_buf[0..]));
        }

        const kind: SymbolKind = if (analysis.side == .Static) .PrivateStaticField else .PrivateField;
        const ref_val = p.newSymbol(kind, sym_name);
        if (scope_ptr := p.currentScope()) { unsafe { scope_ptr.putMember(sym_name, ref_val, loc); } }
        p.recordDeclaredSymbol(ref_val);

        const storage_key = LowerClassContext.usePrivate(p, ref_val, loc);
        let storage_init: Expr? = null;
        if (init_val := prop.initializer) storage_init = LowerClassContext.keepFunctionName(p, init_val, key);
        const storage = Property{
            key: storage_key, initializer: storage_init, flags: prop.flags.bitAnd(PropertyFlags.IS_STATIC),
        };
        _.lowerField(p, cls, storage, analysis, storage_key);

        const get_val = memberExpr(thisExpr(loc), LowerClassContext.usePrivate(p, ref_val, loc), *p.store);
        _.pushGetter(p, prop, get_val);

        const set_target = memberExpr(thisExpr(loc), LowerClassContext.usePrivate(p, ref_val, loc), *p.store);
        let setter_like = prop;
        setter_like.key = key;
        _.pushSetterAssign(p, setter_like, loc, set_target);
    }

    /// `get key() { return value }`, with the key and the modifiers of `like`.
    fn pushGetter(*_, p: *LowerParser, like: Property, value: Expr) {
        const body: [1]Stmt = [ returnStmt(value, *p.store) ];
        _.out.properties.push(Property{
            kind: .Get, key: like.key, flags: like.flags.bitOr(PropertyFlags.IS_METHOD),
            value: LowerClassContext.makeFunction(p, [], body[0..], value.loc),
        });
    }

    /// `set key(_val) { target = _val }`, with the key and modifiers of `like`.
    fn pushSetterAssign(*_, p: *LowerParser, like: Property, loc: Loc, target: Expr) {
        const arg_ref = LowerClassContext.generateArg(p, "_val");
        const body: [1]Stmt = [ exprStmt(Expr.assign(target, LowerClassContext.useRef(p, arg_ref, loc), *p.store), *p.store) ];
        const arg_refs: [1]Ref = [ arg_ref ];
        _.out.properties.push(Property{
            kind: .Set, key: like.key, flags: like.flags.bitOr(PropertyFlags.IS_METHOD),
            value: LowerClassContext.makeFunction(p, arg_refs[0..], body[0..], loc),
        });
    }

    /// `set key(_val) { callee.call(this, _val) }`, with the key and modifiers of `like`.
    fn pushSetterCallOnThis(*_, p: *LowerParser, like: Property, loc: Loc, callee: Expr) {
        const arg_ref = LowerClassContext.generateArg(p, "_val");
        const body: [1]Stmt = [ exprStmt(callOnThis(callee, LowerClassContext.useRef(p, arg_ref, loc), *p.store), *p.store) ];
        const arg_refs: [1]Ref = [ arg_ref ];
        _.out.properties.push(Property{
            kind: .Set, key: like.key, flags: like.flags.bitOr(PropertyFlags.IS_METHOD),
            value: LowerClassContext.makeFunction(p, arg_refs[0..], body[0..], loc),
        });
    }

    /// `__legacyDecorateClassTS([decorators], Foo.prototype, key, descriptor)`
    fn lowerExperimentalDecorators(*_, p: *LowerParser, cls: *Class, elem: Element, key: Expr) {
        const prop = elem.prop;
        const loc = key.loc;
        let values = LowerClassContext.mergeParameterDecorators(p, prop.ts_decorators, argsOf(prop));
        if (p.options.emit_decorator_metadata) p.emitDecoratorMetadataForProp(prop, *values, loc);

        // `null` tells the helper to look the descriptor up.
        const descriptor = if (elem.analysis.kind == .Field) undefinedExpr(loc) else Expr.init(.e_null, loc);
        const outer_name = _.outerClassName(p, cls);
        const target = if (elem.analysis.side == .Static) outer_name else dotExpr(outer_name, "prototype", loc, *p.store);
        const call_args: [4]Expr = [ arrayExpr(values.slice(), loc, *p.store), target, key, descriptor ];
        const call_node = LowerClassContext.callRuntime(p, loc, "__legacyDecorateClassTS", call_args[0..]);
        if (elem.analysis.side == .Static) _.out.static_experimental_decorators.push(call_node);
        else _.out.instance_experimental_decorators.push(call_node);
    }

    static fn mergeParameterDecorators(p: *LowerParser, decorators: []const Expr, args: []Arg): OwnedVec<Expr> {
        let values = OwnedVec<Expr>.withCapacity(decorators.len);
        values.extendSlice(decorators);
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            const param_decs = args[i].ts_decorators;
            args[i].ts_decorators = [];
            for (dec_expr of param_decs) {
                const dec_loc = dec_expr.loc;
                const call_args: [2]Expr = [ numberExpr(i, dec_loc), dec_expr ];
                values.push(LowerClassContext.callRuntime(p, dec_loc, "__legacyDecorateParamTS", call_args[0..]));
            }
        }
        return move values;
    }

    fn finishExperimentalDecorators(*_, p: *LowerParser, cls: *Class) {
        const loc = _.class_loc;
        // tsc applies them in this order.
        _.out.suffix.extendSlice(_.out.instance_experimental_decorators.slice());
        _.out.suffix.extendSlice(_.out.static_experimental_decorators.slice());

        const args = _.ctorArgs();
        const class_decs = cls.ts_decorators;
        cls.ts_decorators = [];
        let values = LowerClassContext.mergeParameterDecorators(p, class_decs, args);
        if (values.isEmpty()) return;
        if (p.options.emit_decorator_metadata && _.ctor != null) values.push(p.paramTypesMetadata(args, loc));

        const call_args: [2]Expr = [ arrayExpr(values.slice(), loc, *p.store), _.outerClassName(p, cls) ];
        const value = LowerClassContext.callRuntime(p, loc, "__legacyDecorateClassTS", call_args[0..]);
        _.out.suffix.push(Expr.assign(_.outerClassName(p, cls), value, *p.store));
    }

    fn buildDecorateElement(
        p: *LowerParser, context_ref: Ref, analysis: PropertyAnalysis, key_name: Expr,
        decorators_ref: Ref, rest: []const Expr, loc: Loc,
    ): Expr {
        let args = OwnedVec<Expr>.withCapacity(4 + rest.len);
        args.push(LowerClassContext.useRef(p, context_ref, loc));
        args.push(numberExpr(analysis.decoratorFlags(), loc));
        args.push(key_name);
        args.push(LowerClassContext.useRef(p, decorators_ref, loc));
        args.extendSlice(rest);
        return LowerClassContext.callRuntime(p, loc, "__decorateElement", args.slice());
    }

    fn lowerDecoratedElement(
        *_, p: *LowerParser, prop_in: Property, analysis: PropertyAnalysis, key: Expr, decorators_ref: Ref,
    ) {
        let prop = prop_in;
        const loc = _.class_loc;
        const order = analysis.decoratorOrder();
        const hint = LowerClassContext.propertyNameHint(p, key);
        const key_name = LowerClassContext.nameOfKey(p, key);
        const context_ref = _.decorator_context_ref;

        if (!analysis.isFieldOrAccessor()) {
            let element_expr = Expr.EMPTY;
            if (priv_ref := analysis.private_ref) {
                const fn_ref = _.generateTempRef(p, p.store.bytes.concat3("_", hint, "_fn"));
                const function_expr = _.lowerPrivateMethod(p, prop, analysis, hint, fn_ref);
                const rest: [2]Expr = [ LowerClassContext.privateAccess(p, priv_ref, analysis), function_expr ];
                const dec_call = _.buildDecorateElement(p, context_ref, analysis, key_name, decorators_ref, rest[0..], loc);
                element_expr = Expr.assign(LowerClassContext.useRef(p, fn_ref, loc), dec_call, *p.store);
            } else {
                _.out.properties.push(prop);
                const rest: [1]Expr = [ thisExpr(loc) ];
                element_expr = _.buildDecorateElement(p, context_ref, analysis, key_name, decorators_ref, rest[0..], loc);
            }
            _.out.pushDecoratorElement(order, element_expr);
            return;
        }

        const index = FIRST_FIELD_INITIALIZERS + 2 * _.next_initializer_index[order];
        _.next_initializer_index[order] += 1;

        let init_args = OwnedVec<Expr>.withCapacity(4);
        init_args.push(LowerClassContext.useRef(p, context_ref, loc));
        init_args.push(numberExpr(index << 1, loc));
        init_args.push(thisExpr(loc));
        if (init_val := prop.initializer) init_args.push(LowerClassContext.keepFunctionName(p, init_val, key));
        const value = LowerClassContext.callRuntime(p, loc, "__runInitializers", init_args.slice());

        let element_expr = Expr.EMPTY;
        if (analysis.kind == .Field) {
            prop.initializer = value;
            _.keepField(p, prop, analysis, key);
            let target = thisExpr(loc);
            if (priv_ref := analysis.private_ref) target = LowerClassContext.privateAccess(p, priv_ref, analysis);
            const rest: [1]Expr = [ target ];
            element_expr = _.buildDecorateElement(p, context_ref, analysis, key_name, decorators_ref, rest[0..], loc);
        } else {
            // `__decorateElement` makes the getter and the setter, from a `WeakMap`.
            const captured_storage = _.capture(p, p.store.bytes.concat2("_", hint), LowerClassContext.newWeakMap(p, loc));
            _.out.static_prologue.push(captured_storage.assign);
            const storage = LowerClassContext.useRef(p, captured_storage.ref_val, loc);

            if (analysis.private_ref == null) {
                // This one evaluates the key and keeps the place of the property.
                const get_args: [2]Expr = [ thisExpr(loc), storage ];
                _.pushGetter(p, prop, LowerClassContext.callRuntime(p, loc, "__privateGet", get_args[0..]));
                const rest: [2]Expr = [ thisExpr(loc), storage ];
                element_expr = _.buildDecorateElement(p, context_ref, analysis, key_name, decorators_ref, rest[0..], loc);
            } else {
                const rest: [2]Expr = [ storage, storage ];
                const dec_call = _.buildDecorateElement(p, context_ref, analysis, key_name, decorators_ref, rest[0..], loc);
                const captured_acc = _.capture(p, p.store.bytes.concat3("_", hint, "_acc"), dec_call);
                const unmapped_prop = unmapped(prop);
                const descriptor = LowerClassContext.useRef(p, captured_acc.ref_val, UNMAPPED);
                _.pushGetter(p, unmapped_prop, callOnThis(dotExpr(descriptor, "get", UNMAPPED, *p.store), null, *p.store));
                _.pushSetterCallOnThis(p, unmapped_prop, UNMAPPED, dotExpr(descriptor, "set", UNMAPPED, *p.store));
                element_expr = captured_acc.assign;
            }

            const add_args: [3]Expr = [ thisExpr(loc), storage, value ];
            _.appendMember(*p.store, analysis, LowerClassContext.callRuntime(p, loc, "__privateAdd", add_args[0..]));
        }
        _.out.pushDecoratorElement(order, element_expr);
        _.appendMember(*p.store, analysis, _.runExtraInitializers(p, index + 1, thisExpr(loc)));
    }

    /// A `#private` method cannot be replaced, so the name becomes an accessor for `fn_ref`.
    /// Returns the function as written, which is defined as a public method to keep its `super`:
    ///
    ///   static { _m = this.prototype["@#m"]; delete this.prototype["@#m"] }
    ///   "@#m"() {}
    ///   get #m() { return _m_fn }
    fn lowerPrivateMethod(
        *_, p: *LowerParser, prop: Property, analysis: PropertyAnalysis, hint: []const u8, fn_ref: Ref,
    ): Expr {
        const loc = _.class_loc;
        let prefix: []const u8 = "@#";
        if (analysis.kind == .Getter) prefix = "@get #";
        else if (analysis.kind == .Setter) prefix = "@set #";

        const sym_name = p.store.bytes.concat2(prefix, hint);
        let public_prop = prop;
        public_prop.kind = .Normal;
        if (k := prop.key) public_prop.key = stringExpr(*p.store, sym_name, k.loc);
        _.out.properties.push(public_prop);

        const method_1 = if (analysis.side == .Static)
            memberExpr(thisExpr(loc), stringExpr(*p.store, sym_name, loc), *p.store)
        else
            memberExpr(dotExpr(thisExpr(loc), "prototype", loc, *p.store), stringExpr(*p.store, sym_name, loc), *p.store);
        const captured_method = _.capture(p, p.store.bytes.concat2("_", hint), method_1);
        _.out.static_prologue.push(captured_method.assign);

        const method_2 = if (analysis.side == .Static)
            memberExpr(thisExpr(loc), stringExpr(*p.store, sym_name, loc), *p.store)
        else
            memberExpr(dotExpr(thisExpr(loc), "prototype", loc, *p.store), stringExpr(*p.store, sym_name, loc), *p.store);
        _.out.static_prologue.push(deleteExpr(method_2, *p.store));

        const unmapped_prop = unmapped(prop);
        const func_expr = LowerClassContext.useRef(p, fn_ref, UNMAPPED);
        if (analysis.kind == .Getter) {
            _.pushGetter(p, unmapped_prop, callOnThis(func_expr, null, *p.store));
        } else if (analysis.kind == .Setter) {
            _.pushSetterCallOnThis(p, unmapped_prop, UNMAPPED, func_expr);
        } else {
            _.pushGetter(p, unmapped_prop, func_expr);
        }
        return LowerClassContext.useRef(p, captured_method.ref_val, loc);
    }

    /// `__decorateElement` reaches a `#private` member through the methods of a `WeakMap`:
    /// `{ has: _obj => #x in _obj, get: _obj => _obj.#x, set: (_obj, _val) => _obj.#x = _val }`
    static fn privateAccess(p: *LowerParser, private_ref: Ref, analysis: PropertyAnalysis): Expr {
        const loc = UNMAPPED;
        const object_ref = LowerClassContext.generateArg(p, "_obj");
        const priv_name = LowerClassContext.usePrivate(p, private_ref, loc);
        const target = LowerClassContext.useRef(p, object_ref, loc);

        const has_bin = p.store.binaries.allocOne(BinaryExpr{ op: .BinIn, left: priv_name, right: target });
        const obj_args: [1]Ref = [ object_ref ];
        const has_fn = LowerClassContext.makeArrow(p, obj_args[0..], Expr.init(ExprData{ e_binary: has_bin }, loc), loc);
        if (analysis.kind != .Field) {
            const methods_1: [1]Expr = [ has_fn ];
            return accessObject(*p.store, methods_1[0..], loc);
        }

        const get_fn = LowerClassContext.makeArrow(p, obj_args[0..], memberExpr(target, priv_name, *p.store), loc);
        const value_ref = LowerClassContext.generateArg(p, "_val");
        const set_expr = Expr.assign(memberExpr(target, priv_name, *p.store), LowerClassContext.useRef(p, value_ref, loc), *p.store);
        const set_args: [2]Ref = [ object_ref, value_ref ];
        const set_fn = LowerClassContext.makeArrow(p, set_args[0..], set_expr, loc);
        const methods_3: [3]Expr = [ has_fn, get_fn, set_fn ];
        return accessObject(*p.store, methods_3[0..], loc);
    }

    fn runExtraInitializers(p: *LowerParser, index: usize, target: Expr): Expr {
        const loc = _.class_loc;
        const call_args: [3]Expr = [ LowerClassContext.useRef(p, _.decorator_context_ref, loc), numberExpr((index << 1) | 1, loc), target ];
        return LowerClassContext.callRuntime(p, loc, "__runInitializers", call_args[0..]);
    }

    /// Standard decorators are applied before the first static field is defined.
    fn finishDecorators(*_, p: *LowerParser, cls: *Class, class_decorators_ref: Ref?) {
        const loc = _.class_loc;
        const context = LowerClassContext.useRef(p, _.decorator_context_ref, loc);
        let base = undefinedExpr(loc);
        if (ext_ref := _.extends_ref) base = LowerClassContext.useRef(p, ext_ref, loc);
        const start_args: [1]Expr = [ base ];
        _.out.static_prologue.push(Expr.assign(context, LowerClassContext.callRuntime(p, loc, "__decoratorStart", start_args[0..]), *p.store));

        let order: usize = 0;
        while (order < 4) : (order += 1) { _.out.static_prologue.extendSlice(_.out.decoratorElementsSlice(order)); }

        let decorators_ref = Ref.none();
        if (dr := class_decorators_ref) {
            decorators_ref = dr;
        } else {
            const meta_args: [2]Expr = [ context, thisExpr(loc) ];
            _.out.static_prologue.push(LowerClassContext.callRuntime(p, loc, "__decoratorMetadata", meta_args[0..]));
            return;
        }

        const class_ref = if (inner_ref := _.inner_class_name_ref)
            _.declareTempRef(p, inner_ref)
        else
            _.generateTempRef(p, "_class");
        _.decorated_class_ref = class_ref;
        const decorated = LowerClassContext.useRef(p, class_ref, loc);

        let name_str = EString{};
        if (ntk := _.name_to_keep) name_str = ntk.shallowClone();
        const dec_args: [5]Expr = [
            context, numberExpr(0, loc), Expr.init(ExprData{ e_string: name_str }, loc),
            LowerClassContext.useRef(p, decorators_ref, loc), thisExpr(loc),
        ];
        _.out.static_prologue.push(Expr.assign(decorated, LowerClassContext.callRuntime(p, loc, "__decorateElement", dec_args[0..]), *p.store));

        if (_.form == .Declaration) {
            const outer_name = _.outerClassName(p, cls);
            _.out.suffix.push(Expr.assign(outer_name, LowerClassContext.useRef(p, class_ref, outer_name.loc), *p.store));
        }
        _.out.suffix.push(_.runExtraInitializers(p, CLASS_EXTRA_INITIALIZERS, decorated));
    }

    /// Only for a statement. `export default class {}` gets a name.
    fn outerClassName(p: *LowerParser, cls: *Class): Expr {
        if (cls.class_name == null) cls.class_name = LocRef{ loc: _.class_loc, ref_val: _.default_name };
        const name_ref = cls.class_name.?;
        return LowerClassContext.useRef(p, name_ref.ref_val, name_ref.loc);
    }

    fn insertInitializersIntoConstructor(*_, p: *LowerParser, cls: Class) {
        if (_.out.instance_members.isEmpty() && _.out.parameter_fields.isEmpty() && _.super_ctor == null) return;

        let stmts = OwnedVec<Stmt>.withCapacity(_.out.instance_members.len() + _.out.parameter_fields.len() + 2);
        // Fields are defined before the constructor assigns anything.
        if (_.info.use_define_for_class_fields) {
            for (expr of _.out.instance_members.slice()) { stmts.push(exprStmt(expr, *p.store)); }
            for (expr of _.out.parameter_fields.slice()) { stmts.push(exprStmt(expr, *p.store)); }
        } else {
            for (expr of _.out.parameter_fields.slice()) { stmts.push(exprStmt(expr, *p.store)); }
            for (expr of _.out.instance_members.slice()) { stmts.push(exprStmt(expr, *p.store)); }
        }

        if (_.ctor != null) {
            const func_ptr = _.ctor.?.function;
            _.insertStmtsAfterSuperCall(p, unsafe { &func_ptr.body }, move stmts);
        } else {
            const loc = _.class_loc;
            if (cls.extends_expr != null) {
                const arguments_ref = p.newSymbol(.Unbound, ARGUMENTS_STR);
                if (scope_ptr := p.currentScope()) { unsafe { scope_ptr.generated.push(arguments_ref); } }
                stmts.insert(0, callSuperWith(Expr.initIdentifier(arguments_ref, loc), *p.store));
            }
            _.out.properties.insert(0, Property{
                key: stringExpr(*p.store, "constructor", loc),
                value: LowerClassContext.makeFunction(p, [], stmts.slice(), loc),
                flags: PropertyFlags.fromBits(PropertyFlags.IS_METHOD),
            });
        }
    }

    /// Whether what moves into the constructor could read a variable of the constructor instead of
    /// the outer one.
    fn ctorShadowsNamesOfMembers(p: *LowerParser): bool {
        // A renamer tells the two apart.
        if (p.willUseRenamer() || _.ctor == null) return false;
        const ctor_scope_idx = _.ctor.?.scope;
        const used_names = _.ctor.?.names_used_by_fields.slice();
        if (used_names.len == 0) return false;

        let cur_scope_ptr: *Scope! = undefined;
        if (sp := p.currentScope()) { cur_scope_ptr = sp; } else return false;

        let args_scope_ptr: *Scope! = undefined;
        if (co := unsafe { cur_scope_ptr.children.get(ctor_scope_idx) }) {
            if (ap := co) { args_scope_ptr = ap; } else return false;
        } else return false;

        for (child_entry of unsafe { args_scope_ptr.children.slice() }) {
            if (body_scope := child_entry) {
                if (unsafe { body_scope.kind == .FunctionBody }) {
                    for (sym_name of used_names) {
                        // Only a computed key can use `arguments`, and a method has its own too.
                        if (std.mem.eql(u8, sym_name, ARGUMENTS_STR)) continue;
                        if (unsafe { body_scope.getMember(sym_name) } != null) return true;
                    }
                }
            }
        }
        for (sym_name of used_names) {
            if (std.mem.eql(u8, sym_name, ARGUMENTS_STR)) continue;
            if (unsafe { args_scope_ptr.getMember(sym_name) } != null) return true;
        }
        return false;
    }

    /// `constructor(a) {} @dec accessor x = a` =>
    ///
    ///   static { _init_fn = this.prototype["@init"]; delete this.prototype["@init"] }
    ///   constructor(a) { _init_fn.call(this) }
    ///   "@init"() { __privateAdd(this, _x, a) }
    ///
    /// The method has the `this` and the `super` of the constructor, and none of its variables.
    /// It is not a `#private` one, which an object that `super()` returns again cannot get twice.
    fn moveInstanceMembersIntoMethod(*_, p: *LowerParser) {
        const loc = _.class_loc;
        let stmts = OwnedVec<Stmt>.withCapacity(_.out.instance_members.len());
        for (expr of _.out.instance_members.slice()) { stmts.push(exprStmt(expr, *p.store)); }
        _.out.instance_members.clear();

        _.out.properties.push(Property{
            key: stringExpr(*p.store, "@init", loc),
            value: LowerClassContext.makeFunction(p, [], stmts.slice(), loc),
            flags: PropertyFlags.fromBits(PropertyFlags.IS_METHOD),
        });
        const method_1 = memberExpr(dotExpr(thisExpr(loc), "prototype", loc, *p.store), stringExpr(*p.store, "@init", loc), *p.store);
        const captured = _.capture(p, "_init_fn", method_1);
        const method_2 = memberExpr(dotExpr(thisExpr(loc), "prototype", loc, *p.store), stringExpr(*p.store, "@init", loc), *p.store);
        // A class decorator can already create an instance.
        _.out.static_prologue.insert(0, captured.assign);
        _.out.static_prologue.insert(1, deleteExpr(method_2, *p.store));
        _.out.instance_members.push(callOnThis(LowerClassContext.useRef(p, captured.ref_val, loc), null, *p.store));
    }

    /// There is no `this` until `super()` returns.
    fn insertStmtsAfterSuperCall(*_, p: *LowerParser, body: *FnBody!, move stmts_in: OwnedVec<Stmt>) {
        let stmts = move stmts_in;
        const loc = unsafe { body.loc };

        // With only dead calls, esbuild starts the body with `stmts`, which throws.
        let super_ctor = SuperCtor{};
        let has_called_super = false;
        if (sc := _.super_ctor) {
            if (sc.is_called) { super_ctor = sc; has_called_super = true; }
        }
        if (!has_called_super) { insertAfterDirectives(*p.store, body, stmts.slice()); return; }

        // It's likely that there's only one call, at the top level of the body.
        const sym_idx = super_ctor.ref_val.innerIndex();
        const syms = p.symbols.slice();
        const use_count: u32 = if (sym_idx < syms.len) syms[sym_idx].use_count_estimate else 0;
        if (use_count == 1 && insertAfterTopLevelSuperCall(*p.store, body, super_ctor.ref_val, stmts.slice())) {
            p.ignoreUsage(super_ctor.ref_val);
            return;
        }

        // With nothing to insert after all, the calls are printed as they were written.
        if (stmts.isEmpty()) {
            let syms_mut = p.symbols.sliceMut();
            if (sym_idx < syms_mut.len) {
                syms_mut[sym_idx].kind = .Unbound;
                syms_mut[sym_idx].original_name = "super";
            }
            return;
        }

        // `var __super = (...args) => { super(...args); stmts; return this }`
        const args_ref = p.newSymbol(.Other, p.tempVarName("args"));
        if (scope_ptr := p.currentScope()) {
            unsafe { scope_ptr.generated.push(args_ref); scope_ptr.generated.push(super_ctor.ref_val); }
        }
        p.recordUsage(super_ctor.ref_val);
        stmts.insert(0, callSuperWith(LowerClassContext.useRef(p, args_ref, loc), *p.store));
        stmts.push(returnStmt(thisExpr(loc), *p.store));

        const arg_refs: [1]Ref = [ args_ref ];
        const shim_arrow = p.store.arrows.allocOne(ArrowExpr{
            args: LowerClassContext.makeArgs(p, arg_refs[0..], loc),
            has_rest_arg: true,
            body: FnBody{ loc: loc, stmts: p.store.stmts.allocCopy(stmts.slice()) },
            prefer_expr: false,
        });
        const decl_arr: [1]Decl = [
            Decl{ binding: LowerClassContext.makeBinding(super_ctor.ref_val, loc), value: Expr.init(ExprData{ e_arrow: shim_arrow }, loc) },
        ];
        const local_node = p.store.s_locals.allocOne(SLocal{ kind: .KVar, decls: p.store.decls.allocCopy(decl_arr[0..]) });
        const local_stmts: [1]Stmt = [ Stmt.init(StmtData{ s_local: local_node }, loc) ];
        insertAfterDirectives(*p.store, body, local_stmts[0..]);
    }

    /// Appends `stmt`, which declares the class, and the code around it.
    fn finishStmt(p: *LowerParser, stmt: Stmt, stmts: *OwnedVec<Stmt>) {
        if (decl := _.tempsDeclaration(p)) stmts.push(decl);
        stmts.extendSlice(_.out.prefix.slice());
        stmts.push(stmt);
        for (expr of _.out.suffix.slice()) { stmts.push(exprStmt(expr, *p.store)); }
    }

    fn finishExpr(p: *LowerParser, class_expr: Expr): Expr {
        const loc = _.class_loc;
        let decorated: Expr? = null;
        if (dec_cls_ref := _.decorated_class_ref) decorated = LowerClassContext.useRef(p, dec_cls_ref, loc);

        let value = Expr.EMPTY;
        for (stmt of _.out.prefix.slice()) {
            switch (stmt.data) {
                .s_expr => |s_expr| { value = value.joinWithComma(unsafe { s_expr.value }, *p.store); },
                else => {},
            }
        }
        value = value.joinWithComma(class_expr, *p.store);
        for (expr of _.out.suffix.slice()) { value = value.joinWithComma(expr, *p.store); }
        if (dec_val := decorated) value = value.joinWithComma(dec_val, *p.store);
        if (_.out.temps.isEmpty()) return value;

        if (_.temps_place == .Statement) {
            const decl_opt = _.tempsDeclaration(p);
            if (stmt_list_ptr := p.nearest_stmt_list) {
                if (decl := decl_opt) { unsafe { stmt_list_ptr.push(decl); } }
                return value;
            }
        }

        let named_value = value;
        if (ntk := _.name_to_keep) {
            named_value = LowerClassContext.keepNameInOutput(p, value, Expr.init(ExprData{ e_string: ntk.shallowClone() }, loc));
        }
        return callExpr(LowerClassContext.makeArrow(p, _.out.temps.slice(), named_value, loc), [], loc, *p.store);
    }

    fn tempsDeclaration(p: *LowerParser): Stmt? {
        if (_.out.temps.isEmpty()) return null;
        let decls = OwnedVec<Decl>.withCapacity(_.out.temps.len());
        for (ref_val of _.out.temps.slice()) {
            decls.push(Decl{ binding: LowerClassContext.makeBinding(ref_val, _.class_loc), value: null });
        }
        // The class of each iteration keeps using its own.
        const kind: LocalKind = if (p.fn_or_arrow_data_visit.is_inside_loop) .KLet else .KVar;
        const local_node = p.store.s_locals.allocOne(SLocal{ kind: kind, decls: p.store.decls.allocCopy(decls.slice()) });
        return Stmt.init(StmtData{ s_local: local_node }, _.class_loc);
    }

    fn generateTempRef(*_, p: *LowerParser, base_name: []const u8): Ref {
        const ref_val = p.generateTempVar(base_name);
        _.out.temps.push(ref_val);
        return ref_val;
    }

    fn declareTempRef(*_, p: *LowerParser, ref_val: Ref): Ref {
        p.declareTempVar(ref_val);
        _.out.temps.push(ref_val);
        return ref_val;
    }

    /// Returns a new temporary and the assignment of `value` to it.
    fn capture(*_, p: *LowerParser, base_name: []const u8, value: Expr): CapturedTemp {
        const ref_val = _.generateTempRef(p, base_name);
        return CapturedTemp{ ref_val: ref_val, assign: Expr.assign(LowerClassContext.useRef(p, ref_val, value.loc), value, *p.store) };
    }

    /// A parameter of a generated function that has no code of the user in it.
    static fn generateArg(p: *LowerParser, base_name: []const u8): Ref {
        const ref_val = p.newSymbol(.Other, base_name);
        if (scope_ptr := p.currentScope()) { unsafe { scope_ptr.generated.push(ref_val); } }
        return ref_val;
    }

    static fn useRef(p: *LowerParser, ref_val: Ref, loc: Loc): Expr {
        p.recordUsage(ref_val);
        return Expr.initIdentifier(ref_val, loc);
    }

    static fn usePrivate(p: *LowerParser, ref_val: Ref, loc: Loc): Expr {
        p.recordUsage(ref_val);
        return Expr.init(ExprData{ e_private_identifier: ref_val }, loc);
    }

    static fn callRuntime(p: *LowerParser, loc: Loc, helper_name: []const u8, args: []const Expr): Expr {
        return p.callRuntime(loc, helper_name, args);
    }

    static fn newWeakMap(p: *LowerParser, loc: Loc): Expr {
        const target = Expr.initIdentifier(p.findSymbol(loc, "WeakMap").ref_val, loc);
        return Expr.init(ExprData{ e_new: p.store.news.allocOne(NewExpr{ target: target, args: [], close_parens_loc: loc }) }, loc);
    }
    static fn makeBinding(ref_val: Ref, loc: Loc): Binding { return Binding{ is_identifier: true, ref_val: ref_val, loc: loc }; }
    static fn makeArgs(p: *LowerParser, refs: []const Ref, loc: Loc): []Arg {
        if (refs.len == 0) return [];
        let args = OwnedVec<Arg>.withCapacity(refs.len);
        for (ref_val of refs) {
            args.push(Arg{ binding: LowerClassContext.makeBinding(ref_val, loc), is_typescript_ctor_field: false, ts_decorators: [] });
        }
        return p.store.args.allocCopy(args.slice());
    }
    static fn makeFunction(p: *LowerParser, refs: []const Ref, stmts: []const Stmt, loc: Loc): Expr {
        const fn_node = p.store.fns.allocOne(Fn{
            args: LowerClassContext.makeArgs(p, refs, loc),
            body: FnBody{ loc: loc, stmts: p.store.stmts.allocCopy(stmts) },
        });
        return Expr.init(ExprData{ e_function: fn_node }, loc);
    }
    static fn makeArrow(p: *LowerParser, refs: []const Ref, value: Expr, loc: Loc): Expr {
        const ret_stmts: [1]Stmt = [ returnStmt(value, *p.store) ];
        const arrow_node = p.store.arrows.allocOne(ArrowExpr{
            args: LowerClassContext.makeArgs(p, refs, loc), has_rest_arg: false,
            body: FnBody{ loc: loc, stmts: p.store.stmts.allocCopy(ret_stmts[0..]) }, prefer_expr: true,
        });
        return Expr.init(ExprData{ e_arrow: arrow_node }, loc);
    }
    ~init() {}
}

// ============================================================================
// Super Call Splitting & Statement Insertion Helpers
// ============================================================================

pub fn insertAfterDirectives(store: *ClassAstStore, body: *FnBody!, stmts: []const Stmt) {
    const old_stmts: []const Stmt = unsafe { body.stmts };
    const dir_count = leadingDirectiveCount(old_stmts);
    const new_stmts = store.stmts.concat3(old_stmts[0..dir_count], stmts, old_stmts[dir_count..]);
    unsafe { body.stmts = new_stmts; }
}

/// False if there is no such call.
pub fn insertAfterTopLevelSuperCall(
    store: *ClassAstStore, body: *FnBody!, super_ctor_ref: Ref, stmts: []const Stmt,
): bool {
    const old_stmts: []const Stmt = unsafe { body.stmts };
    let i: usize = 0;
    while (i < old_stmts.len) : (i += 1) {
        if (split := splitAtSuperCall(store, old_stmts[i], super_ctor_ref)) {
            let before_arr: [1]Stmt = [ Stmt{} ];
            let before_slice: []const Stmt = [];
            if (b := split.before) { before_arr[0] = b; before_slice = before_arr[0..1]; }
            const call_arr: [1]Stmt = [ split.call ];
            let after_arr: [1]Stmt = [ Stmt{} ];
            let after_slice: []const Stmt = [];
            if (a := split.after) { after_arr[0] = a; after_slice = after_arr[0..1]; }
            const parts: [6][]const Stmt = [
                old_stmts[0..i], before_slice, call_arr[0..1], stmts, after_slice, old_stmts[i + 1..],
            ];
            unsafe { body.stmts = store.stmts.concatParts(parts[0..]); }
            return true;
        }
    }
    return false;
}

/// `return a(), __super(), b()` => `a(); super(); return b()`
pub fn splitAtSuperCall(store: *ClassAstStore, stmt_in: Stmt, super_ctor_ref: Ref): SplitAtSuperCall? {
    let stmt = stmt_in;
    let expr_ptr: (*Expr!)? = null;
    let is_value_used = false;
    let is_s_expr = false;
    let s_for_ptr: (*SFor!)? = null;

    switch (stmt.data) {
        .s_expr => |s| { expr_ptr = unsafe { &s.value }; is_s_expr = true; },
        .s_return => |s| {
            if (unsafe { s.value == null }) return null;
            expr_ptr = unsafe { &s.value.? };
            is_value_used = true;
        },
        .s_throw => |s| { expr_ptr = unsafe { &s.value }; is_value_used = true; },
        .s_if => |s| { expr_ptr = unsafe { &s.test_expr }; is_value_used = true; },
        .s_switch => |s| { expr_ptr = unsafe { &s.test_expr }; is_value_used = true; },
        .s_for => |s| {
            if (init_s := unsafe { s.init_stmt }) {
                switch (init_s.data) {
                    .s_expr => |init_expr| { expr_ptr = unsafe { &init_expr.value }; s_for_ptr = s; },
                    else => return null,
                }
            } else return null;
        },
        else => return null,
    }

    let target_expr_ptr: *Expr! = undefined;
    if (ep := expr_ptr) { target_expr_ptr = ep; } else return null;

    let before = Expr.EMPTY;
    let rest = OwnedVec<Expr>.init();
    let next = unsafe { target_expr_ptr.* };
    let matched_call: (*CallExpr!)? = null;

    while (true) {
        let handled = false;
        switch (next.data) {
            .e_binary => |bin| {
                if (unsafe { bin.op == .BinComma }) {
                    rest.push(unsafe { bin.right });
                    next = unsafe { bin.left };
                    handled = true;
                }
            },
            .e_call => |call_node| {
                const callee = unsafe { call_node.target };
                switch (callee.data) {
                    .e_identifier => |id_ref| {
                        if (id_ref.eql(super_ctor_ref)) { matched_call = call_node; break; }
                    },
                    else => {},
                }
            },
            else => {},
        }
        if (handled) continue;
        if (popped := rest.pop()) {
            before = before.joinWithComma(next, store);
            next = popped;
        } else return null;
    }

    if (rest.isEmpty() && is_value_used) return null;
    if (call_node := matched_call) {
        const target_loc = unsafe { call_node.target.loc };
        unsafe { call_node.target = Expr.init(.e_super, target_loc); }
    } else return null;

    rest.reverse();
    unsafe { target_expr_ptr.* = joinAllWithComma(rest.slice(), store); }

    let after: Stmt? = null;
    if (first_rest := rest.first()) {
        if (is_s_expr) stmt.loc = first_rest.loc;
        after = stmt;
    } else if (is_s_expr) {
        after = null;
    } else if (for_node := s_for_ptr) {
        unsafe { for_node.init_stmt = null; }
        after = stmt;
    } else {
        after = stmt;
    }

    const before_stmt: Stmt? = if (!before.isMissing()) exprStmt(before, store) else null;
    return SplitAtSuperCall{ before: before_stmt, call: exprStmt(next, store), after: after };
}

// ============================================================================
// AST Construction Helpers
// ============================================================================

pub fn joinAllWithComma(exprs: []const Expr, store: *ClassAstStore): Expr {
    let acc = Expr.EMPTY;
    for (expr of exprs) { acc = acc.joinWithComma(expr, store); }
    return acc;
}

pub fn thisExpr(loc: Loc): Expr { return Expr.init(.e_this, loc); }
pub fn undefinedExpr(loc: Loc): Expr { return Expr.init(.e_undefined, loc); }
pub fn numberExpr(value: usize, loc: Loc): Expr { return Expr.init(ExprData{ e_number: value as f64 }, loc); }

/// `{ name: value }.name`
pub fn withName(store: *ClassAstStore, prop_name: []const u8, value: Expr): Expr {
    const key = stringExpr(store, prop_name, value.loc);
    const entries: [1]KeyValueEntry = [ KeyValueEntry{ key: key, value: value } ];
    return memberExpr(objectExpr(entries[0..], value.loc, store), key, store);
}

pub fn stringExpr(store: *ClassAstStore, text: []const u8, loc: Loc): Expr {
    return Expr.init(ExprData{ e_string: EString.initReEncodeUtf8(text, store) }, loc);
}
pub fn arrayExpr(items: []const Expr, loc: Loc, store: *ClassAstStore): Expr {
    return Expr.init(ExprData{ e_array: store.arrays.allocOne(ArrayExpr{ items: store.exprs.allocCopy(items) }) }, loc);
}
pub fn accessObject(store: *ClassAstStore, methods: []const Expr, loc: Loc): Expr {
    const labels: [3][]const u8 = [ "has", "get", "set" ];
    let entries = OwnedVec<KeyValueEntry>.withCapacity(methods.len);
    let i: usize = 0;
    while (i < methods.len && i < labels.len) : (i += 1) {
        entries.push(KeyValueEntry{ key: stringExpr(store, labels[i], loc), value: methods[i] });
    }
    return objectExpr(entries.slice(), loc, store);
}
pub fn objectExpr(entries: []const KeyValueEntry, loc: Loc, store: *ClassAstStore): Expr {
    let props = OwnedVec<Property>.withCapacity(entries.len);
    for (entry of entries) {
        let prop = Property{ key: entry.key, value: entry.value };
        let is_str = false;
        switch (entry.key.data) { .e_string => { is_str = true; }, else => {} }
        if (!is_str || isString(entry.key, "__proto__")) prop.flags.insert(PropertyFlags.IS_COMPUTED);
        props.push(prop);
    }
    const obj_node = store.objects.allocOne(ObjectExpr{ properties: store.props.allocCopy(props.slice()), is_single_line: true });
    return Expr.init(ExprData{ e_object: obj_node }, loc);
}
pub fn dotExpr(target: Expr, prop_name: []const u8, loc: Loc, store: *ClassAstStore): Expr {
    const dot_node = store.dots.allocOne(DotExpr{ target: target, prop_name: store.bytes.allocCopy(prop_name), name_loc: loc });
    return Expr.init(ExprData{ e_dot: dot_node }, loc);
}
/// `target.key`, `target[key]` or `target.#key`
pub fn memberExpr(target: Expr, key: Expr, store: *ClassAstStore): Expr {
    switch (key.data) {
        .e_string => |s| { if (s.is_utf8 && !s.has_next && isIdentifier(s.data)) return dotExpr(target, s.data, key.loc, store); },
        else => {},
    }
    const idx_node = store.indices.allocOne(IndexExpr{ target: target, index: key, optional_chain: false, is_import_property_use: false });
    return Expr.init(ExprData{ e_index: idx_node }, key.loc);
}
pub fn deleteExpr(value: Expr, store: *ClassAstStore): Expr {
    const unary_node = store.unaries.allocOne(UnaryExpr{ op: .UnDelete, value: value, flags: UnaryFlags.WAS_ORIGINALLY_DELETE_OF_IDENTIFIER_OR_PROPERTY_ACCESS });
    return Expr.init(ExprData{ e_unary: unary_node }, value.loc);
}
pub fn callExpr(target: Expr, args: []const Expr, loc: Loc, store: *ClassAstStore): Expr {
    return Expr.init(ExprData{ e_call: store.calls.allocOne(CallExpr{ target: target, args: store.exprs.allocCopy(args) }) }, loc);
}
/// `function.call(this, value)`
pub fn callOnThis(func_expr: Expr, value: Expr?, store: *ClassAstStore): Expr {
    const loc = func_expr.loc;
    const target = dotExpr(func_expr, "call", loc, store);
    if (v := value) { const args: [2]Expr = [ thisExpr(loc), v ]; return callExpr(target, args[0..], loc, store); }
    const args: [1]Expr = [ thisExpr(loc) ];
    return callExpr(target, args[0..], loc, store);
}
/// `super(...args);`
pub fn callSuperWith(args: Expr, store: *ClassAstStore): Stmt {
    const loc = args.loc;
    const call_args: [1]Expr = [ Expr.init(ExprData{ e_spread: store.spreads.allocOne(SpreadExpr{ value: args }) }, loc) ];
    return exprStmt(callExpr(Expr.init(.e_super, loc), call_args[0..], loc, store), store);
}
pub fn exprStmt(value: Expr, store: *ClassAstStore): Stmt { return Stmt.init(StmtData{ s_expr: store.s_exprs.allocOne(SExpr{ value: value }) }, value.loc); }
pub fn returnStmt(value: Expr, store: *ClassAstStore): Stmt { return Stmt.init(StmtData{ s_return: store.s_returns.allocOne(SReturn{ value: value }) }, value.loc); }
pub fn staticBlock(store: *ClassAstStore, exprs: []const Expr, loc: Loc): Property {
    let stmts = OwnedVec<Stmt>.withCapacity(exprs.len);
    for (expr of exprs) { stmts.push(exprStmt(expr, store)); }
    const block_node = store.static_blocks.allocOne(ClassStaticBlock{ loc: loc, stmts: store.stmts.allocCopy(stmts.slice()) });
    return Property{ kind: .ClassStaticBlock, class_static_block: block_node };
}
