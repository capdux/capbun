// Source: bun-v1.5.0 src/sema/fold/folder.rs | Eco: standalone
//! Core constant folder orchestrator: evaluates expressions, tracks side-effect levels, and freezes fold decisions.

pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32; pub type SymbolId = u32;
pub type KnownValueId = u32; pub type ConstantId = u32; pub type DecisionId = u32;
pub type ImportSpecifier = u32; pub type MadeByCall = u32; pub type FoldError = u32;
pub type DataValuePtr = *const void!;

pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;

pub enum Effects: u8 {
    Unknown = 0, LeftOutUnderMinifySyntax = 1, LeftOutByBunRun = 2,
    TypeTest = 3, DeadZoneCheck = 4, MemberRead = 5, None = 6,
}

pub enum ValueTag: u8 { Unknown, Known }
pub struct Value {
    tag: ValueTag = .Unknown, id: KnownValueId = 0,
    is_num: bool = false, is_finite_num: bool = false, is_nan_val: bool = false,
    static fn unknown(): Value { return Value{}; }
    fn isUnknown(): bool { return _.tag == .Unknown; }
    fn isNumber(): bool { return _.tag == .Known && _.is_num; }
    fn isFiniteNumber(): bool { return _.tag == .Known && _.is_finite_num; }
    fn isNan(): bool { return _.tag == .Known && _.is_nan_val; }
}

pub struct Folded {
    value: Value = Value{}, effects: Effects = .Unknown,
    static fn unknown(): Folded { return Folded{ value: Value.unknown(), effects: .Unknown }; }
    static fn init(value: Value, effects: Effects): Folded { return Folded{ value: value, effects: effects }; }
    static fn constant(v: Value): Folded { return Folded{ value: v, effects: .None }; }
}

pub union(enum) FoldedValue { unknown: void, constant: ConstantId, constant_outside_dead_zone: ConstantId }
pub union(enum) HostValue { data: DataValuePtr, deferred: void }
pub struct HostValueEntry { expr: ExprId, value: HostValue }
pub union(enum) Decision { unknown: void, constant: ConstantId, data: DataValuePtr, global_path: Atom, deferred_data: void }
pub struct DecidedEntry { expr: ExprId, decision: Decision }
pub struct SpecifierEntry { expr: ExprId, spec: ImportSpecifier }
pub struct ExprAtomEntry { expr: ExprId, name: Atom }
pub struct ExprCallEntry { expr: ExprId, call: MadeByCall }
pub struct ExprConstEntry { expr: ExprId, constant: ConstantId }
pub struct ExprPair { read: ExprId, init_expr: ExprId }
pub struct ExprErrEntry { expr: ExprId, fold_err: FoldError }
pub struct FoldedConstant { expr: ExprId, constant: ConstantId, checks_dead_zone: bool, is_known_to_bun_run: bool }
pub struct FoldInputs { max_string_bytes: usize = 0, max_pattern_bytes: usize = 0 }
pub enum ExprKindTag: u8 { ImportMeta, Binary, Other }
pub union(enum) Parent { none: void, expr: ExprId, other: void }

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { return if (_.len == 0) [] else unsafe { _.ptr.?[0.._.len] }; }
    fn reserve(*_, extra: usize) {
        const need = _.len + extra;
        if (need <= _.cap) return;
        let nc = if (_.cap == 0) 8 else _.cap;
        while (nc < need) nc *= 2;
        unsafe {
            const mem = if (_.cap == 0) std.heap.c_allocator.alloc(T, nc) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap = mem.len;
        }
    }
    fn push(*_, item: T) { if (_.len == _.cap) _.reserve(1); unsafe { _.ptr.?[_.len] = item; } _.len += 1; }
    fn fill(*_, count: usize, val: T) {
        _.reserve(count);
        let i: usize = 0;
        while (i < count) : (i += 1) unsafe { _.ptr.?[i] = val; }
        _.len = count;
    }
    fn cloneCopy(): VecBuf<T> {
        let out = VecBuf<T>{};
        out.reserve(_.len);
        let i: usize = 0;
        while (i < _.len) : (i += 1) unsafe { out.ptr.?[i] = _.ptr.?[i]; }
        out.len = _.len;
        return out;
    }
    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub struct PositionSet {
    words: VecBuf<u64> = VecBuf<u64>{}, bit_len: usize = 0,

    static fn init(len: usize): PositionSet {
        let ps = PositionSet{ bit_len: len };
        ps.words.fill((len + 63) / 64, 0);
        return ps;
    }
    fn insert(*_, idx: usize) {
        if (idx >= _.bit_len) return;
        const b: u6 = (idx % 64) as u6;
        unsafe { _.words.ptr.?[idx / 64] |= (1 as u64) << b; }
    }
    fn contains(idx: usize): bool {
        if (idx >= _.bit_len) return false;
        const b: u6 = (idx % 64) as u6;
        return ((unsafe { _.words.ptr.?[idx / 64] }) & ((1 as u64) << b)) != 0;
    }
    fn isNonEmpty(): bool {
        for (w of _.words.slice()) { if (w != 0) return true; }
        return false;
    }
    fn eql(other: *const PositionSet!): bool {
        if (_.bit_len != (unsafe { other.bit_len })) return false;
        const a = _.words.slice(); const b = unsafe { other.words.slice() };
        if (a.len != b.len) return false;
        let i: usize = 0;
        while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
        return true;
    }
    fn cloneSet(): PositionSet { return PositionSet{ words: _.words.cloneCopy(), bit_len: _.bit_len }; }
    ~init() {}
}

pub struct MarkedNodes { exprs: PositionSet = PositionSet{}, stmts: PositionSet = PositionSet{}, functions: PositionSet = PositionSet{}, ~init() {} }
pub struct DeadRoots { all: PositionSet = PositionSet{}, in_bun_run: PositionSet = PositionSet{}, ~init() {} }

pub struct Conditions {
    slots: VecBuf<bool?> = VecBuf<bool?>{},
    static fn init(len: usize): Conditions { let c = Conditions{}; c.slots.fill(len, null); return c; }
    fn get(e: ExprId): bool? {
        const idx = e as usize;
        return if (idx >= _.slots.len) null else unsafe { _.slots.ptr.?[idx] };
    }
    fn insert(*_, e: ExprId, is_truthy: bool) {
        const idx = e as usize;
        if (idx < _.slots.len) unsafe { _.slots.ptr.?[idx] = is_truthy; }
    }
    ~init() {}
}

pub struct Decisions {
    decided: VecBuf<DecidedEntry> = VecBuf<DecidedEntry>{},
    is_decided: PositionSet = PositionSet{},
    constants: VecBuf<FoldedConstant> = VecBuf<FoldedConstant>{},
    is_constant: PositionSet = PositionSet{},
    strings_and_numbers_of_bun_run_alone: PositionSet = PositionSet{},
    strings_and_numbers_under_minify_syntax: PositionSet = PositionSet{},
    specifiers: VecBuf<SpecifierEntry> = VecBuf<SpecifierEntry>{},
    paths_from_own_directory: VecBuf<ExprId> = VecBuf<ExprId>{},
    paths_made_by_calls: VecBuf<ExprId> = VecBuf<ExprId>{},
    paths_written_from_own_directory: VecBuf<ExprAtomEntry> = VecBuf<ExprAtomEntry>{},
    names_made_by_calls: VecBuf<ExprCallEntry> = VecBuf<ExprCallEntry>{},
    data_literals: PositionSet = PositionSet{},
    dead_exprs: PositionSet = PositionSet{},
    dead_stmts: PositionSet = PositionSet{},
    dead_exprs_in_bun_run: PositionSet = PositionSet{},
    dead_stmts_in_bun_run: PositionSet = PositionSet{},
    dead_exprs_under_minify_syntax: PositionSet = PositionSet{},
    dead_stmts_under_minify_syntax: PositionSet = PositionSet{},
    dead_functions: PositionSet = PositionSet{},
    short_circuited_links: PositionSet = PositionSet{},
    constant_reads: VecBuf<ExprConstEntry> = VecBuf<ExprConstEntry>{},
    constants_outside_dead_zones: VecBuf<ExprConstEntry> = VecBuf<ExprConstEntry>{},
    truthy_without_effects: PositionSet = PositionSet{},
    member_reads: PositionSet = PositionSet{},
    folded_under_minify_syntax: PositionSet = PositionSet{},
    goes_on_to_the_right: VecBuf<ExprId> = VecBuf<ExprId>{},
    stands_alone_in_bun_run: PositionSet = PositionSet{},
    folded_with: FoldInputs = FoldInputs{},
    fn isDeadExpr(e: ExprId): bool { return _.dead_exprs.contains(e as usize); }
    ~init() {}
}

pub struct FoldResult {
    decisions: Decisions = Decisions{},
    errors: VecBuf<FoldError> = VecBuf<FoldError>{},
    strings_over_limit: VecBuf<ExprId> = VecBuf<ExprId>{},
    asks_for_main_module: bool = false,
    imported_names: VecBuf<Atom> = VecBuf<Atom>{},
    ~init() {}
}

pub struct FolderHooks {
    ctx: *!? = null, expr_count: usize = 0,
    host_values: []const HostValueEntry = [], inputs: FoldInputs = FoldInputs{},
    fold_enums_fn: *const fn (*!?) void,
    is_enum_folded_ahead_fn: *const fn (*!?, ExprId) bool,
    is_enum_member_in_place_fn: *const fn (*!?, ExprId) bool,
    expr_kind_tag_fn: *const fn (*!?, ExprId) ExprKindTag,
    may_read_main_meta_fn: *const fn (*!?, ExprId) bool,
    has_main_module_operand_fn: *const fn (*!?, ExprId) bool,
    parent_of_expr_fn: *const fn (*!?, ExprId) Parent,
    over_limit_count_fn: *const fn (*!?) usize,
    fold_expr_fn: *const fn (*!?, ExprId) Folded,
    has_operand_folded_by_build_alone_fn: *const fn (*!?, ExprId) bool,
    converts_operand_to_number_fn: *const fn (*!?, ExprId) bool,
    tells_condition_by_shape_fn: *const fn (*!?, ExprId) bool,
    note_fold_under_minify_fn: *const fn (*!?, ExprId, Value) void,
    is_computed_by_parser_fn: *const fn (*!?, ExprId) bool,
    decision_of_data_fn: *const fn (*!?, DataValuePtr) Decision,
    value_of_constant_fn: *const fn (*!?, ConstantId) Value,
    to_boolean_fn: *const fn (*!?, KnownValueId) bool,
    to_constant_fn: *const fn (*!?, KnownValueId) ConstantId,
    is_string_fn: *const fn (*!?, KnownValueId) bool,
    is_literal_constant_fn: *const fn (*!?, ExprId) bool,
    is_folded_by_bun_run_fn: *const fn (*!?, ExprId) bool,
    is_truthy_without_effects_fn: *const fn (*!?, ExprId) bool,
    find_dead_roots_fn: *const fn (*!?, bool) DeadRoots,
    mark_nodes_below_fn: *const fn (*!?, *const PositionSet!) MarkedNodes,
    collect_constants_under_minify_fn: *const fn (*!?) PositionSet,
    collect_imported_names_fn: *const fn (*!?) VecBuf<Atom>,
}

fn sortExprIds(buf: *VecBuf<ExprId>) {
    let i: usize = 1;
    while (i < buf.len) : (i += 1) {
        const key = unsafe { buf.ptr.?[i] }; let j = i;
        while (j > 0 && (unsafe { buf.ptr.?[j - 1] }) > key) : (j -= 1) unsafe { buf.ptr.?[j] = buf.ptr.?[j - 1]; }
        unsafe { buf.ptr.?[j] = key; }
    }
}

fn sortDecided(buf: *VecBuf<DecidedEntry>) {
    let i: usize = 1;
    while (i < buf.len) : (i += 1) {
        const key = unsafe { buf.ptr.?[i] }; let j = i;
        while (j > 0 && (unsafe { buf.ptr.?[j - 1].expr }) > key.expr) : (j -= 1) unsafe { buf.ptr.?[j] = buf.ptr.?[j - 1]; }
        unsafe { buf.ptr.?[j] = key; }
    }
}

fn sortSpecifiers(buf: *VecBuf<SpecifierEntry>) {
    let i: usize = 1;
    while (i < buf.len) : (i += 1) {
        const key = unsafe { buf.ptr.?[i] }; let j = i;
        while (j > 0 && (unsafe { buf.ptr.?[j - 1].expr }) > key.expr) : (j -= 1) unsafe { buf.ptr.?[j] = buf.ptr.?[j - 1]; }
        unsafe { buf.ptr.?[j] = key; }
    }
}

fn sortNamesByCall(buf: *VecBuf<ExprCallEntry>) {
    let i: usize = 1;
    while (i < buf.len) : (i += 1) {
        const key = unsafe { buf.ptr.?[i] }; let j = i;
        while (j > 0 && (unsafe { buf.ptr.?[j - 1].expr }) > key.expr) : (j -= 1) unsafe { buf.ptr.?[j] = buf.ptr.?[j - 1]; }
        unsafe { buf.ptr.?[j] = key; }
    }
}

fn sortAndDedupReads(reads: []const ExprConstEntry): VecBuf<ExprConstEntry> {
    let out = VecBuf<ExprConstEntry>{};
    for (r of reads) out.push(r);
    let i: usize = 1;
    while (i < out.len) : (i += 1) {
        const key = unsafe { out.ptr.?[i] }; let j = i;
        while (j > 0 && (unsafe { out.ptr.?[j - 1].expr }) > key.expr) : (j -= 1) unsafe { out.ptr.?[j] = out.ptr.?[j - 1]; }
        unsafe { out.ptr.?[j] = key; }
    }
    if (out.len > 1) {
        let w: usize = 1; let r: usize = 1;
        while (r < out.len) : (r += 1) {
            if ((unsafe { out.ptr.?[r].expr }) != (unsafe { out.ptr.?[w - 1].expr })) {
                unsafe { out.ptr.?[w] = out.ptr.?[r]; }
                w += 1;
            }
        }
        out.len = w;
    }
    return out;
}

fn binarySearchHostValue(entries: []const HostValueEntry, target: ExprId): usize? {
    let lo: usize = 0; let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (entries[mid].expr < target) { lo = mid + 1; } else if (entries[mid].expr > target) { hi = mid; } else return mid;
    }
    return null;
}

pub struct Folder {
    hooks: FolderHooks,
    asks_for_main_module: bool = false, assumes_minify_syntax: bool = false,
    values: VecBuf<Value> = VecBuf<Value>{}, effects: VecBuf<Effects> = VecBuf<Effects>{},
    data_literals: PositionSet = PositionSet{}, decided: VecBuf<DecidedEntry> = VecBuf<DecidedEntry>{},
    specifiers: VecBuf<SpecifierEntry> = VecBuf<SpecifierEntry>{},
    paths_from_own_directory: VecBuf<ExprId> = VecBuf<ExprId>{}, paths_made_by_calls: VecBuf<ExprId> = VecBuf<ExprId>{},
    paths_written_from_own_directory: VecBuf<ExprAtomEntry> = VecBuf<ExprAtomEntry>{},
    names_made_by_calls: VecBuf<ExprCallEntry> = VecBuf<ExprCallEntry>{},
    folded_by_build_alone: PositionSet = PositionSet{}, folded_under_minify_syntax: PositionSet = PositionSet{},
    conditions_told_under_minify_syntax: PositionSet = PositionSet{}, numbers_of_parser: PositionSet = PositionSet{},
    conditions_told_by_shape: PositionSet = PositionSet{}, conditions: Conditions = Conditions{},
    short_circuited_links: PositionSet = PositionSet{}, constant_reads: VecBuf<ExprConstEntry> = VecBuf<ExprConstEntry>{},
    initialized_reads: PositionSet = PositionSet{}, constants_outside_dead_zones: VecBuf<ExprConstEntry> = VecBuf<ExprConstEntry>{},
    reads_above_declarations: VecBuf<ExprPair> = VecBuf<ExprPair>{}, goes_on_to_the_right: VecBuf<ExprId> = VecBuf<ExprId>{},
    stands_alone_in_bun_run: PositionSet = PositionSet{}, call_errors: VecBuf<ExprErrEntry> = VecBuf<ExprErrEntry>{},
    strings_over_limit: VecBuf<ExprId> = VecBuf<ExprId>{},

    static fn run(hooks: FolderHooks, initial_errors: []const FoldError): FoldResult {
        const n = hooks.expr_count;
        let values = VecBuf<Value>{}; values.fill(n, Value.unknown());
        let effects = VecBuf<Effects>{}; effects.fill(n, .Unknown);
        let folder = Folder{
            hooks: hooks, values: move values, effects: move effects,
            data_literals: PositionSet.init(n), folded_by_build_alone: PositionSet.init(n),
            folded_under_minify_syntax: PositionSet.init(n), conditions_told_under_minify_syntax: PositionSet.init(n),
            numbers_of_parser: PositionSet.init(n), conditions_told_by_shape: PositionSet.init(n),
            conditions: Conditions.init(n), short_circuited_links: PositionSet.init(n),
            initialized_reads: PositionSet.init(n), stands_alone_in_bun_run: PositionSet.init(n),
        };
        folder.foldExprs();
        return folder.finish(initial_errors);
    }

    fn foldExprs(*_) {
        _.hooks.fold_enums_fn(_.hooks.ctx);
        let i: usize = 0;
        while (i < _.hooks.expr_count) : (i += 1) {
            const e = i as ExprId;
            if (!_.hooks.is_enum_folded_ahead_fn(_.hooks.ctx, e)) _.foldAt(e);
        }
    }

    fn foldAt(*_, e: ExprId) {
        const index = e as usize;
        switch (_.hooks.expr_kind_tag_fn(_.hooks.ctx, e)) {
            .ImportMeta => { if (_.hooks.may_read_main_meta_fn(_.hooks.ctx, e)) _.asks_for_main_module = true; },
            .Binary => { if (_.hooks.has_main_module_operand_fn(_.hooks.ctx, e)) _.asks_for_main_module = true; },
            .Other => {},
        }
        switch (_.hooks.parent_of_expr_fn(_.hooks.ctx, e)) {
            .none => { return; },
            else => {},
        }
        const over_before = _.hooks.over_limit_count_fn(_.hooks.ctx);
        const hv_idx = binarySearchHostValue(_.hooks.host_values, e);
        const res = if (hv_idx != null)
            _.decideHostValue(e, _.hooks.host_values[hv_idx.?].value)
        else
            _.hooks.fold_expr_fn(_.hooks.ctx, e);
        if (_.hooks.over_limit_count_fn(_.hooks.ctx) != over_before) _.strings_over_limit.push(e);
        const has_op_build = _.hooks.has_operand_folded_by_build_alone_fn(_.hooks.ctx, e);
        if (!has_op_build && res.value.isUnknown()) return;
        const is_nan = res.value.isNan();
        const is_left_rt = is_nan && _.hooks.converts_operand_to_number_fn(_.hooks.ctx, e);
        const is_build_alone = has_op_build || is_left_rt;
        if (is_build_alone) {
            const was_marked = _.folded_by_build_alone.contains(index);
            _.folded_by_build_alone.insert(index);
            if (_.hooks.tells_condition_by_shape_fn(_.hooks.ctx, e)) _.conditions_told_by_shape.insert(index);
            if (!was_marked && !is_left_rt) _.hooks.note_fold_under_minify_fn(_.hooks.ctx, e, res.value);
        }
        const is_printed_num = res.value.isFiniteNumber() && !_.folded_by_build_alone.contains(index);
        const is_num_parser = is_printed_num || (res.value.isNumber() && _.hooks.is_computed_by_parser_fn(_.hooks.ctx, e));
        if (is_num_parser) _.numbers_of_parser.insert(index);
        if (is_nan && is_build_alone && !is_num_parser) {
            _.conditions.insert(e, false);
            unsafe { _.effects.ptr.?[index] = res.effects; }
        } else if (!res.value.isUnknown()) {
            unsafe { _.values.ptr.?[index] = res.value; _.effects.ptr.?[index] = res.effects; }
        }
    }

    fn decideHostValue(*_, e: ExprId, val: HostValue): Folded {
        return switch (val) {
            .data ptr => _.decide(e, _.hooks.decision_of_data_fn(_.hooks.ctx, ptr)),
            .deferred => _.decide(e, Decision{ deferred_data: {} }),
        };
    }

    fn decide(*_, e: ExprId, decision: Decision): Folded {
        _.decided.push(DecidedEntry{ expr: e, decision: decision });
        switch (decision) {
            .constant cid => return Folded.constant(_.hooks.value_of_constant_fn(_.hooks.ctx, cid)),
            .data => { _.data_literals.insert(e as usize); return Folded.unknown(); },
            .unknown, .global_path, .deferred_data => return Folded.unknown(),
        }
    }

    fn folded(e: ExprId): Folded {
        const idx = e as usize;
        if (idx >= _.values.len || idx >= _.effects.len) return Folded.unknown();
        return Folded.init(unsafe { _.values.ptr.?[idx] }, unsafe { _.effects.ptr.?[idx] });
    }

    fn condition(e: ExprId): bool? {
        const f = _.folded(e);
        if (!f.value.isUnknown()) return _.hooks.to_boolean_fn(_.hooks.ctx, f.value.id);
        return _.conditions.get(e);
    }

    fn copyCondition(*_, e: ExprId, source: ExprId) {
        if (is_truthy := _.conditions.get(source)) _.conditions.insert(e, is_truthy);
    }

    fn foldedValue(e: ExprId): FoldedValue {
        const f = _.folded(e);
        if (f.value.isUnknown()) return FoldedValue{ unknown: {} };
        return switch (f.effects) {
            .None => FoldedValue{ constant: _.hooks.to_constant_fn(_.hooks.ctx, f.value.id) },
            .TypeTest, .DeadZoneCheck, .MemberRead => FoldedValue{
                constant_outside_dead_zone: _.hooks.to_constant_fn(_.hooks.ctx, f.value.id),
            },
            .Unknown, .LeftOutUnderMinifySyntax, .LeftOutByBunRun => FoldedValue{ unknown: {} },
        };
    }

    fn parentExpr(e: ExprId): ExprId? {
        return switch (_.hooks.parent_of_expr_fn(_.hooks.ctx, e)) {
            .expr p => if (p != EXPR_NONE) p else null,
            else => null,
        };
    }

    fn collectConstants(dead: *const MarkedNodes!): VecBuf<FoldedConstant> {
        let out = VecBuf<FoldedConstant>{};
        let i: usize = 0;
        while (i < _.values.len) : (i += 1) {
            const v = unsafe { _.values.ptr.?[i] };
            if (v.isUnknown() || (unsafe { dead.exprs.contains(i) })) continue;
            const expr = i as ExprId;
            if (_.hooks.is_literal_constant_fn(_.hooks.ctx, expr)) continue;
            switch (_.foldedValue(expr)) {
                .unknown => continue,
                .constant cid => out.push(FoldedConstant{
                    expr: expr, constant: cid, checks_dead_zone: false,
                    is_known_to_bun_run: _.hooks.is_folded_by_bun_run_fn(_.hooks.ctx, expr),
                }),
                .constant_outside_dead_zone cid => out.push(FoldedConstant{
                    expr: expr, constant: cid, checks_dead_zone: true,
                    is_known_to_bun_run: _.hooks.is_folded_by_bun_run_fn(_.hooks.ctx, expr),
                }),
            }
        }
        return out;
    }

    fn collectConstantsOutsideDeadZones(): VecBuf<ExprConstEntry> {
        let reads = _.constants_outside_dead_zones.cloneCopy();
        for (pair of _.reads_above_declarations.slice()) {
            switch (_.foldedValue(pair.init_expr)) {
                .constant cid => reads.push(ExprConstEntry{ expr: pair.read, constant: cid }),
                else => {},
            }
        }
        return sortAndDedupReads(reads.slice());
    }

    fn collectStringsAndNumbersBehindLeftOut(dead: *const MarkedNodes!, least: Effects): PositionSet {
        let found = PositionSet.init(_.hooks.expr_count);
        const least_ord = @intFromEnum(least);
        const max_ord = @intFromEnum(Effects.LeftOutByBunRun);
        let i: usize = 0;
        while (i < _.effects.len) : (i += 1) {
            const eff_ord = @intFromEnum(unsafe { _.effects.ptr.?[i] });
            if (eff_ord < least_ord || eff_ord > max_ord || (unsafe { dead.exprs.contains(i) })) continue;
            const expr = i as ExprId;
            if (_.hooks.is_enum_member_in_place_fn(_.hooks.ctx, expr)) continue;
            const v = unsafe { _.values.ptr.?[i] };
            const is_str_or_num = !v.isUnknown() && (v.isNumber() || _.hooks.is_string_fn(_.hooks.ctx, v.id));
            if (is_str_or_num && _.hooks.is_folded_by_bun_run_fn(_.hooks.ctx, expr)) found.insert(i);
        }
        return found;
    }

    fn collectTruthyWithoutEffects(): PositionSet {
        let found = PositionSet.init(_.hooks.expr_count);
        let i: usize = 0;
        while (i < _.conditions.slots.len) : (i += 1) {
            if ((unsafe { _.conditions.slots.ptr.?[i] }) != null && _.hooks.is_truthy_without_effects_fn(_.hooks.ctx, i as ExprId)) {
                found.insert(i);
            }
        }
        return found;
    }

    fn collectMemberReads(): PositionSet {
        let found = PositionSet.init(_.hooks.expr_count);
        let i: usize = 0;
        while (i < _.effects.len) : (i += 1) {
            if ((unsafe { _.effects.ptr.?[i] }) == .MemberRead) found.insert(i);
        }
        return found;
    }

    fn finish(move _, errors_in: []const FoldError): FoldResult {
        let errors = VecBuf<FoldError>{};
        for (e of errors_in) errors.push(e);
        sortDecided(*_.decided); sortExprIds(*_.strings_over_limit); sortSpecifiers(*_.specifiers);
        sortExprIds(*_.paths_from_own_directory); sortExprIds(*_.paths_made_by_calls); sortNamesByCall(*_.names_made_by_calls);

        let roots = _.hooks.find_dead_roots_fn(_.hooks.ctx, false);
        const folds_more = _.folded_under_minify_syntax.isNonEmpty() || _.conditions_told_under_minify_syntax.isNonEmpty();

        let dead = _.hooks.mark_nodes_below_fn(_.hooks.ctx, unsafe { &roots.all });
        let dead_exprs_bun = dead.exprs.cloneSet();
        let dead_stmts_bun = dead.stmts.cloneSet();
        if (!roots.in_bun_run.eql(unsafe { &roots.all })) {
            let db = _.hooks.mark_nodes_below_fn(_.hooks.ctx, unsafe { &roots.in_bun_run });
            dead_exprs_bun = move db.exprs; dead_stmts_bun = move db.stmts;
        }
        let dead_exprs_min = dead_exprs_bun.cloneSet();
        let dead_stmts_min = dead_stmts_bun.cloneSet();
        if (folds_more) {
            let min_roots = _.hooks.find_dead_roots_fn(_.hooks.ctx, true);
            if (!min_roots.in_bun_run.eql(unsafe { &roots.in_bun_run })) {
                let dm = _.hooks.mark_nodes_below_fn(_.hooks.ctx, unsafe { &min_roots.in_bun_run });
                dead_exprs_min = move dm.exprs; dead_stmts_min = move dm.stmts;
            }
        }

        let constants = _.collectConstants(unsafe { &dead });
        let is_decided = PositionSet.init(_.hooks.expr_count);
        for (entry of _.decided.slice()) is_decided.insert(entry.expr as usize);
        let is_constant = PositionSet.init(_.hooks.expr_count);
        for (entry of constants.slice()) is_constant.insert(entry.expr as usize);

        let sn_bun = _.collectStringsAndNumbersBehindLeftOut(unsafe { &dead }, .LeftOutByBunRun);
        let sn_min = _.collectStringsAndNumbersBehindLeftOut(unsafe { &dead }, .LeftOutUnderMinifySyntax);

        let const_reads = sortAndDedupReads(_.constant_reads.slice());
        let const_outside = _.collectConstantsOutsideDeadZones();
        let truthy = _.collectTruthyWithoutEffects();
        let mem_reads = _.collectMemberReads();
        let folded_min = _.hooks.collect_constants_under_minify_fn(_.hooks.ctx);
        let imported = _.hooks.collect_imported_names_fn(_.hooks.ctx);

        for (ce of _.call_errors.slice()) {
            if (!dead.exprs.contains(ce.expr as usize)) errors.push(ce.fold_err);
        }

        let decisions = Decisions{
            decided: move _.decided, is_decided: move is_decided, constants: move constants, is_constant: move is_constant,
            strings_and_numbers_of_bun_run_alone: move sn_bun, strings_and_numbers_under_minify_syntax: move sn_min,
            specifiers: move _.specifiers, paths_from_own_directory: move _.paths_from_own_directory,
            paths_made_by_calls: move _.paths_made_by_calls, paths_written_from_own_directory: move _.paths_written_from_own_directory,
            names_made_by_calls: move _.names_made_by_calls, data_literals: move _.data_literals,
            dead_exprs: move dead.exprs, dead_stmts: move dead.stmts,
            dead_exprs_in_bun_run: move dead_exprs_bun, dead_stmts_in_bun_run: move dead_stmts_bun,
            dead_exprs_under_minify_syntax: move dead_exprs_min, dead_stmts_under_minify_syntax: move dead_stmts_min,
            dead_functions: move dead.functions, short_circuited_links: move _.short_circuited_links,
            constant_reads: move const_reads, constants_outside_dead_zones: move const_outside,
            truthy_without_effects: move truthy, member_reads: move mem_reads,
            folded_under_minify_syntax: move folded_min, goes_on_to_the_right: move _.goes_on_to_the_right,
            stands_alone_in_bun_run: move _.stands_alone_in_bun_run, folded_with: _.hooks.inputs,
        };
        return FoldResult{
            decisions: move decisions, errors: move errors, strings_over_limit: move _.strings_over_limit,
            asks_for_main_module: _.asks_for_main_module, imported_names: move imported,
        };
    }

    ~init() {}
}
