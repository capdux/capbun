// Source: bun-v1.5.0 src/aot/report/outline.rs | Eco: decouple

import blocks from "./blocks.cp";
import waits_mod from "./outline/waits.cp";

pub const Blocks = blocks.Blocks;
pub const IndexRange = blocks.IndexRange;
pub const TextSpan = waits_mod.TextSpan;
pub const Scope = waits_mod.Scope;
pub const Wait = waits_mod.Wait;

/// What stands in front of the subject of a `for...of`.
pub enum LoopHead: u8 {
    Awaits = 0,
    OverNewValue = 1,
    OverVariable = 2,
    /// The loop is in another one.
    OverVariableAgain = 3,
}

/// Of two regions with one range, the first kind is the outer one.
pub enum RegionKindTag: u8 {
    /// What a loop evaluates before its first iteration.
    LoopEntry = 0,
    Loop = 1,
    LoopHead = 2,
    Handler = 3,
    Class = 4,
    FunctionRunInPlace = 5,
    /// The callback of `forEach()`, `map()` and the like.
    FunctionRunPerElement = 6,
    Function = 7,
    Copy = 8,
}

pub union(enum) RegionKind {
    LoopEntry: void,
    Loop: void,
    LoopHead: LoopHead,
    Handler: void,
    Class: void,
    FunctionRunInPlace: void,
    FunctionRunPerElement: void,
    Function: void,
    Copy: void,

    fn tagRank(): u16 {
        return switch (_) {
            .LoopEntry => 0,
            .Loop => 1,
            .LoopHead => |h| 2 + @as(u16, @intFromEnum(h)),
            .Handler => 10,
            .Class => 11,
            .FunctionRunInPlace => 12,
            .FunctionRunPerElement => 13,
            .Function => 14,
            .Copy => 15,
        };
    }

    fn isScope(): bool {
        return switch (_) {
            .Loop, .Function, .FunctionRunInPlace, .FunctionRunPerElement => true,
            else => false,
        };
    }

    fn eql(other: RegionKind): bool {
        return _.tagRank() == other.tagRank();
    }
}

pub struct CallSite {
    callee_expr: u32,
    /// Where the engine reports it.
    at: u32,
}

pub struct Region {
    range: TextSpan,
    kind: RegionKind,
    parent: u32?,
    outer_scope: u32?,
    /// The innermost function that is called from somewhere else, which may be the region itself.
    function: u32?,
    entry_of_loop: TextSpan,
    /// It's a loop or in one, as far as the function goes.
    may_be_in_loop: bool,
    runs_once: bool,
    may_run_other_code: bool,
    /// For a function that runs per element, the call that it's an argument of.
    only_call: CallSite?,
}

pub struct CallbackRunner {
    scope: Scope,
    call_at: u32,
}

/// What runs the code at a place, apart from the loops of the function itself.
pub union(enum) Runner {
    TopLevel: void,
    RunsOnce: void,
    Callback: CallbackRunner,
    OnlyCall: u32,
    Unknown: void,
}

pub struct Member {
    reported_at: u32,
    object: TextSpan,
    /// Empty if the name is computed.
    name: TextSpan,
    is_called: bool,
}

pub union(enum) ComputedUse {
    Call: u32,
    Delete: void,
    Store: void,
}

pub enum Load: u8 {
    BuiltinModule = 0,
    DataFile = 1,
    OtherModule = 2,
}

pub union(enum) Outlined {
    ProgramFile: u32,
    ForeignFile: void,
    DataFile: void,

    fn isData(): bool {
        return switch (_) {
            .DataFile => true,
            else => false,
        };
    }
}

pub struct U32Pair {
    first: u32,
    second: u32,
}

pub struct ComputedUseEntry {
    offset: u32,
    use_kind: ComputedUse,
}

pub struct LoadEntry {
    range: TextSpan,
    load: Load,
}

pub struct CalleeEntry {
    start: u32,
    callers: std.array_list.Managed(u32),
    export_sym: u64?,

    ~init() {
        _.callers.deinit();
    }
}

pub struct UseOfExportEntry {
    export_sym: u64,
    has_callers: bool,
    callers: std.array_list.Managed(u32),

    ~init() {
        _.callers.deinit();
    }
}

pub struct ReadingEntry {
    offset: u32,
    source_kind: u8,
    pace: u8,
    share: u8,
}

pub struct HandoverEntry {
    offset: u32,
    kind: u8,
    subject: u32,
}

pub struct RelayEntry {
    from_sym: u64,
    to_sym: u64,
}

pub struct AtomOffsetEntry {
    offset: u32,
    atom: u32,
}

pub struct FieldTypeNames {
    field_atom: u32,
    type_atoms: std.array_list.Managed(u32),

    ~init() {
        _.type_atoms.deinit();
    }
}

pub struct RegionIterItem {
    index: u32,
    kind: RegionKind,
}

struct RegionSortCtx {}
fn regionLess(_ctx: RegionSortCtx, a: Region, b: Region): bool {
    if (a.range.start != b.range.start) return a.range.start < b.range.start;
    if (a.range.end != b.range.end) return a.range.end > b.range.end;
    return a.kind.tagRank() < b.kind.tagRank();
}

struct MemberSortCtx {}
fn memberLess(_ctx: MemberSortCtx, a: Member, b: Member): bool {
    return a.reported_at < b.reported_at;
}

struct U32SortCtx {}
fn u32Less(_ctx: U32SortCtx, a: u32, b: u32): bool {
    return a < b;
}

struct PairSortCtx {}
fn pairLess(_ctx: PairSortCtx, a: U32Pair, b: U32Pair): bool {
    return a.first < b.first;
}

struct ComputedSortCtx {}
fn computedLess(_ctx: ComputedSortCtx, a: ComputedUseEntry, b: ComputedUseEntry): bool {
    return a.offset < b.offset;
}

struct LoadSortCtx {}
fn loadLess(_ctx: LoadSortCtx, a: LoadEntry, b: LoadEntry): bool {
    return a.range.start < b.range.start;
}

fn binarySearchU32(items: []const u32, target: u32): bool {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = items[mid];
        if (cur == target) return true;
        if (cur < target) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

/// What the syntax of a module says about a place, which the engine only knows by its offset.
pub struct Outline {
    allocator: std.mem.Allocator,
    of: Outlined,
    regions: std.array_list.Managed(Region),
    regions_by_start: Blocks,
    members: std.array_list.Managed(Member),
    members_by_offset: Blocks,
    methods: std.array_list.Managed(u32),
    only_calls: std.array_list.Managed(u32),
    accessors_of_literals: std.array_list.Managed(u32),
    seen_by_eval: std.array_list.Managed(u32),
    calls_that_change_shapes: std.array_list.Managed(u32),
    makers_of_data: std.array_list.Managed(u32),
    computed_uses: std.array_list.Managed(ComputedUseEntry),
    loads: std.array_list.Managed(LoadEntry),
    callees: std.array_list.Managed(CalleeEntry),
    uses_of_exports: std.array_list.Managed(UseOfExportEntry),
    waits: std.array_list.Managed(Wait),
    readings: std.array_list.Managed(ReadingEntry),
    readings_by_offset: Blocks,
    handovers: std.array_list.Managed(HandoverEntry),
    relays: std.array_list.Managed(RelayEntry),
    /// The start of a class, and where its name is.
    names_of_classes: std.array_list.Managed(U32Pair),
    fields_of_types: std.array_list.Managed(U32Pair),
    types_of_fields: std.array_list.Managed(FieldTypeNames),
    fields_of_literals: std.array_list.Managed(U32Pair),
    changed_fields: std.array_list.Managed(u32),
    fields_relied_on: std.array_list.Managed(AtomOffsetEntry),
    names_of_functions: std.array_list.Managed(u32),
    calls_by_name: std.array_list.Managed(AtomOffsetEntry),
    own_calls: std.array_list.Managed(u32),

    static fn initDefault(allocator: std.mem.Allocator): Outline {
        return Outline{
            allocator: allocator,
            of: .ForeignFile,
            regions: std.array_list.Managed(Region).init(allocator),
            regions_by_start: Blocks.initDefault(allocator),
            members: std.array_list.Managed(Member).init(allocator),
            members_by_offset: Blocks.initDefault(allocator),
            methods: std.array_list.Managed(u32).init(allocator),
            only_calls: std.array_list.Managed(u32).init(allocator),
            accessors_of_literals: std.array_list.Managed(u32).init(allocator),
            seen_by_eval: std.array_list.Managed(u32).init(allocator),
            calls_that_change_shapes: std.array_list.Managed(u32).init(allocator),
            makers_of_data: std.array_list.Managed(u32).init(allocator),
            computed_uses: std.array_list.Managed(ComputedUseEntry).init(allocator),
            loads: std.array_list.Managed(LoadEntry).init(allocator),
            callees: std.array_list.Managed(CalleeEntry).init(allocator),
            uses_of_exports: std.array_list.Managed(UseOfExportEntry).init(allocator),
            waits: std.array_list.Managed(Wait).init(allocator),
            readings: std.array_list.Managed(ReadingEntry).init(allocator),
            readings_by_offset: Blocks.initDefault(allocator),
            handovers: std.array_list.Managed(HandoverEntry).init(allocator),
            relays: std.array_list.Managed(RelayEntry).init(allocator),
            names_of_classes: std.array_list.Managed(U32Pair).init(allocator),
            fields_of_types: std.array_list.Managed(U32Pair).init(allocator),
            types_of_fields: std.array_list.Managed(FieldTypeNames).init(allocator),
            fields_of_literals: std.array_list.Managed(U32Pair).init(allocator),
            changed_fields: std.array_list.Managed(u32).init(allocator),
            fields_relied_on: std.array_list.Managed(AtomOffsetEntry).init(allocator),
            names_of_functions: std.array_list.Managed(u32).init(allocator),
            calls_by_name: std.array_list.Managed(AtomOffsetEntry).init(allocator),
            own_calls: std.array_list.Managed(u32).init(allocator),
        };
    }

    static fn ofData(allocator: std.mem.Allocator): Outline {
        let outline = Outline.initDefault(allocator);
        outline.of = .DataFile;
        return move outline;
    }

    static fn ofProgramFile(allocator: std.mem.Allocator, file_id: u32): Outline {
        let outline = Outline.initDefault(allocator);
        outline.of = Outlined{ ProgramFile: file_id };
        return move outline;
    }

    ~init() {
        _.regions.deinit();
        _.regions_by_start.~init();
        _.members.deinit();
        _.members_by_offset.~init();
        _.methods.deinit();
        _.only_calls.deinit();
        _.accessors_of_literals.deinit();
        _.seen_by_eval.deinit();
        _.calls_that_change_shapes.deinit();
        _.makers_of_data.deinit();
        _.computed_uses.deinit();
        _.loads.deinit();
        for (*c of _.callees.items) c.~init();
        _.callees.deinit();
        for (*u of _.uses_of_exports.items) u.~init();
        _.uses_of_exports.deinit();
        _.waits.deinit();
        _.readings.deinit();
        _.readings_by_offset.~init();
        _.handovers.deinit();
        _.relays.deinit();
        _.names_of_classes.deinit();
        _.fields_of_types.deinit();
        for (*t of _.types_of_fields.items) t.~init();
        _.types_of_fields.deinit();
        _.fields_of_literals.deinit();
        _.changed_fields.deinit();
        _.fields_relied_on.deinit();
        _.names_of_functions.deinit();
        _.calls_by_name.deinit();
        _.own_calls.deinit();
    }

    fn addRegion(*_, kind: RegionKind, range: TextSpan, only_call: CallSite?): usize! {
        const idx = _.regions.items.len;
        _.regions.append(Region{
            range: range,
            kind: kind,
            parent: null,
            outer_scope: null,
            function: null,
            entry_of_loop: TextSpan{ start: 0, end: 0 },
            may_be_in_loop: false,
            runs_once: false,
            may_run_other_code: false,
            only_call: only_call,
        })?;
        return idx;
    }

    fn addMember(*_, reported_at: u32, object: TextSpan, name: TextSpan, is_called: bool)! {
        _.members.append(Member{
            reported_at: reported_at,
            object: object,
            name: name,
            is_called: is_called,
        })?;
    }

    fn addClassName(*_, class_start: u32, name_pos: u32)! {
        _.names_of_classes.append(U32Pair{ first: class_start, second: name_pos })?;
    }

    fn addComputedUse(*_, offset: u32, use_kind: ComputedUse)! {
        _.computed_uses.append(ComputedUseEntry{ offset: offset, use_kind: use_kind })?;
    }

    fn addLoad(*_, range: TextSpan, load: Load)! {
        _.loads.append(LoadEntry{ range: range, load: load })?;
    }

    fn sort(*_)! {
        std.sort.pdq(Region, _.regions.items, RegionSortCtx{}, regionLess);
        // Deduplicate identical (range, kind) regions
        if (_.regions.items.len > 1) {
            let w: usize = 0;
            let r: usize = 1;
            while (r < _.regions.items.len) : (r += 1) {
                const a = _.regions.items[w];
                const b = _.regions.items[r];
                const dup = a.range.start == b.range.start && a.range.end == b.range.end && a.kind.eql(b.kind);
                if (!dup) {
                    w += 1;
                    _.regions.items[w] = b;
                }
            }
            _.regions.shrinkRetainingCapacity(w + 1);
        }

        let starts = std.array_list.Managed(u32).init(_.allocator);
        defer starts.deinit();
        for (reg of _.regions.items) {
            starts.append(reg.range.start)?;
        }
        _.regions_by_start.~init();
        _.regions_by_start = Blocks.ofOffsets(_.allocator, starts.items)?;

        let idx: u32 = 0;
        while (@as(usize, idx) < _.regions.items.len) : (idx += 1) {
            _.nest(idx);
        }

        std.sort.pdq(Member, _.members.items, MemberSortCtx{}, memberLess);
        let member_offsets = std.array_list.Managed(u32).init(_.allocator);
        defer member_offsets.deinit();
        for (m of _.members.items) {
            member_offsets.append(m.reported_at)?;
        }
        _.members_by_offset.~init();
        _.members_by_offset = Blocks.ofOffsets(_.allocator, member_offsets.items)?;

        _.only_calls.clearRetainingCapacity();
        for (reg of _.regions.items) {
            const is_fn = switch (reg.kind) { .Function => true, else => false };
            if (is_fn) {
                if (call := reg.only_call) {
                    _.only_calls.append(call.at)?;
                }
            }
        }
        std.sort.pdq(u32, _.only_calls.items, U32SortCtx{}, u32Less);
        std.sort.pdq(u32, _.methods.items, U32SortCtx{}, u32Less);
        std.sort.pdq(u32, _.accessors_of_literals.items, U32SortCtx{}, u32Less);
        std.sort.pdq(U32Pair, _.names_of_classes.items, PairSortCtx{}, pairLess);
        std.sort.pdq(u32, _.seen_by_eval.items, U32SortCtx{}, u32Less);
        std.sort.pdq(ComputedUseEntry, _.computed_uses.items, ComputedSortCtx{}, computedLess);
        std.sort.pdq(LoadEntry, _.loads.items, LoadSortCtx{}, loadLess);
    }

    fn nest(*_, index: u32) {
        const reg_copy = _.regions.items[@as(usize, index)];
        const range = reg_copy.range;
        const kind = reg_copy.kind;
        const prev_cand: u32? = if (index > 0) index - 1 else null;
        const parent = _.firstAround(range.start, prev_cand);
        const is_loop_entry = switch (kind) { .LoopEntry => true, else => false };
        let outer_scope: u32? = null;
        if (p := parent) {
            const above = _.regions.items[@as(usize, p)];
            if (above.kind.isScope() && !is_loop_entry) {
                outer_scope = p;
            } else {
                outer_scope = above.outer_scope;
            }
        }
        let function_idx: u32? = null;
        let may_be_in_loop = false;
        const is_fn = switch (kind) { .Function => true, else => false };
        if (is_fn) {
            function_idx = index;
            may_be_in_loop = false;
        } else {
            if (p := parent) {
                const above = _.regions.items[@as(usize, p)];
                function_idx = above.function;
                may_be_in_loop = above.may_be_in_loop;
            }
            const is_loop_kind = switch (kind) { .Loop, .FunctionRunPerElement => true, else => false };
            if (is_loop_kind) may_be_in_loop = true;
        }
        if (is_loop_entry) {
            if (p := parent) {
                _.regions.items[@as(usize, p)].entry_of_loop = range;
            }
        }
        _.regions.items[@as(usize, index)].parent = parent;
        _.regions.items[@as(usize, index)].outer_scope = outer_scope;
        _.regions.items[@as(usize, index)].function = function_idx;
        _.regions.items[@as(usize, index)].may_be_in_loop = may_be_in_loop;
    }

    /// `candidate` is the last region that starts at `offset` or before it.
    fn firstAround(offset: u32, start_candidate: u32?): u32? {
        let cand = start_candidate;
        while (idx := cand) {
            if (_.regions.items[@as(usize, idx)].range.end > offset) break;
            cand = _.regions.items[@as(usize, idx)].parent;
        }
        return cand;
    }

    fn innermostAt(offset: u32): u32? {
        const block = _.regions_by_start.around(offset);
        let lo = block.start;
        let hi = if (block.end <= _.regions.items.len) block.end else _.regions.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.regions.items[mid].range.start <= offset) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        const cand: u32? = if (lo > 0) @as(u32, @intCast(lo - 1)) else null;
        return _.firstAround(offset, cand);
    }

    fn nextAround(cur: u32?): RegionIterItem? {
        let next = cur;
        while (idx := next) {
            const reg = _.regions.items[@as(usize, idx)];
            const is_le = switch (reg.kind) { .LoopEntry => true, else => false };
            if (!is_le) {
                return RegionIterItem{ index: idx, kind: reg.kind };
            }
            if (p := reg.parent) {
                next = _.regions.items[@as(usize, p)].parent;
            } else {
                return null;
            }
        }
        return null;
    }

    fn stepAround(current_index: u32): RegionIterItem? {
        return _.nextAround(_.regions.items[@as(usize, current_index)].parent);
    }

    fn firstScopeAt(offset: u32): u32? {
        const inner = _.innermostAt(offset);
        if (idx := inner) {
            const reg = _.regions.items[@as(usize, idx)];
            if (reg.kind.isScope()) return idx;
            return reg.outer_scope;
        }
        return null;
    }

    /// The innermost function that is called from somewhere else.
    fn functionOf(offset: u32): Scope? {
        if (idx := _.innermostAt(offset)) {
            if (f := _.regions.items[@as(usize, idx)].function) {
                return Scope{ index: f };
            }
        }
        return null;
    }

    fn isData(): bool {
        return _.of.isData();
    }

    /// The innermost loop or function.
    fn scopeOf(offset: u32): Scope? {
        if (s := _.firstScopeAt(offset)) {
            return Scope{ index: s };
        }
        return null;
    }

    fn classOf(offset: u32): Scope? {
        let cur = _.nextAround(_.innermostAt(offset));
        while (item := cur) {
            const is_cls = switch (item.kind) { .Class => true, else => false };
            if (is_cls) return Scope{ index: item.index };
            cur = _.stepAround(item.index);
        }
        return null;
    }

    fn nameOfClassAt(offset: u32): u32? {
        const cls_opt = _.classOf(offset);
        if (cls_opt == null) return null;
        const start = _.regions.items[@as(usize, cls_opt.?.index)].range.start;
        let lo: usize = 0;
        let hi: usize = _.names_of_classes.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.names_of_classes.items[mid].first;
            if (cur == start) return _.names_of_classes.items[mid].second;
            if (cur < start) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }

    fn isInScope(offset: u32, scope: Scope): bool {
        const reg = _.regions.items[@as(usize, scope.index)];
        return reg.range.contains(offset) && !reg.entry_of_loop.contains(offset);
    }

    fn runnerOf(offset: u32): Runner {
        let cur = _.firstScopeAt(offset);
        // Skip Loop scopes
        while (idx := cur) {
            const is_loop = switch (_.regions.items[@as(usize, idx)].kind) { .Loop => true, else => false };
            if (!is_loop) break;
            cur = _.regions.items[@as(usize, idx)].outer_scope;
        }
        if (cur == null) return .TopLevel;
        // Skip FunctionRunInPlace scopes
        while (idx := cur) {
            const is_inplace = switch (_.regions.items[@as(usize, idx)].kind) { .FunctionRunInPlace => true, else => false };
            if (!is_inplace) break;
            cur = _.regions.items[@as(usize, idx)].outer_scope;
        }
        if (cur == null) return .RunsOnce;
        const idx = cur.?;
        const reg = _.regions.items[@as(usize, idx)];
        if (reg.runs_once) return .RunsOnce;
        if (call := reg.only_call) {
            switch (reg.kind) {
                .FunctionRunPerElement => return Runner{ Callback: CallbackRunner{ scope: Scope{ index: idx }, call_at: call.at } },
                .Function => return Runner{ OnlyCall: call.at },
                else => {},
            }
        }
        return .Unknown;
    }

    fn isOnlyCall(offset: u32): bool {
        return binarySearchU32(_.only_calls.items, offset);
    }

    fn isDirectlyInLoop(offset: u32): bool {
        if (idx := _.firstScopeAt(offset)) {
            return switch (_.regions.items[@as(usize, idx)].kind) { .Loop => true, else => false };
        }
        return false;
    }

    /// In an object literal, or in the arguments of `new` or of a conversion whose result is kept.
    fn isCopied(offset: u32): bool {
        if (item := _.nextAround(_.innermostAt(offset))) {
            return switch (item.kind) { .Copy => true, else => false };
        }
        return false;
    }

    fn loopHeadAt(offset: u32): LoopHead? {
        const item_opt = _.nextAround(_.innermostAt(offset));
        if (item_opt == null) return null;
        const head_opt: LoopHead? = switch (item_opt.?.kind) {
            .LoopHead => |h| h,
            else => null,
        };
        if (head_opt == null) return null;
        const head = head_opt.?;
        if (head == .OverVariable) {
            if (first := _.firstScopeAt(offset)) {
                if (second := _.regions.items[@as(usize, first)].outer_scope) {
                    const is_loop = switch (_.regions.items[@as(usize, second)].kind) { .Loop => true, else => false };
                    if (is_loop) return .OverVariableAgain;
                }
            }
        }
        return head;
    }

    /// In the innermost `catch` clause around `other`.
    fn isInHandlerOf(offset: u32, other: u32): bool {
        let handler_idx: u32? = null;
        let cur = _.nextAround(_.innermostAt(other));
        while (item := cur) {
            const is_h = switch (item.kind) { .Handler => true, else => false };
            if (is_h) {
                handler_idx = item.index;
                break;
            }
            cur = _.stepAround(item.index);
        }
        if (h := handler_idx) {
            let cur2 = _.nextAround(_.innermostAt(offset));
            while (item := cur2) {
                if (item.index == h) return true;
                cur2 = _.stepAround(item.index);
            }
        }
        return false;
    }

    /// The two members of ``a.b`c`.d`` have one place, and the one that isn't called wins.
    fn memberAt(offset: u32): Member? {
        const block = _.members_by_offset.around(offset);
        let lo = block.start;
        let hi = if (block.end <= _.members.items.len) block.end else _.members.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.members.items[mid].reported_at < offset) { lo = mid + 1; } else { hi = mid; }
        }
        let best: Member? = null;
        let i = lo;
        while (i < _.members.items.len && _.members.items[i].reported_at == offset) : (i += 1) {
            const m = _.members.items[i];
            if (best == null) {
                best = m;
            } else if (best.?.is_called && !m.is_called) {
                best = m;
            }
        }
        return best;
    }

    /// Where a method or a constructor of a class is reported.
    fn isMethod(offset: u32): bool {
        return binarySearchU32(_.methods.items, offset);
    }

    /// At the name of a getter or a setter.
    fn isAccessorOfLiteral(offset: u32): bool {
        return binarySearchU32(_.accessors_of_literals.items, offset);
    }

    /// At the declaration of such a variable.
    fn isSeenByEval(offset: u32): bool {
        return binarySearchU32(_.seen_by_eval.items, offset);
    }

    /// At the key of `object[key]()` and of `delete object[key]`, or at the object of `object[key] = value`.
    fn computedUseAt(offset: u32): ComputedUse? {
        let lo: usize = 0;
        let hi: usize = _.computed_uses.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.computed_uses.items[mid].offset;
            if (cur == offset) return _.computed_uses.items[mid].use_kind;
            if (cur < offset) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }

    /// At an `import()` or a `require()`, or in the pattern that takes its result apart.
    fn loadAt(offset: u32): Load? {
        let lo: usize = 0;
        let hi: usize = _.loads.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.loads.items[mid].range.start <= offset) { lo = mid + 1; } else { hi = mid; }
        }
        if (lo == 0) return null;
        const last = _.loads.items[lo - 1];
        if (last.range.contains(offset)) return last.load;
        return null;
    }

    fn isBesideWait(offset: u32): bool {
        return waits_mod.isBesideWait(_.waits.items, _.scopeOf(offset), offset);
    }
}

pub fn testOutlineRegions(allocator: std.mem.Allocator)! {
    let outline = Outline.ofProgramFile(allocator, 0);
    defer outline.~init();
    * = outline.addRegion(.Function, TextSpan{ start: 0, end: 100 }, CallSite{ callee_expr: 1, at: 120 })?;
    * = outline.addRegion(.Loop, TextSpan{ start: 10, end: 80 }, null)?;
    * = outline.addRegion(.LoopEntry, TextSpan{ start: 10, end: 20 }, null)?;
    * = outline.addRegion(.Copy, TextSpan{ start: 30, end: 40 }, null)?;
    outline.addMember(50, TextSpan{ start: 45, end: 50 }, TextSpan{ start: 51, end: 54 }, true)?;
    outline.addMember(50, TextSpan{ start: 45, end: 50 }, TextSpan{ start: 55, end: 56 }, false)?;
    outline.addLoad(TextSpan{ start: 60, end: 70 }, .BuiltinModule)?;
    outline.sort()?;

    std.debug.assert(!outline.isData());
    std.debug.assert(outline.isOnlyCall(120));
    std.debug.assert(!outline.isDirectlyInLoop(15));
    std.debug.assert(outline.isDirectlyInLoop(25));
    std.debug.assert(outline.isCopied(35));
    const m = outline.memberAt(50).?;
    std.debug.assert(!m.is_called);
    std.debug.assert(outline.loadAt(65).? == .BuiltinModule);
    std.debug.assert(outline.loadAt(75) == null);
}
