// Source: bun-v1.5.0 src/sema/bind/static_referent/stored_by_calls.rs | Eco: standalone
//! Traces helper calls that store properties into exports objects under static string keys.

pub type Atom = u32;
pub type ExprId = u32;
pub type FnId = u32;
pub type CallId = u32;
pub type PatId = u32;
pub type SymbolId = u32;
pub type OwnerId = u32;
pub type CallNodeId = u32;
pub const NONE_ID: u32 = 0xFFFF_FFFF;

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const mem = unsafe { std.heap.page_allocator.alloc(T, new_cap) } catch return;
            if (old := _.ptr) {
                if (_.len > 0) unsafe { std.mem.copyForwards(T, mem[0.._.len], old[0.._.len]); }
                unsafe { std.heap.page_allocator.free(old[0.._.cap]); }
            }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
        if (_.ptr != null) { unsafe { _.ptr.?[_.len] = item; } _.len += 1; }
    }
    fn pop(*_) { if (_.len > 0) _.len -= 1; }
    ~init() { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; } }
}

pub struct EnteredCall { function: FnId = NONE_ID, call: CallId = NONE_ID, around_call: CallNodeId = NONE_ID, around_function: CallNodeId = NONE_ID }

pub struct CallArena {
    nodes: VecBuf<EnteredCall> = VecBuf<EnteredCall>{},
    ~init() { _.nodes.~init(); }
    fn push(*_, node: EnteredCall): CallNodeId { const id: CallNodeId = @intCast(_.nodes.len); _.nodes.push(node); return id; }
    fn get(id: CallNodeId): EnteredCall? { const s = _.nodes.slice(); return if (id == NONE_ID || id >= s.len) null else s[id]; }
}

pub struct Closure { function: FnId = NONE_ID, around: CallNodeId = NONE_ID }
pub struct ValueItem { expr: ExprId = NONE_ID, around: CallNodeId = NONE_ID }
pub struct OpenEntry { expr: ExprId = NONE_ID, call: CallId = NONE_ID }
pub struct NameAndValue { name: Atom = NONE_ID, value: ExprId = NONE_ID }
pub struct ParamPlace { function: FnId = NONE_ID, index: usize = 0 }
pub struct StoredEntry { owner: OwnerId = 0, name: Atom = NONE_ID, value: ExprId? = null }
pub struct OwnerCacheEntry { symbol: SymbolId = NONE_ID, owner: OwnerId? = null }
pub struct IdRange { start: u32 = 0, len: u32 = 0 }
pub struct AssignInfo { is_plain: bool = true, target: ExprId = NONE_ID, value: ExprId = NONE_ID }
pub struct CondInfo { yes: ExprId = NONE_ID, no: ExprId = NONE_ID }
pub struct ComputedMember { holder: ExprId = NONE_ID, under: ExprId = NONE_ID }
pub struct CallInfo { callee: ExprId = NONE_ID, args: IdRange = IdRange{} }

pub union(enum) ExprKind { Call: CallId, String: Atom, Spread, Fn: FnId, Ident: Atom, Assign: AssignInfo, Cond: CondInfo, Other }
pub union(enum) Binding { Free, Symbol: SymbolId, Other }
pub enum BindingKind: u8 { Parameter, Other }
pub union(enum) BindingInitializer { Function: FnId, Expression: ExprId, Other }
pub union(enum) FnOwner { Expr: ExprId, Other }
pub union(enum) Parent { Expr: ExprId, Other }

pub type OptComputedMember = ComputedMember?;
pub type OptExprId = ExprId?;
pub type OptParamPlace = ParamPlace?;
pub type OptOwnerId = OwnerId?;
pub type OptCallId = CallId?;

pub const SkipTypeAssertFn = *const fn (*const void!, ExprId) ExprId;
pub const MemberKeyComputedFn = *const fn (*const void!, ExprId) OptComputedMember;
pub const FindArgAtFn = *const fn (*const void!, CallId, usize) OptExprId;
pub const FindOnlyReturnedFn = *const fn (*const void!, FnId) OptExprId;
pub const FindParamPlaceFn = *const fn (*const void!, SymbolId) OptParamPlace;
pub const ReadsExportsFn = *const fn (*const void!, ExprId) bool;
pub const FindOwnerFn = *const fn (*const void!, ExprId) OptOwnerId;
pub const BindingFn = *const fn (*const void!, ExprId) Binding;
pub const BindingKindFn = *const fn (*const void!, SymbolId) BindingKind;
pub const IsStableFn = *const fn (*const void!, SymbolId) bool;
pub const BindingInitFn = *const fn (*const void!, SymbolId) BindingInitializer;
pub const ParentOfExprFn = *const fn (*const void!, ExprId) Parent;
pub const GetIifeFn = *const fn (*const void!, FnId) OptCallId;

pub struct HirFileView {
    ctx: *const void!, exprs: []const ExprKind = [], calls: []const CallInfo = [],
    arg_ids: []const ExprId = [], fn_params: []const IdRange = [], param_pats: []const PatId = [],
    skip_type_assertions: SkipTypeAssertFn, member_key_computed: MemberKeyComputedFn,
    find_argument_at: FindArgAtFn, find_only_returned_value: FindOnlyReturnedFn,
}

pub struct BoundView {
    ctx: *const void!, pat_symbol: []const SymbolId = [], fn_owners: []const FnOwner = [],
    binding_fn: BindingFn, binding_kind_fn: BindingKindFn, is_stable_binding_fn: IsStableFn,
    binding_initializer_fn: BindingInitFn, parent_of_expr_fn: ParentOfExprFn,
    get_iife_fn: GetIifeFn, find_place_of_plain_parameter: FindParamPlaceFn,
    reads_exports_object: ReadsExportsFn,
}

pub struct StoredExportsMap {
    entries: VecBuf<StoredEntry> = VecBuf<StoredEntry>{},
    ~init() { _.entries.~init(); }
    fn record(*_, owner: OwnerId, name: Atom, value: ExprId) {
        for (*entry of _.entries.sliceMut()) {
            if (entry.owner == owner && entry.name == name) { entry.value = null; return; }
        }
        _.entries.push(StoredEntry{ owner: owner, name: name, value: value });
    }
}

struct Search {
    hir: HirFileView, bound: BoundView,
    find_owner_ctx: *const void!, find_owner_of_exports: FindOwnerFn,
    open: VecBuf<OpenEntry> = VecBuf<OpenEntry>{}, arena: CallArena = CallArena{},

    ~init() { _.open.~init(); _.arena.~init(); }

    fn findOwnerOfStores(*_, callee: ExprId): OwnerId? {
        let callees = VecBuf<Closure>{};
        _.findClosures(callee, NONE_ID, *callees);
        for (c of callees.slice()) {
            if (owner := _.storesSecondUnderFirstInExports(c)) return owner;
        }
        return null;
    }

    fn symbolNamedBy(expr: ExprId): SymbolId? {
        const unwrapped = _.hir.skip_type_assertions(_.hir.ctx, expr);
        if (_.hir.exprs[unwrapped] != .Ident) return null;
        return switch (_.bound.binding_fn(_.bound.ctx, unwrapped)) { .Symbol sym => sym, else => null };
    }

    fn symbolOfParameter(function: FnId, index: usize): SymbolId? {
        const range = _.hir.fn_params[function];
        if (index >= range.len) return null;
        const param_id: usize = @as(usize, @intCast(range.start)) + index;
        const sym = _.bound.pat_symbol[_.hir.param_pats[param_id]];
        if (sym == NONE_ID) return null;
        const place_opt = _.bound.find_place_of_plain_parameter(_.bound.ctx, sym);
        if (place_opt == null) return null;
        const place = place_opt.?;
        if (place.function == function && place.index == index && _.bound.is_stable_binding_fn(_.bound.ctx, sym)) return sym;
        return null;
    }

    fn findArgumentsOfFunctionHandedToCalledFunction(function: FnId, index: usize, out: *VecBuf<ValueItem>) {
        const written = switch (_.bound.fn_owners[function]) { .Expr e => e, .Other => return };
        const around = switch (_.bound.parent_of_expr_fn(_.bound.ctx, written)) { .Expr e => e, .Other => return };
        if (around >= _.hir.exprs.len) return;
        const outer = switch (_.hir.exprs[around]) { .Call c => c, else => return };
        const outer_callee = _.hir.skip_type_assertions(_.hir.ctx, _.hir.calls[outer].callee);
        const called = switch (_.hir.exprs[outer_callee]) { .Fn f => f, else => return };
        const args = _.hir.calls[outer].args;
        let pos: usize? = null;
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            if (_.hir.arg_ids[@as(usize, @intCast(args.start)) + i] == written) { pos = i; break; }
        }
        if (pos == null) return;
        const position = pos.?;
        const arg_at = _.hir.find_argument_at(_.hir.ctx, outer, position);
        if (arg_at == null || arg_at.? != written) return;
        const holder_opt = _.symbolOfParameter(called, position);
        if (holder_opt == null) return;
        const holder = holder_opt.?;
        let node: usize = 0;
        while (node < _.hir.exprs.len) : (node += 1) {
            switch (_.hir.exprs[node]) {
                .Call call => {
                    if (sym := _.symbolNamedBy(_.hir.calls[call].callee)) {
                        if (sym == holder) {
                            if (argument := _.hir.find_argument_at(_.hir.ctx, call, index)) {
                                out.push(ValueItem{ expr: argument, around: NONE_ID });
                            }
                        }
                    }
                },
                else => {},
            }
        }
    }

    fn findValuesOfParameter(symbol: SymbolId, around: CallNodeId, out: *VecBuf<ValueItem>) {
        const place_opt = _.bound.find_place_of_plain_parameter(_.bound.ctx, symbol);
        if (place_opt == null || !_.bound.is_stable_binding_fn(_.bound.ctx, symbol)) return;
        const place = place_opt.?;
        let at_id = around;
        while (entered := _.arena.get(at_id)) {
            if (entered.function == place.function) {
                if (arg := _.hir.find_argument_at(_.hir.ctx, entered.call, place.index)) {
                    out.push(ValueItem{ expr: arg, around: entered.around_call });
                }
                return;
            }
            at_id = entered.around_function;
        }
        if (call := _.bound.get_iife_fn(_.bound.ctx, place.function)) {
            if (arg := _.hir.find_argument_at(_.hir.ctx, call, place.index)) {
                out.push(ValueItem{ expr: arg, around: around });
            }
            return;
        }
        _.findArgumentsOfFunctionHandedToCalledFunction(place.function, place.index, out);
    }

    fn enter(*_, expr: ExprId, around: CallNodeId): bool {
        const call_id = if (entered := _.arena.get(around)) entered.call else NONE_ID;
        for (entry of _.open.slice()) {
            if (entry.expr == expr && entry.call == call_id) return false;
        }
        _.open.push(OpenEntry{ expr: expr, call: call_id });
        return true;
    }

    fn findClosures(*_, expr: ExprId, around: CallNodeId, out: *VecBuf<Closure>) {
        const unwrapped = _.hir.skip_type_assertions(_.hir.ctx, expr);
        if (!_.enter(unwrapped, around)) return;
        defer _.open.pop();
        _.lookForClosures(unwrapped, around, out);
    }

    fn lookForClosures(*_, expr: ExprId, around: CallNodeId, out: *VecBuf<Closure>) {
        switch (_.hir.exprs[expr]) {
            .Fn function => out.push(Closure{ function: function, around: around }),
            .Ident => {
                const sym_opt = _.symbolNamedBy(expr);
                if (sym_opt == null) return;
                const sym = sym_opt.?;
                if (_.bound.binding_kind_fn(_.bound.ctx, sym) == .Parameter) {
                    let values = VecBuf<ValueItem>{};
                    _.findValuesOfParameter(sym, around, *values);
                    for (item of values.slice()) { _.findClosures(item.expr, item.around, out); }
                    return;
                }
                if (!_.bound.is_stable_binding_fn(_.bound.ctx, sym)) return;
                switch (_.bound.binding_initializer_fn(_.bound.ctx, sym)) {
                    .Function function => out.push(Closure{ function: function, around: around }),
                    .Expression value => _.findClosures(value, around, out),
                    .Other => {},
                }
            },
            .Call call => {
                let callees = VecBuf<Closure>{};
                _.findClosures(_.hir.calls[call].callee, around, *callees);
                for (callee of callees.slice()) {
                    const value_opt = _.hir.find_only_returned_value(_.hir.ctx, callee.function);
                    if (value_opt == null) continue;
                    const inside = _.arena.push(EnteredCall{
                        function: callee.function, call: call, around_call: around, around_function: callee.around,
                    });
                    _.findClosures(value_opt.?, inside, out);
                }
            },
            else => {},
        }
    }

    fn findOwnerOfObject(*_, expr: ExprId, around: CallNodeId): OwnerId? {
        const unwrapped = _.hir.skip_type_assertions(_.hir.ctx, expr);
        if (owner := _.find_owner_of_exports(_.find_owner_ctx, unwrapped)) return owner;
        const sym_opt = _.symbolNamedBy(unwrapped);
        if (sym_opt == null) return null;
        const sym = sym_opt.?;
        if (_.bound.binding_kind_fn(_.bound.ctx, sym) != .Parameter || !_.enter(unwrapped, around)) return null;
        defer _.open.pop();
        let values = VecBuf<ValueItem>{};
        _.findValuesOfParameter(sym, around, *values);
        for (item of values.slice()) {
            if (owner := _.findOwnerOfObject(item.expr, item.around)) return owner;
        }
        return null;
    }

    fn storesSecondUnderFirstInExports(*_, closure: Closure): OwnerId? {
        const key_opt = _.symbolOfParameter(closure.function, 0);
        const val_opt = _.symbolOfParameter(closure.function, 1);
        const ret_opt = _.hir.find_only_returned_value(_.hir.ctx, closure.function);
        if (key_opt == null || val_opt == null || ret_opt == null) return null;
        if (!_.enter(ret_opt.?, closure.around)) return null;
        defer _.open.pop();
        return _.returnedStoreReachesExports(closure, ret_opt.?, key_opt.?, val_opt.?);
    }

    fn returnedStoreReachesExports(*_, closure: Closure, returned: ExprId, key: SymbolId, value: SymbolId): OwnerId? {
        const unwrapped_ret = _.hir.skip_type_assertions(_.hir.ctx, returned);
        const assign = switch (_.hir.exprs[unwrapped_ret]) { .Assign a => a, else => return null };
        if (!assign.is_plain) return null;
        const member_opt = _.hir.member_key_computed(_.hir.ctx, assign.target);
        if (member_opt == null) return null;
        const member = member_opt.?;
        const under_sym = _.symbolNamedBy(member.under);
        if (under_sym == null || under_sym.? != key) return null;
        const stored = _.hir.skip_type_assertions(_.hir.ctx, assign.value);
        let arms: [2]ExprId = [ stored, NONE_ID ];
        let arm_count: usize = 1;
        switch (_.hir.exprs[stored]) {
            .Cond c => { arms[0] = c.yes; arms[1] = c.no; arm_count = 2; },
            else => {},
        }
        let handed_on: [2]ExprId = [ NONE_ID, NONE_ID ];
        let handed_count: usize = 0;
        let i: usize = 0;
        while (i < arm_count) : (i += 1) {
            const arm = _.hir.skip_type_assertions(_.hir.ctx, arms[i]);
            if (sym := _.symbolNamedBy(arm)) { if (sym == value) continue; }
            const next_call = switch (_.hir.exprs[arm]) { .Call c => c, else => return null };
            const args = _.hir.calls[next_call].args;
            if (args.len != 2) return null;
            const s0 = _.symbolNamedBy(_.hir.arg_ids[args.start]);
            const s1 = _.symbolNamedBy(_.hir.arg_ids[args.start + 1]);
            if (s0 == null || s1 == null || s0.? != key || s1.? != value) return null;
            handed_on[handed_count] = _.hir.calls[next_call].callee;
            handed_count += 1;
        }
        if (owner := _.findOwnerOfObject(member.holder, closure.around)) return owner;
        let h: usize = 0;
        while (h < handed_count) : (h += 1) {
            let next_closures = VecBuf<Closure>{};
            _.findClosures(handed_on[h], closure.around, *next_closures);
            for (next_c of next_closures.slice()) {
                if (owner := _.storesSecondUnderFirstInExports(next_c)) return owner;
            }
        }
        return null;
    }
}

fn findNameAndValue(hir: HirFileView, call: CallId): NameAndValue? {
    const args = hir.calls[call].args;
    if (args.len < 2) return null;
    const key = hir.arg_ids[args.start];
    const value = hir.arg_ids[args.start + 1];
    if (hir.exprs[value] == .Spread) return null;
    const unwrapped = hir.skip_type_assertions(hir.ctx, key);
    return switch (hir.exprs[unwrapped]) { .String name => NameAndValue{ name: name, value: value }, else => null };
}

fn readsExportsAsOwner(ctx: *const void!, expr: ExprId): OptOwnerId {
    const bound = unsafe { @as(*const BoundView, @ptrCast(ctx)) };
    return if (bound.reads_exports_object(bound.ctx, expr)) @as(OwnerId, 0) else null;
}

pub fn findValueStoredInExportsByCall(hir: HirFileView, bound: BoundView, name: Atom): ExprId? {
    const bound_ptr: *const void! = unsafe { @ptrCast(&bound) };
    let search = Search{ hir: hir, bound: bound, find_owner_ctx: bound_ptr, find_owner_of_exports: readsExportsAsOwner };
    let stored: ExprId? = null;
    for (expr of hir.exprs) {
        const call = switch (expr) { .Call c => c, else => continue };
        const pair_opt = findNameAndValue(hir, call);
        if (pair_opt == null) continue;
        const pair = pair_opt.?;
        if (pair.name != name || search.findOwnerOfStores(hir.calls[call].callee) == null) continue;
        if (stored != null) return null;
        stored = pair.value;
    }
    return stored;
}

pub fn collectExportsStoredByCalls(hir: HirFileView, bound: BoundView, find_owner_ctx: *const void!, find_owner_of_exports: FindOwnerFn): StoredExportsMap {
    let search = Search{ hir: hir, bound: bound, find_owner_ctx: find_owner_ctx, find_owner_of_exports: find_owner_of_exports };
    let owners = VecBuf<OwnerCacheEntry>{};
    let stored = StoredExportsMap{};
    for (expr of hir.exprs) {
        const call = switch (expr) { .Call c => c, else => continue };
        const callee = hir.calls[call].callee;
        const pair_opt = findNameAndValue(hir, call);
        const sym_opt = search.symbolNamedBy(callee);
        if (pair_opt == null || sym_opt == null) continue;
        const pair = pair_opt.?;
        const sym = sym_opt.?;
        let cached_owner: OwnerId? = null;
        let found_cached = false;
        for (entry of owners.slice()) {
            if (entry.symbol == sym) { cached_owner = entry.owner; found_cached = true; break; }
        }
        if (!found_cached) {
            cached_owner = search.findOwnerOfStores(callee);
            owners.push(OwnerCacheEntry{ symbol: sym, owner: cached_owner });
        }
        if (owner := cached_owner) { stored.record(owner, pair.name, pair.value); }
    }
    return move stored;
}
