// Source: bun-v1.5.0 src/sema/fold/folder_names.rs | Eco: standalone
//! Constant folding for identifiers, member accesses, import.meta, define roots, and constant reads.

pub type Atom = u32; pub type ExprId = u32; pub type FnId = u32; pub type ParamId = u32;
pub type PatId = u32; pub type ImportId = u32; pub type ExportId = u32; pub type ExportSpecId = u32;
pub type SymbolId = u32; pub type ScopeId = u32; pub type CallId = u32;

pub const ATOM_NONE: Atom = 0; pub const ATOM_UNDEFINED: Atom = 1; pub const ATOM_NAN: Atom = 2; pub const ATOM_INFINITY: Atom = 3;
pub const ATOM_HOT: Atom = 4; pub const ATOM_MAIN: Atom = 5; pub const ATOM_FUNCTION: Atom = 6; pub const ATOM_PROTOTYPE: Atom = 7;
pub const ATOM_BIND: Atom = 8; pub const ATOM_CALL: Atom = 9; pub const ATOM_APPLY: Atom = 10; pub const ATOM_SYMBOL: Atom = 11;
pub const ATOM_SYM_ASYNC_ITERATOR: Atom = 12;
pub const EXPR_FLAG_PASSED_LITERAL: u32 = 1 << 0; pub const PARAM_FLAG_REST: u32 = 1 << 0;

pub enum Chain: u8 { No, Start, Continue }
pub enum Effects: u8 { None, MemberRead, DeadZoneCheck, Unknown }
pub enum CommonJsVariable: u8 { Require, Filename, Dirname, Exports, Module }
pub enum BindingKind: u8 { Import, Parameter, Const, Let, Var, Other }
pub enum ScopeKind: u8 { File, Other }
pub enum UnOp: u8 { Plus, Minus, BitNot, Delete, Other }
pub enum RuntimeValueKind: u8 { ProcessEnv, ProcessArgv, Other }

pub union(enum) Binding {
    Free: void, Symbol: SymbolId, CommonJs: CommonJsVariable, Arguments: u32,
    fn isFree(): bool { return switch (_) { .Free => true, else => false }; }
}
pub union(enum) BindingInitializer { Expression: ExprId, None: void }
pub union(enum) Decl { Var: PatId, Param: PatId, ExportSpec: ExportSpecId, ImportDefault: ImportId, Other: void }
pub union(enum) PatParent { Param: ParamId, Other: void }
pub union(enum) MemberKey { Name: Atom, Computed: ExprId }
pub struct MemberKeyEntry { obj: ExprId = 0, key: MemberKey = MemberKey{ Name: ATOM_NONE } }
pub struct IndexExpr { obj: ExprId = 0, index: ExprId = 0 }
pub struct UnaryExpr { op: UnOp = .Other, operand: ExprId = 0 }
pub struct BinaryExpr { left: ExprId = 0, right: ExprId = 0 }
pub union(enum) ExprKind { Ident: Atom, Number: f64, ImportMeta: void, Index: IndexExpr, Spread: ExprId, Call: CallId, Unary: UnaryExpr, Binary: BinaryExpr, Other: void }
pub union(enum) Constant { Undefined: void, Boolean: bool, Number: f64, String: Atom }
pub union(enum) Primitive { Constant: Constant, Number: f64, Other: u32 }

pub union(enum) Value {
    Known: Primitive,
    Unknown: void,
    fn isNumber(): bool {
        return switch (_) {
            .Known p => switch (p) {
                .Number _ => true,
                .Constant c => switch (c) { .Number _ => true, else => false },
                else => false,
            },
            .Unknown => false,
        };
    }
    static fn fromConstant(c: Constant): Value { return Value{ Known: Primitive{ Constant: c } }; }
}

pub union(enum) FoldedValue { Constant: Constant, Other: void }
pub struct Folded {
    value: Value = Value{ Unknown: {} },
    effects: Effects = .Unknown,
    static fn unknown(): Folded { return Folded{}; }
    static fn new(value: Value, effects: Effects): Folded { return Folded{ value: value, effects: effects }; }
}
pub union(enum) DataValue { Array: u32, Object: u32, Other: u32 }
pub union(enum) Decision { Constant: Constant, GlobalPath: []const Atom, Data: DataValue }
pub union(enum) DefineRoot { Global: Atom, ImportMeta: void }
pub union(enum) DefineValue { Constant: Constant, GlobalPath: []const Atom, Syntax: []const Atom, Data: DataValue, RuntimeValue: RuntimeValueKind, RuntimeConstant: Constant }
pub struct LinkForm { is_in_optional_chain: bool = false, is_index: bool = false }
pub const LINK_FORM_DOT: LinkForm = LinkForm{ is_in_optional_chain: false, is_index: false };
pub struct PathState { node: u32? = null, is_dropped: bool = false, is_left_by_parser: bool = false, has_dynamic_root: bool = false, has_optional_link: bool = false, ends_with_index: bool = false }
pub union(enum) StoredByMocks { Nothing: void, Variables: []const SymbolId, EveryExport: void }
pub struct ParamRecord { pat: PatId = 0, has_default: bool = false, flags: u32 = 0 }
pub struct CallRecord { callee: ExprId = 0, args: []const ExprId = [], chain: Chain = .No }
pub struct ImportRecord { spec: Atom = ATOM_NONE, type_only: bool = false, default_atom: Atom = ATOM_NONE }
pub struct ConstantRead { ident: ExprId = 0, constant: Constant = Constant{ Undefined: {} } }
pub struct ReadAboveDecl { ident: ExprId = 0, init: ExprId = 0 }
pub struct PathEntry { expr: ExprId = 0, state: PathState = PathState{} }

pub struct VecList<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn mutSlice(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn push(*_, item: T) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    ~init() {
        unsafe { if (p := _.ptr) { std.heap.c_allocator.free(p[0.._.cap_val]); _.ptr = null; _.len_val = 0; _.cap_val = 0; } }
    }
}

fn sortU32(items: []u32) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1] > key) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
}

fn binarySearchU32(items: []const u32, target: u32): bool {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid] == target) return true;
        if (items[mid] < target) lo = mid + 1 else hi = mid;
    }
    return false;
}

const BIND_PATH: [3]Atom = [ ATOM_FUNCTION, ATOM_PROTOTYPE, ATOM_BIND ];

pub struct FolderNamesHost {
    ctx: *!? = null,
    binding: *const fn (*!?, ExprId) Binding,
    binding_kind: *const fn (*!?, SymbolId) BindingKind,
    is_replaced_by_parser: *const fn (*!?, ExprId) bool,
    is_in_known_evaluation: *const fn (*!?, ExprId) bool,
    expr_kind: *const fn (*!?, ExprId) ExprKind,
    expr_flags: *const fn (*!?, ExprId) u32,
    expr_count: *const fn (*!?) u32,
    fn_count: *const fn (*!?) u32,
    fn_params: *const fn (*!?, FnId) []const ParamId,
    param_record: *const fn (*!?, ParamId) ParamRecord,
    call_record: *const fn (*!?, CallId) CallRecord,
    import_count: *const fn (*!?) u32,
    import_record: *const fn (*!?, ImportId) ImportRecord,
    declared_symbol: *const fn (*!?, Decl) SymbolId?,
    symbol_decls: *const fn (*!?, SymbolId) []const Decl,
    pat_parent: *const fn (*!?, PatId) PatParent,
    param_fn: *const fn (*!?, ParamId) FnId,
    is_called_only_where_written: *const fn (*!?, FnId) bool,
    is_stable_binding: *const fn (*!?, SymbolId) bool,
    binding_initializer: *const fn (*!?, SymbolId) BindingInitializer,
    get_iife: *const fn (*!?, FnId) CallId?,
    intern_atom: *const fn (*!?, []const u8) Atom,
    atom_bytes: *const fn (*!?, Atom) []const u8,
    symbol_name_atom: *const fn (*!?, []const u8) Atom,
    inputs_is_empty: *const fn (*!?) bool,
    inputs_root: *const fn (*!?, DefineRoot) PathState?,
    inputs_child: *const fn (*!?, PathState, Atom, LinkForm) PathState?,
    inputs_value_of: *const fn (*!?, PathState) DefineValue?,
    inputs_is_user_defined: *const fn (*!?, PathState) bool,
    inputs_stored_by_mocks: *const fn (*!?) StoredByMocks,
    inputs_runs_in_place: *const fn (*!?) bool,
    file_is_library: *const fn (*!?) bool,
    file_import_meta_main: *const fn (*!?) bool?,
    fold_loader_name: *const fn (*!?, ExprId) Folded,
    fold_import_read: *const fn (*!?, ExprId, SymbolId) Folded?,
    fold_enum_member_named: *const fn (*!?, ExprId, SymbolId) Folded?,
    fold_imported_member: *const fn (*!?, ExprId, ExprId, Atom) Folded?,
    fold_enum_member_read: *const fn (*!?, ExprId) Folded?,
    fold_read_out_of_literal: *const fn (*!?, ExprId, Chain) Folded,
    member_key: *const fn (*!?, ExprId) MemberKeyEntry?,
    is_written_in_brackets: *const fn (*!?, ExprId) bool,
    is_hot_of_import_meta: *const fn (*!?, ExprId) bool,
    skip_type_assertions: *const fn (*!?, ExprId) ExprId,
    type_assertion_operand: *const fn (*!?, ExprId) ExprId?,
    parent_expr: *const fn (*!?, ExprId) ExprId?,
    folded: *const fn (*!?, ExprId) Folded,
    folded_value: *const fn (*!?, ExprId) FoldedValue,
    is_nullish: *const fn (*!?, Primitive) bool,
    to_constant: *const fn (*!?, Primitive) Constant,
    decide: *const fn (*!?, ExprId, Decision) Folded,
    note_loader_value: *const fn (*!?, ExprId) Folded,
    set_expr_effects: *const fn (*!?, ExprId, Effects),
    insert_condition: *const fn (*!?, ExprId, bool),
    copy_condition: *const fn (*!?, ExprId, ExprId),
    note_constant_of_enum_member: *const fn (*!?, ExprId, ExprId) bool,
    mark_folded_by_build_alone: *const fn (*!?, ExprId),
    mark_folded_under_minify_syntax_if: *const fn (*!?, ExprId, bool),
    settled_main_module_operand: *const fn (*!?, ExprId) bool,
    ends_before: *const fn (*!?, ExprId, ExprId) bool,
    has_dynamic_lookup: *const fn (*!?, ExprId) bool,
    file_exports: *const fn (*!?) []const SymbolId,
    export_spec_has_module_specifier: *const fn (*!?, ExportSpecId) bool,
    exported_binding: *const fn (*!?, ExportSpecId) Binding,
    minifies_syntax: *const fn (*!?) bool,
    can_be_const_value: *const fn (*!?, ExprId) bool,
    is_folded_by_bun_run: *const fn (*!?, ExprId) bool,
    is_in_constant_prefix: *const fn (*!?, ExprId) bool,
    is_in_enum_beside: *const fn (*!?, ExprId, ExprId) bool,
    is_in_later_case: *const fn (*!?, ExprId, ExprId) bool,
    holds_under_minify_syntax_inlined: *const fn (*!?, ExprId, SymbolId, ExprId) bool,
    run_order_is_read_behind: *const fn (*!?, ExprId, ExprId) bool,
    run_order_is_initialized_at: *const fn (*!?, ExprId, ExprId) bool,
    symbol_scope_kind: *const fn (*!?, SymbolId) ScopeKind?,
    binding_of_defined_path: *const fn (*!?, ExprId) Binding,
    is_assignment_target_raw: *const fn (*!?, ExprId) bool,
    is_evaluated_ident: *const fn (*!?, ExprId) bool,
    is_in_with_scope: *const fn (*!?, ExprId) bool,
}

pub struct FolderNames {
    host: FolderNamesHost,
    names_of_undefined_ready: bool = false,
    names_of_undefined_cache: VecList<SymbolId> = VecList<SymbolId>{},
    process_imports_ready: bool = false,
    process_imports_cache: VecList<SymbolId> = VecList<SymbolId>{},
    exported_vars_ready: bool = false,
    exported_vars_cache: VecList<SymbolId> = VecList<SymbolId>{},
    import_meta_main_written_ready: bool = false,
    import_meta_main_written_val: bool = false,
    path_states: VecList<PathEntry> = VecList<PathEntry>{},
    short_circuited_links: VecList<ExprId> = VecList<ExprId>{},
    initialized_reads: VecList<ExprId> = VecList<ExprId>{},
    conditions_told_by_shape: VecList<ExprId> = VecList<ExprId>{},
    constant_reads: VecList<ConstantRead> = VecList<ConstantRead>{},
    reads_above_declarations: VecList<ReadAboveDecl> = VecList<ReadAboveDecl>{},
    constants_outside_dead_zones: VecList<ConstantRead> = VecList<ConstantRead>{},

    fn getPathState(e: ExprId): PathState? {
        for (entry of _.path_states.slice()) { if (entry.expr == e) return entry.state; }
        return null;
    }

    fn setPathState(*_, e: ExprId, st: PathState) {
        for (*entry of _.path_states.mutSlice()) {
            if (entry.expr == e) { entry.state = st; return; }
        }
        _.path_states.push(PathEntry{ expr: e, state: st });
    }

    fn hasShortCircuited(e: ExprId): bool {
        for (x of _.short_circuited_links.slice()) { if (x == e) return true; }
        return false;
    }

    fn hasInitializedRead(e: ExprId): bool {
        for (x of _.initialized_reads.slice()) { if (x == e) return true; }
        return false;
    }

    fn foldIdent(*_, e: ExprId, name: Atom): Folded {
        const b = _.host.binding(_.host.ctx, e);
        const is_root_candidate = switch (b) {
            .Free => true,
            .CommonJs v => v == .Require || v == .Filename || v == .Dirname,
            else => false,
        };
        if (is_root_candidate && _.isDefineRoot(e)) {
            let state: PathState? = null;
            if (root := _.host.inputs_root(_.host.ctx, DefineRoot{ Global: name })) {
                if (_.mayBeReplaced(e, name)) {
                    let st = root;
                    st.has_dynamic_root = !_.hasStaticLookup(e);
                    st.is_left_by_parser = _.host.is_replaced_by_parser(_.host.ctx, e);
                    state = st;
                }
            }
            if (folded := _.tryDecideDefine(e, state)) return folded;
            return _.host.fold_loader_name(_.host.ctx, e);
        }
        return switch (b) {
            .Symbol sym => _.foldSymbolRead(e, sym),
            .CommonJs _ => _.host.fold_loader_name(_.host.ctx, e),
            else => Folded.unknown(),
        };
    }

    fn mayBeReplaced(e: ExprId, name: Atom): bool {
        if (!_.host.is_in_known_evaluation(_.host.ctx, e)) return true;
        return (name == ATOM_UNDEFINED || name == ATOM_NAN || name == ATOM_INFINITY) && _.hasStaticLookup(e);
    }

    fn foldSymbolRead(*_, e: ExprId, symbol: SymbolId): Folded {
        const kind = _.host.binding_kind(_.host.ctx, symbol);
        if (kind == .Import) {
            if (_.isProcessImport(symbol) && _.isDefineRoot(e) && !_.host.is_in_known_evaluation(_.host.ctx, e)) {
                const proc_atom = _.host.intern_atom(_.host.ctx, "process");
                let state: PathState? = null;
                if (root := _.host.inputs_root(_.host.ctx, DefineRoot{ Global: proc_atom })) {
                    let st = root;
                    st.has_optional_link = true;
                    st.is_left_by_parser = true;
                    st.has_dynamic_root = !_.hasStaticLookup(e);
                    state = st;
                }
                if (folded := _.tryDecideDefine(e, state)) return folded;
                return Folded.unknown();
            }
            if (folded := _.host.fold_import_read(_.host.ctx, e, symbol)) return folded;
        }
        if (kind == .Parameter && binarySearchU32(_.namesOfUndefined(), symbol) && _.hasStaticLookup(e) && !_.isAssignmentTarget(e) && !_.isDeleteOperand(e)) {
            _.host.mark_folded_by_build_alone(_.host.ctx, e);
            return _.host.decide(_.host.ctx, e, Decision{ Constant: Constant{ Undefined: {} } });
        }
        if (folded := _.host.fold_enum_member_named(_.host.ctx, e, symbol)) return folded;
        return _.foldConstRead(e, symbol, kind);
    }

    fn namesOfUndefined(*_): []const SymbolId {
        if (!_.names_of_undefined_ready) {
            const fcount = _.host.fn_count(_.host.ctx);
            let fi: FnId = 0;
            while (fi < fcount) : (fi += 1) {
                if (call_id := _.host.get_iife(_.host.ctx, fi)) {
                    const params = _.host.fn_params(_.host.ctx, fi);
                    const call = _.host.call_record(_.host.ctx, call_id);
                    if (call.args.len < params.len) {
                        for (pid of params) {
                            const pat = _.host.param_record(_.host.ctx, pid).pat;
                            if (sym := _.host.declared_symbol(_.host.ctx, Decl{ Param: pat })) {
                                if (_.isParameterWithoutArgument(sym)) _.names_of_undefined_cache.push(sym);
                            }
                        }
                    }
                }
            }
            sortU32(_.names_of_undefined_cache.mutSlice());
            _.names_of_undefined_ready = true;
        }
        return _.names_of_undefined_cache.slice();
    }

    fn isParameterWithoutArgument(symbol: SymbolId): bool {
        const decls = _.host.symbol_decls(_.host.ctx, symbol);
        if (decls.len != 1) return false;
        const pattern = switch (decls[0]) { .Param p => p, else => return false };
        const parameter = switch (_.host.pat_parent(_.host.ctx, pattern)) { .Param p => p, else => return false };
        const function = _.host.param_fn(_.host.ctx, parameter);
        const rec = _.host.param_record(_.host.ctx, parameter);
        if (rec.has_default || (rec.flags & PARAM_FLAG_REST) != 0 || !_.host.is_called_only_where_written(_.host.ctx, function) || !_.host.is_stable_binding(_.host.ctx, symbol)) {
            return false;
        }
        const call_opt = _.host.get_iife(_.host.ctx, function);
        if (call_opt == null) return false;
        const call = _.host.call_record(_.host.ctx, call_opt.?);
        if (call.chain != .No) return false;
        for (arg of call.args) {
            switch (_.host.expr_kind(_.host.ctx, arg)) { .Spread _ => return false, else => {} }
        }
        const params = _.host.fn_params(_.host.ctx, function);
        let idx: usize = params.len;
        let pi: usize = 0;
        while (pi < params.len) : (pi += 1) { if (params[pi] == parameter) { idx = pi; break; } }
        if (idx == params.len || call.args.len > idx) return false;
        let k: usize = 0;
        while (k < idx) : (k += 1) {
            const p_rec = _.host.param_record(_.host.ctx, params[k]);
            if (p_rec.has_default || _.host.declared_symbol(_.host.ctx, Decl{ Param: p_rec.pat }) == null) return false;
        }
        return true;
    }

    fn isProcessImport(*_, symbol: SymbolId): bool {
        if (_.host.binding_kind(_.host.ctx, symbol) != .Import) return false;
        if (!_.process_imports_ready) {
            const module_atom = _.host.intern_atom(_.host.ctx, "node:process");
            const icount = _.host.import_count(_.host.ctx);
            let i: ImportId = 0;
            while (i < icount) : (i += 1) {
                const imp = _.host.import_record(_.host.ctx, i);
                if (imp.spec == module_atom && !imp.type_only && imp.default_atom != ATOM_NONE) {
                    if (sym := _.host.declared_symbol(_.host.ctx, Decl{ ImportDefault: i })) _.process_imports_cache.push(sym);
                }
            }
            _.process_imports_ready = true;
        }
        for (s of _.process_imports_cache.slice()) { if (s == symbol) return true; }
        return false;
    }

    fn foldMember(*_, e: ExprId, chain: Chain): Folded {
        const mk = _.host.member_key(_.host.ctx, e);
        if (mk == null) return _.host.fold_read_out_of_literal(_.host.ctx, e, chain);
        const mk_entry = mk.?;
        const name = switch (mk_entry.key) {
            .Name n => n,
            .Computed _ => {
                if (st := _.getPathState(mk_entry.obj)) {
                    if (st.is_dropped && _.isDroppedComputedMember(e)) {
                        let next_st = st;
                        next_st.node = null;
                        _.setPathState(e, next_st);
                    }
                }
                return _.host.fold_read_out_of_literal(_.host.ctx, e, chain);
            },
        };
        const obj = mk_entry.obj;
        const is_in_chain = chain != .No;
        const form = LinkForm{
            is_in_optional_chain: is_in_chain,
            is_index: _.host.is_written_in_brackets(_.host.ctx, e) && !_.host.is_hot_of_import_meta(_.host.ctx, obj),
        };
        const obj_state = _.getPathState(obj);
        const is_computed = switch (_.host.expr_kind(_.host.ctx, e)) {
            .Index ix => (_.host.expr_flags(_.host.ctx, ix.index) & EXPR_FLAG_PASSED_LITERAL) != 0,
            else => false,
        };
        const written = if (is_computed) ATOM_NONE else name;
        const state: PathState? = if (obj_state != null) _.host.inputs_child(_.host.ctx, obj_state.?, written, form) else null;
        if (os := obj_state) {
            if (os.is_dropped && !os.is_left_by_parser && state == null && _.isCalled(e)) {
                return _.host.decide(_.host.ctx, e, Decision{ GlobalPath: BIND_PATH[0..3] });
            }
        }
        if (state != null) { if (folded := _.tryDecideDefine(e, state)) return folded; }
        if (folded := _.host.fold_imported_member(_.host.ctx, e, obj, name)) return folded;
        if (folded := _.host.fold_enum_member_read(_.host.ctx, e)) return folded;
        if (name == ATOM_HOT && _.host.is_hot_of_import_meta(_.host.ctx, e) && !is_in_chain && !_.isAssignmentTarget(e) && !_.isDeleteOperand(e)) {
            _.host.mark_folded_by_build_alone(_.host.ctx, e);
            _.conditions_told_by_shape.push(e);
            return _.host.decide(_.host.ctx, e, Decision{ Constant: Constant{ Undefined: {} } });
        }
        const skipped = _.host.skip_type_assertions(_.host.ctx, obj);
        const is_main_access = switch (_.host.expr_kind(_.host.ctx, skipped)) { .ImportMeta => name == ATOM_MAIN, else => false };
        const is_main_read = is_main_access && !is_in_chain && !_.isAssignmentTarget(e) && !_.isDeleteOperand(e);
        if (is_main := _.host.file_import_meta_main(_.host.ctx)) {
            if (is_main_read && !_.isMainOfImportMetaWritten()) {
                _.host.mark_folded_by_build_alone(_.host.ctx, e);
                return _.host.decide(_.host.ctx, e, Decision{ Constant: Constant{ Boolean: is_main } });
            }
        }
        return _.host.fold_read_out_of_literal(_.host.ctx, e, chain);
    }

    fn mayReadMainOfImportMeta(meta: ExprId): bool {
        const outer = _.findOutermostCast(meta);
        const p_opt = _.host.parent_expr(_.host.ctx, outer);
        if (p_opt == null) return true;
        const mk_opt = _.host.member_key(_.host.ctx, p_opt.?);
        if (mk_opt == null) return true;
        const mk = mk_opt.?;
        if (mk.obj == outer) return switch (mk.key) { .Name n => n == ATOM_MAIN, else => true };
        return true;
    }

    fn isMainOfImportMetaWritten(*_): bool {
        if (!_.import_meta_main_written_ready) {
            const count = _.host.expr_count(_.host.ctx);
            let written = false;
            let i: ExprId = 0;
            while (i < count) : (i += 1) {
                const is_meta = switch (_.host.expr_kind(_.host.ctx, i)) { .ImportMeta => true, else => false };
                if (!is_meta) continue;
                const meta = _.findOutermostCast(i);
                const p_opt = _.host.parent_expr(_.host.ctx, meta);
                if (p_opt == null) { written = true; break; }
                const member = p_opt.?;
                if (mk := _.host.member_key(_.host.ctx, member)) {
                    if (mk.obj == meta) {
                        const is_other = switch (mk.key) { .Name n => n != ATOM_MAIN, else => false };
                        if (is_other) continue;
                        if (_.isAssignmentTarget(member) || _.isDeleteOperand(member)) { written = true; break; }
                        continue;
                    }
                }
                written = true;
                break;
            }
            _.import_meta_main_written_val = written;
            _.import_meta_main_written_ready = true;
        }
        return _.import_meta_main_written_val;
    }

    fn foldShortCircuit(*_, link: ExprId, object: ExprId, chain: Chain): Folded? {
        const obj_val = _.host.folded(_.host.ctx, object);
        const is_sc = switch (chain) {
            .Start => switch (obj_val.value) { .Known prim => _.host.is_nullish(_.host.ctx, prim), .Unknown => false },
            .Continue => _.hasShortCircuited(object),
            .No => false,
        };
        if (!is_sc) return null;
        _.short_circuited_links.push(link);
        _.host.mark_folded_by_build_alone(_.host.ctx, link);
        return Folded.new(Value.fromConstant(Constant{ Undefined: {} }), obj_val.effects);
    }

    fn foldImportMeta(*_, e: ExprId): Folded {
        let state: PathState? = null;
        if (root := _.host.inputs_root(_.host.ctx, DefineRoot{ ImportMeta: {} })) {
            let st = root;
            st.is_left_by_parser = _.host.is_replaced_by_parser(_.host.ctx, e);
            state = st;
        }
        if (folded := _.tryDecideDefine(e, state)) return folded;
        return Folded.unknown();
    }

    fn findMainModuleEquality(comparison: ExprId): bool? {
        const main_opt = _.host.file_import_meta_main(_.host.ctx);
        if (main_opt == null) return null;
        if (_.host.settled_main_module_operand(_.host.ctx, comparison)) return main_opt.?;
        return null;
    }

    fn findConstInitializer(*_, ident: ExprId): ExprId? {
        const symbol = switch (_.host.binding(_.host.ctx, ident)) { .Symbol s => s, else => return null };
        const kind = _.host.binding_kind(_.host.ctx, symbol);
        if (kind == .Const) return _.findOnlyInitializer(ident, symbol, kind);
        return null;
    }

    fn findOnlyInitializer(*_, ident: ExprId, symbol: SymbolId, kind: BindingKind): ExprId? {
        const init_opt = _.findInitializerOfStableBinding(symbol);
        if (init_opt == null) return null;
        const init = init_opt.?;
        if (!_.host.ends_before(_.host.ctx, init, ident) || !_.hasStaticLookup(ident)) return null;
        const is_read_behind = kind != .Var || _.isReadBehind(ident, init);
        const holds = is_read_behind && (!_.isStoredByMocks(symbol) || _.isInlinedByPlainBun(ident, symbol, init));
        return if (holds) init else null;
    }

    fn findInitializerOfStableBinding(symbol: SymbolId): ExprId? {
        if (!_.host.is_stable_binding(_.host.ctx, symbol)) return null;
        return switch (_.host.binding_initializer(_.host.ctx, symbol)) { .Expression init => init, .None => null };
    }

    fn isStoredByMocks(*_, symbol: SymbolId): bool {
        if (_.host.file_is_library(_.host.ctx)) return false;
        return switch (_.host.inputs_stored_by_mocks(_.host.ctx)) {
            .Nothing => false,
            .Variables vars => binarySearchU32(vars, symbol),
            .EveryExport => _.isExportedVariable(symbol),
        };
    }

    fn isExportedVariable(*_, symbol: SymbolId): bool {
        if (!_.exported_vars_ready) {
            for (exp_sym of _.host.file_exports(_.host.ctx)) {
                for (decl of _.host.symbol_decls(_.host.ctx, exp_sym)) {
                    switch (decl) {
                        .Var _ => { if (s := _.host.declared_symbol(_.host.ctx, decl)) _.exported_vars_cache.push(s); },
                        .ExportSpec spec => {
                            if (!_.host.export_spec_has_module_specifier(_.host.ctx, spec)) {
                                switch (_.host.exported_binding(_.host.ctx, spec)) {
                                    .Symbol local => _.exported_vars_cache.push(local),
                                    else => {},
                                }
                            }
                        },
                        else => {},
                    }
                }
            }
            sortU32(_.exported_vars_cache.mutSlice());
            _.exported_vars_ready = true;
        }
        return binarySearchU32(_.exported_vars_cache.slice(), symbol);
    }

    fn isInlinedByBunRun(ident: ExprId, symbol: SymbolId, init: ExprId): bool {
        return _.host.minifies_syntax(_.host.ctx)
            && _.host.binding_kind(_.host.ctx, symbol) == .Const
            && _.host.can_be_const_value(_.host.ctx, init)
            && _.host.is_folded_by_bun_run(_.host.ctx, init)
            && _.host.is_in_constant_prefix(_.host.ctx, init)
            && !_.host.is_in_enum_beside(_.host.ctx, ident, init)
            && !_.host.is_in_later_case(_.host.ctx, ident, init);
    }

    fn isInlinedByPlainBun(ident: ExprId, symbol: SymbolId, init: ExprId): bool {
        if (_.host.inputs_runs_in_place(_.host.ctx)) {
            return _.host.holds_under_minify_syntax_inlined(_.host.ctx, ident, symbol, init);
        }
        return _.isInlinedByBunRun(ident, symbol, init);
    }

    fn isReadBehind(ident: ExprId, init: ExprId): bool {
        const is_known = switch (_.host.folded(_.host.ctx, init).value) { .Known _ => true, .Unknown => false };
        if (!is_known && _.findRuntimeValueKind(init) == null) return false;
        return _.host.run_order_is_read_behind(_.host.ctx, ident, init);
    }

    fn isConstantReadBehindItsDeclaration(*_, read: ExprId): bool {
        const is_ident = switch (_.host.expr_kind(_.host.ctx, read)) { .Ident _ => true, else => false };
        if (!is_ident) return false;
        const symbol = switch (_.host.binding(_.host.ctx, read)) { .Symbol s => s, else => return false };
        const kind = _.host.binding_kind(_.host.ctx, symbol);
        if (kind != .Const) return false;
        if (init := _.findOnlyInitializer(read, symbol, kind)) return _.isReadBehind(read, init);
        return false;
    }

    fn noteConstantRead(*_, ident: ExprId, symbol: SymbolId) {
        const init_opt = _.findInitializerOfStableBinding(symbol);
        if (init_opt == null) return;
        const init = init_opt.?;
        if (!_.host.ends_before(_.host.ctx, init, ident) || !_.hasStaticLookup(ident) || _.isAssignmentTarget(ident) || (_.isStoredByMocks(symbol) && !_.isInlinedByPlainBun(ident, symbol, init))) {
            return;
        }
        const const_opt = _.findConstantOfInitializer(init);
        if (const_opt == null) return;
        if (_.host.run_order_is_initialized_at(_.host.ctx, ident, init)) {
            _.constant_reads.push(ConstantRead{ ident: ident, constant: const_opt.? });
            _.initialized_reads.push(ident);
        }
    }

    fn noteReadAboveDeclaration(*_, ident: ExprId, symbol: SymbolId) {
        const init_opt = _.findInitializerOfStableBinding(symbol);
        if (init_opt == null) return;
        const init = init_opt.?;
        if (init > ident && _.hasStaticLookup(ident) && !_.isAssignmentTarget(ident) && !_.isStoredByMocks(symbol)) {
            _.reads_above_declarations.push(ReadAboveDecl{ ident: ident, init: init });
        }
    }

    fn findConstantOfInitializer(init: ExprId): Constant? {
        switch (_.host.folded_value(_.host.ctx, init)) { .Constant c => return c, .Other => {} }
        const val = _.host.folded(_.host.ctx, init).value;
        return switch (val) {
            .Known num => if (val.isNumber() && _.computesWithInitializedReads(init)) _.host.to_constant(_.host.ctx, num) else null,
            .Unknown => null,
        };
    }

    fn computesWithInitializedReads(start: ExprId): bool {
        let cur = start;
        while (true) {
            cur = _.host.skip_type_assertions(_.host.ctx, cur);
            switch (_.host.expr_kind(_.host.ctx, cur)) {
                .Number _ => return true,
                .Ident _ => return _.hasInitializedRead(cur),
                .Unary u => {
                    if (u.op == .Plus || u.op == .Minus || u.op == .BitNot) cur = u.operand else return false;
                },
                .Binary b => {
                    if (!_.computesWithInitializedReads(b.right)) return false;
                    cur = b.left;
                },
                else => return false,
            }
        }
    }

    fn foldConstRead(*_, ident: ExprId, symbol: SymbolId, kind: BindingKind): Folded {
        const is_var_like = kind == .Const || kind == .Let || kind == .Var;
        if (is_var_like) _.noteConstantRead(ident, symbol);
        const init_opt: ExprId? = if (is_var_like) _.findOnlyInitializer(ident, symbol, kind) else null;
        if (init_opt == null) {
            if (kind == .Const || kind == .Let) _.noteReadAboveDeclaration(ident, symbol);
            return Folded.unknown();
        }
        const init_id = init_opt.?;
        if (kind == .Let && !_.isAssignmentTarget(ident)) {
            switch (_.host.folded_value(_.host.ctx, init_id)) {
                .Constant c => _.constants_outside_dead_zones.push(ConstantRead{ ident: ident, constant: c }),
                .Other => {},
            }
        }
        const is_const = kind == .Const;
        const is_inlined = _.isInlinedByBunRun(ident, symbol, init_id);
        if (!is_inlined) {
            _.host.mark_folded_by_build_alone(_.host.ctx, ident);
            _.host.mark_folded_under_minify_syntax_if(_.host.ctx, ident, _.host.holds_under_minify_syntax_inlined(_.host.ctx, ident, symbol, init_id));
        }
        switch (_.host.folded_value(_.host.ctx, init_id)) {
            .Constant c => {
                if ((is_inlined || (is_const && _.isLibraryBinding(symbol))) && !_.isAssignmentTarget(ident)) {
                    return _.host.decide(_.host.ctx, ident, Decision{ Constant: c });
                }
            },
            .Other => {},
        }
        _.host.copy_condition(_.host.ctx, ident, init_id);
        const init_folded = _.host.folded(_.host.ctx, init_id);
        const effects: Effects = if (is_const) (
            if (_.host.note_constant_of_enum_member(_.host.ctx, ident, init_id)) init_folded.effects else .DeadZoneCheck
        ) else .Unknown;
        return Folded.new(init_folded.value, effects);
    }

    fn isLibraryBinding(symbol: SymbolId): bool {
        if (!_.host.file_is_library(_.host.ctx)) return false;
        if (sk := _.host.symbol_scope_kind(_.host.ctx, symbol)) return sk == .File;
        return false;
    }

    fn tryDecideDefine(*_, e: ExprId, state_opt: PathState?): Folded? {
        if (state_opt == null) return null;
        const state = state_opt.?;
        _.setPathState(e, state);
        const val_opt = _.host.inputs_value_of(_.host.ctx, state);
        if (val_opt == null) return null;
        const value = val_opt.?;
        const is_global_path = switch (value) { .GlobalPath _ => true, else => false };
        if (!is_global_path && _.isAssignmentTarget(e)) return null;
        const is_runtime_val = switch (value) { .RuntimeValue _ => true, else => false };
        if ((state.has_optional_link || state.ends_with_index) && !is_runtime_val && _.isDeleteOperand(e)) return null;
        const is_const_global = switch (_.host.expr_kind(_.host.ctx, e)) {
            .Ident n => n == ATOM_UNDEFINED || n == ATOM_NAN || n == ATOM_INFINITY,
            else => false,
        };
        if (!is_const_global && !_.host.inputs_is_user_defined(_.host.ctx, state)) {
            _.host.mark_folded_by_build_alone(_.host.ctx, e);
        }
        return switch (value) {
            .Constant c => _.host.decide(_.host.ctx, e, Decision{ Constant: c }),
            .GlobalPath path => {
                if (path.len == 1 && _.isDeleteOperand(e) && !_.host.binding_of_defined_path(_.host.ctx, e).isFree()) {
                    return _.host.decide(_.host.ctx, e, Decision{ Constant: Constant{ Number: 0.0 } });
                }
                return _.host.decide(_.host.ctx, e, Decision{ GlobalPath: path });
            },
            .Syntax path => {
                if (_.isDeleteOperand(e) && !_.host.binding_of_defined_path(_.host.ctx, e).isFree()) {
                    return _.host.decide(_.host.ctx, e, Decision{ Constant: Constant{ Number: 0.0 } });
                }
                return _.host.decide(_.host.ctx, e, Decision{ GlobalPath: path });
            },
            .Data data => {
                switch (data) {
                    .Array _ => _.host.insert_condition(_.host.ctx, e, true),
                    .Object _ => _.host.insert_condition(_.host.ctx, e, true),
                    .Other _ => {},
                }
                return _.host.decide(_.host.ctx, e, Decision{ Data: data });
            },
            .RuntimeValue _ => {
                const folded = _.host.note_loader_value(_.host.ctx, e);
                _.host.set_expr_effects(_.host.ctx, e, _.effectsOfPath(e));
                return folded;
            },
            .RuntimeConstant c => {
                if (_.isDeleteOperand(e)) return null;
                return Folded.new(Value.fromConstant(c), _.effectsOfPath(e));
            },
        };
    }

    fn effectsOfPath(path: ExprId): Effects {
        return switch (_.host.expr_kind(_.host.ctx, path)) { .Ident _ => .None, else => .MemberRead };
    }

    fn findRuntimeValueKind(e: ExprId): RuntimeValueKind? {
        const st_opt = _.getPathState(e);
        if (st_opt == null) return null;
        const val_opt = _.host.inputs_value_of(_.host.ctx, st_opt.?);
        if (val_opt == null) return null;
        return switch (val_opt.?) { .RuntimeValue k => k, else => null };
    }

    fn hasMemberInEveryRun(object: ExprId, name: Atom): bool {
        const st_opt = _.getPathState(object);
        if (st_opt == null) return false;
        const mem_opt = _.host.inputs_child(_.host.ctx, st_opt.?, name, LINK_FORM_DOT);
        if (mem_opt == null) return false;
        const val_opt = _.host.inputs_value_of(_.host.ctx, mem_opt.?);
        if (val_opt == null) return false;
        return switch (val_opt.?) { .RuntimeValue _ => true, .RuntimeConstant _ => true, else => false };
    }

    fn hasStaticLookup(ident: ExprId): bool { return !_.host.has_dynamic_lookup(_.host.ctx, ident); }

    fn findOutermostCast(e: ExprId): ExprId {
        let outermost = e;
        while (parent := _.host.parent_expr(_.host.ctx, outermost)) {
            if (_.host.type_assertion_operand(_.host.ctx, parent) == null) break;
            outermost = parent;
        }
        return outermost;
    }

    fn isAssignmentTarget(e: ExprId): bool { return _.host.is_assignment_target_raw(_.host.ctx, _.findOutermostCast(e)); }

    fn isDroppedComputedMember(e: ExprId): bool {
        switch (_.host.expr_kind(_.host.ctx, e)) {
            .Index ix => { if (sym := _.wellKnownSymbol(ix.index)) { if (sym == ATOM_SYM_ASYNC_ITERATOR) return false; } },
            else => {},
        }
        let callee = e;
        while (parent := _.host.parent_expr(_.host.ctx, _.findOutermostCast(callee))) {
            const mk_opt = _.host.member_key(_.host.ctx, parent);
            if (mk_opt == null) break;
            const is_fn_method = switch (mk_opt.?.key) {
                .Name n => n == ATOM_CALL || n == ATOM_APPLY || n == ATOM_BIND,
                else => false,
            };
            if (!is_fn_method) break;
            callee = parent;
        }
        return _.isCalled(callee);
    }

    fn wellKnownSymbol(e: ExprId): Atom? {
        const skipped = _.host.skip_type_assertions(_.host.ctx, e);
        const mk_opt = _.host.member_key(_.host.ctx, skipped);
        if (mk_opt == null) return null;
        const mk = mk_opt.?;
        const name = switch (mk.key) { .Name n => n, else => return null };
        const obj = _.host.skip_type_assertions(_.host.ctx, mk.obj);
        const is_symbol_ident = switch (_.host.expr_kind(_.host.ctx, obj)) { .Ident n => n == ATOM_SYMBOL, else => false };
        if (is_symbol_ident && _.host.binding(_.host.ctx, obj).isFree()) {
            return _.host.symbol_name_atom(_.host.ctx, _.host.atom_bytes(_.host.ctx, name));
        }
        return null;
    }

    fn isCalled(e: ExprId): bool {
        const callee = _.findOutermostCast(e);
        const p_opt = _.host.parent_expr(_.host.ctx, callee);
        if (p_opt == null) return false;
        return switch (_.host.expr_kind(_.host.ctx, p_opt.?)) { .Call c => _.host.call_record(_.host.ctx, c).callee == callee, else => false };
    }

    fn isDeleteOperand(e: ExprId): bool {
        const p_opt = _.host.parent_expr(_.host.ctx, _.findOutermostCast(e));
        if (p_opt == null) return false;
        return switch (_.host.expr_kind(_.host.ctx, p_opt.?)) { .Unary u => u.op == .Delete, else => false };
    }

    fn isDefineRoot(ident: ExprId): bool {
        return !_.host.inputs_is_empty(_.host.ctx)
            && _.host.is_evaluated_ident(_.host.ctx, ident)
            && !_.host.is_in_with_scope(_.host.ctx, ident)
            && !_.isDeleteOperand(ident);
    }

    ~init() {
        _.names_of_undefined_cache.~init(); _.process_imports_cache.~init();
        _.exported_vars_cache.~init(); _.path_states.~init();
        _.short_circuited_links.~init(); _.initialized_reads.~init();
        _.conditions_told_by_shape.~init(); _.constant_reads.~init();
        _.reads_above_declarations.~init(); _.constants_outside_dead_zones.~init();
    }
}
